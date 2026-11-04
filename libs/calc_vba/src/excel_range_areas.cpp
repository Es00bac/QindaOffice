// SPDX-License-Identifier: GPL-3.0-or-later
// Multi-area references and the read-only Areas collection. A range always
// belongs to one sheet; a union never includes the gaps between rectangles.
#include "excel_objects.h"
#include "parser.h"
#include "range_math.h"

namespace QindaOffice::CalcVba {
QList<Calc::CellRange> unionAreas(const QList<Calc::CellRange> &input)
{
    QList<Calc::CellRange> out;
    for (const auto &area : input) {
        if (!area.isValid() || area.bottomRight.row > kMaxRow || area.bottomRight.col > kMaxCol) raise(1004);
        QList<Calc::CellRange> remaining{area};
        for (const auto &old : std::as_const(out)) remaining = Calc::subtractRange(remaining, old);
        out += remaining;
        // Coalesce only an exact rectangle. This keeps existing contiguous
        // unions contiguous without ever filling an L-shaped union's gap.
        bool joined = true;
        while (joined) {
            joined = false;
            for (qsizetype i = 0; i < out.size() && !joined; ++i) for (qsizetype j = i + 1; j < out.size(); ++j) {
                const auto &a = out.at(i); const auto &b = out.at(j);
                const Calc::CellRange box{{qMin(a.topLeft.row, b.topLeft.row), qMin(a.topLeft.col, b.topLeft.col)},
                    {qMax(a.bottomRight.row, b.bottomRight.row), qMax(a.bottomRight.col, b.bottomRight.col)}};
                if (box.cellCount() == a.cellCount() + b.cellCount()) { out[i] = box; out.removeAt(j); joined = true; break; }
            }
        }
    }
    return out;
}

namespace {
using Areas = QPair<const Calc::Sheet *, QList<Calc::CellRange>>;
Areas resolve(const SessionState &st, const Calc::NodePtr &node, const Calc::Sheet *onSheet, QSet<QString> &names, int depth)
{
    if (!node || depth > 256) raise(1004, QStringLiteral("The range reference cannot be resolved"));
    if (node->kind == Calc::Node::Kind::Ref) {
        const auto &ref = node->ref;
        if (ref.isExternal() || ref.isSpan()) raise(1004, QStringLiteral("A Range must belong to one sheet of this workbook"));
        auto *target = onSheet;
        if (!ref.sheet.isEmpty()) {
            const auto index = st.wb->sheetIndex(Calc::unquotedSheetName(ref.sheet));
            if (index < 0) raise(9);
            target = &st.wb->sheetAt(index);
        }
        auto area = ref.range;
        if (ref.wholeCols) { area.topLeft.row = 0; area.bottomRight.row = kMaxRow; }
        if (ref.wholeRows) { area.topLeft.col = 0; area.bottomRight.col = kMaxCol; }
        return {target, unionAreas({area})};
    }
    if (node->kind == Calc::Node::Kind::Name) {
        const auto key = node->text.toUpper();
        if (names.contains(key)) raise(1004, QStringLiteral("The range name is circular"));
        names.insert(key);
        Calc::NodePtr body = st.wb->nameFormula(node->text, st.indexOf(onSheet));
        if (!body) if (const auto named = st.wb->namedRange(node->text)) body = Calc::Node::makeRef(*named);
        auto result = resolve(st, body, onSheet, names, depth + 1); names.remove(key); return result;
    }
    if (node->kind == Calc::Node::Kind::Binary && (node->op == Calc::Op::Union || node->op == Calc::Op::Intersect)) {
        auto left = resolve(st, node->left, onSheet, names, depth + 1);
        const auto right = resolve(st, node->right, onSheet, names, depth + 1);
        if (left.first != right.first) raise(1004, QStringLiteral("The ranges are on different sheets"));
        if (node->op == Calc::Op::Union) left.second += right.second;
        else {
            QList<Calc::CellRange> shared;
            for (const auto &a : std::as_const(left.second)) for (const auto &b : right.second)
                if (const auto common = Calc::intersectRanges(a, b)) shared.append(*common);
            left.second = shared;
        }
        left.second = unionAreas(left.second);
        if (left.second.isEmpty()) raise(1004, QStringLiteral("The range reference contains no cells"));
        return left;
    }
    raise(1004, QStringLiteral("Method 'Range' of object '_Global' failed"));
}

class AreasObject final : public Object {
public:
    explicit AreasObject(std::shared_ptr<RangeObject> range) : m_range(std::move(range)) {}
    QString typeName() const override { return QStringLiteral("Areas"); }
    bool hasMember(const QString &name) const override {
        return name == QLatin1String("COUNT") || name == QLatin1String("ITEM") || name == QLatin1String("PARENT") || name == QLatin1String("APPLICATION");
    }
    Value invoke(Vba::Interpreter &vm, const QString &name, const Args &args) override {
        if (name == QLatin1String("ITEM")) return defaultGet(vm, args);
        const ArgList a(args, {});
        if (name == QLatin1String("COUNT")) return Value::longValue(m_range->areas().size());
        if (name == QLatin1String("PARENT")) return Value::object(m_range);
        if (name == QLatin1String("APPLICATION")) return m_range->invoke(vm, name, {});
        noMember(name);
    }
    Value defaultGet(Vba::Interpreter &vm, const Args &args) override {
        const ArgList a(args, {QStringLiteral("INDEX")});
        const auto i = vm.scalar(a.at(0)).toLong();
        if (i < 1 || i > m_range->areas().size()) raise(9);
        if (m_range->areas().size() == 1) return Value::object(m_range);
        return m_range->areaAt(i - 1);
    }
    QList<Value> enumerate(Vba::Interpreter &vm) override {
        QList<Value> out;
        for (qsizetype i = 0; i < m_range->areas().size(); ++i)
            out.append(defaultGet(vm, {Vba::CallArg{{}, Value::longValue(i + 1), false, nullptr}}));
        return out;
    }
private:
    std::shared_ptr<RangeObject> m_range;
};
} // namespace

std::shared_ptr<Object> areaCollection(const std::shared_ptr<RangeObject> &range) { return std::make_shared<AreasObject>(range); }
std::shared_ptr<Object> SessionState::multiRange(const Calc::Sheet *s, const QList<Calc::CellRange> &areas)
{
    return std::make_shared<RangeObject>(shared_from_this(), s, areas, RangeObject::View::Cells);
}
QPair<const Calc::Sheet *, QList<Calc::CellRange>> SessionState::parseAreas(const QString &text, const Calc::Sheet *onSheet) const
{
    const auto parsed = Calc::parseFormula(text.trimmed()); QSet<QString> names;
    if (!parsed.error.isEmpty()) raise(1004, QStringLiteral("The range reference cannot be read: %1").arg(text));
    return resolve(*this, parsed.root, onSheet, names, 0);
}
QPair<const Calc::Sheet *, QList<Calc::CellRange>> SessionState::areaArg(const Value &v, const Calc::Sheet *onSheet) const
{
    if (!v.isObject()) return parseAreas(v.toString(), onSheet);
    const auto *range = dynamic_cast<const RangeObject *>(v.objectRef().get());
    if (!range) raise(13);
    return {range->sheetPtr(), range->areas()};
}
} // namespace QindaOffice::CalcVba
