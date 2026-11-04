// SPDX-License-Identifier: GPL-3.0-or-later
// Conversions between VBA and the cell model (excel_state.h): values and
// errors, colours and the 56-colour palette, A1 and R1C1 formulas,
// addresses, and Excel's xl* constants.

#include "excel_state.h"

#include <QRegularExpression>

namespace QindaOffice::CalcVba {

Value toVba(const Calc::Value &v)
{
    if (std::holds_alternative<double>(v)) return Value::number(std::get<double>(v));
    if (std::holds_alternative<QString>(v)) return Value::string(std::get<QString>(v));
    if (std::holds_alternative<bool>(v)) return Value::boolean(std::get<bool>(v));
    if (std::holds_alternative<Calc::Err>(v)) return Value::error(errorCode(std::get<Calc::Err>(v)));
    return Value();
}

Calc::Value toCalc(const Value &v)
{
    switch (v.type()) {
    case Vba::VType::Empty: return Calc::Value();
    case Vba::VType::Null: return Calc::Value();
    case Vba::VType::String: return v.rawString();
    case Vba::VType::Boolean: return v.rawInt() != 0;
    case Vba::VType::Error: return errorFromCode(v.rawInt());
    default:
        if (v.isNumeric()) return v.toDouble();
        raise(13);
    }
}

qint64 errorCode(Calc::Err e)
{
    switch (e) {
    case Calc::Err::Null: return 2000;
    case Calc::Err::Div0: return 2007;
    case Calc::Err::Value: return 2015;
    case Calc::Err::Ref: return 2023;
    case Calc::Err::Name: return 2029;
    case Calc::Err::Num: return 2036;
    case Calc::Err::NA: return 2042;
    case Calc::Err::Spill: return 2045;
    case Calc::Err::Calc: return 2050;
    default: return 2015;
    }
}

Calc::Err errorFromCode(qint64 code)
{
    switch (code) {
    case 2000: return Calc::Err::Null;
    case 2007: return Calc::Err::Div0;
    case 2023: return Calc::Err::Ref;
    case 2029: return Calc::Err::Name;
    case 2036: return Calc::Err::Num;
    case 2042: return Calc::Err::NA;
    case 2045: return Calc::Err::Spill;
    case 2050: return Calc::Err::Calc;
    default: return Calc::Err::Value;
    }
}

qint64 colorLong(const Calc::Rgb &rgb)
{
    return qint64(rgb.r) + qint64(rgb.g) * 256 + qint64(rgb.b) * 65536;
}

Calc::Rgb rgbOf(qint64 color)
{
    if (color < 0 || color > 0xFFFFFF) raise(1004, QStringLiteral("A colour is a number from 0 to 16777215 (RGB)"));
    return Calc::Rgb{quint8(color & 0xFF), quint8((color >> 8) & 0xFF), quint8((color >> 16) & 0xFF)};
}

namespace {
constexpr quint32 kPalette[56] = {
    0x000000, 0xFFFFFF, 0xFF0000, 0x00FF00, 0x0000FF, 0xFFFF00, 0xFF00FF, 0x00FFFF, 0x800000, 0x008000, 0x000080, 0x808000,
    0x800080, 0x008080, 0xC0C0C0, 0x808080, 0x9999FF, 0x993366, 0xFFFFCC, 0xCCFFFF, 0x660066, 0xFF8080, 0x0066CC, 0xCCCCFF,
    0x000080, 0xFF00FF, 0xFFFF00, 0x00FFFF, 0x800080, 0x800000, 0x008080, 0x0000FF, 0x00CCFF, 0xCCFFFF, 0xCCFFCC, 0xFFFF99,
    0x99CCFF, 0xFF99CC, 0xCC99FF, 0xFFCC99, 0x3366FF, 0x33CCCC, 0x99CC00, 0xFFCC00, 0xFF9900, 0xFF6600, 0x666699, 0x969696,
    0x003366, 0x339966, 0x003300, 0x333300, 0x993300, 0x993366, 0x333399, 0x333333};
} // namespace

Calc::Rgb paletteColor(int index)
{
    if (index < 1 || index > 56) raise(9);
    const quint32 c = kPalette[index - 1];
    return Calc::Rgb{quint8(c >> 16), quint8((c >> 8) & 0xFF), quint8(c & 0xFF)};
}

int paletteIndex(const Calc::Rgb &rgb)
{
    int best = 1;
    int distance = INT_MAX;
    for (int i = 1; i <= 56; ++i) {
        const Calc::Rgb p = paletteColor(i);
        const int d = (p.r - rgb.r) * (p.r - rgb.r) + (p.g - rgb.g) * (p.g - rgb.g) + (p.b - rgb.b) * (p.b - rgb.b);
        if (d < distance) {
            distance = d;
            best = i;
        }
    }
    return best;
}

namespace {

// Replaces references outside string literals.
QString mapOutsideStrings(const QString &text, const QRegularExpression &re,
                          const std::function<QString(const QRegularExpressionMatch &)> &map)
{
    QString out;
    qsizetype i = 0;
    while (i < text.size()) {
        if (text.at(i) == QLatin1Char('"')) {
            qsizetype j = i + 1;
            while (j < text.size()) {
                if (text.at(j) == QLatin1Char('"')) {
                    if (j + 1 < text.size() && text.at(j + 1) == QLatin1Char('"')) { j += 2; continue; }
                    break;
                }
                ++j;
            }
            out += text.mid(i, j - i + 1);
            i = j + 1;
            continue;
        }
        qsizetype next = text.indexOf(QLatin1Char('"'), i);
        if (next < 0) next = text.size();
        const QString chunk = text.mid(i, next - i);
        qsizetype last = 0;
        for (auto it = re.globalMatch(chunk); it.hasNext();) {
            const QRegularExpressionMatch m = it.next();
            out += chunk.mid(last, m.capturedStart() - last) + map(m);
            last = m.capturedEnd();
        }
        out += chunk.mid(last);
        i = next;
    }
    return out;
}

} // namespace

QString formulaToR1C1(const QString &a1, const Calc::CellAddr &at)
{
    static const QRegularExpression ref(QStringLiteral("(?<![A-Za-z0-9_.])(\\$?)([A-Za-z]{1,3})(\\$?)(\\d{1,7})(?![A-Za-z0-9_(])"));
    return mapOutsideStrings(a1, ref, [&at](const QRegularExpressionMatch &m) {
        const auto col = Calc::colFromName(m.captured(2).toUpper());
        const qint32 row = m.captured(4).toInt() - 1;
        if (!col) return m.captured(0);
        const auto part = [](const char *axis, bool absolute, qint32 value, qint32 here) {
            if (absolute) return QString::fromLatin1(axis) + QString::number(value + 1);
            return value == here ? QString::fromLatin1(axis) : QStringLiteral("%1[%2]").arg(QString::fromLatin1(axis)).arg(value - here);
        };
        return part("R", !m.captured(3).isEmpty(), row, at.row) + part("C", !m.captured(1).isEmpty(), *col, at.col);
    });
}

QString formulaFromR1C1(const QString &r1c1, const Calc::CellAddr &at)
{
    static const QRegularExpression ref(QStringLiteral("(?<![A-Za-z0-9_.])[Rr](\\[-?\\d+\\]|\\d+)?[Cc](\\[-?\\d+\\]|\\d+)?(?![A-Za-z0-9_(])"));
    return mapOutsideStrings(r1c1, ref, [&at](const QRegularExpressionMatch &m) {
        const auto axis = [](const QString &part, qint32 here, bool *absolute) {
            *absolute = !part.isEmpty() && !part.startsWith(QLatin1Char('['));
            if (part.isEmpty()) return here;
            if (*absolute) return part.toInt() - 1;
            return here + part.mid(1, part.size() - 2).toInt();
        };
        bool absRow = false;
        bool absCol = false;
        const qint32 row = axis(m.captured(1), at.row, &absRow);
        const qint32 col = axis(m.captured(2), at.col, &absCol);
        if (row < 0 || col < 0 || row > kMaxRow || col > kMaxCol) return QStringLiteral("#REF!");
        return Calc::addrText({row, col}, absRow, absCol);
    });
}

QString addressText(const Calc::CellRange &r, bool absRow, bool absCol, bool r1c1, const Calc::CellAddr &relativeTo)
{
    const bool wholeCols = r.topLeft.row == 0 && r.bottomRight.row == kMaxRow;
    const bool wholeRows = r.topLeft.col == 0 && r.bottomRight.col == kMaxCol;
    const QString dr = absRow ? QStringLiteral("$") : QString();
    const QString dc = absCol ? QStringLiteral("$") : QString();
    if (r1c1) {
        const QString first = formulaToR1C1(Calc::addrText(r.topLeft, absRow, absCol), relativeTo);
        if (r.topLeft == r.bottomRight) return first;
        return first + QLatin1Char(':') + formulaToR1C1(Calc::addrText(r.bottomRight, absRow, absCol), relativeTo);
    }
    if (wholeCols && !wholeRows) return dc + Calc::colName(r.topLeft.col) + QLatin1Char(':') + dc + Calc::colName(r.bottomRight.col);
    if (wholeRows && !wholeCols)
        return dr + QString::number(r.topLeft.row + 1) + QLatin1Char(':') + dr + QString::number(r.bottomRight.row + 1);
    const QString first = Calc::addrText(r.topLeft, absRow, absCol);
    if (r.topLeft == r.bottomRight) return first;
    return first + QLatin1Char(':') + Calc::addrText(r.bottomRight, absRow, absCol);
}

bool excelConstant(const QString &key, Value *out)
{
    static const QHash<QString, qint64> constants = {
        {QStringLiteral("XLUP"), -4162}, {QStringLiteral("XLDOWN"), -4121}, {QStringLiteral("XLTOLEFT"), -4159},
        {QStringLiteral("XLTORIGHT"), -4161}, {QStringLiteral("XLVALUES"), -4163}, {QStringLiteral("XLFORMULAS"), -4123},
        {QStringLiteral("XLWHOLE"), 1}, {QStringLiteral("XLPART"), 2}, {QStringLiteral("XLBYROWS"), 1},
        {QStringLiteral("XLBYCOLUMNS"), 2}, {QStringLiteral("XLNEXT"), 1}, {QStringLiteral("XLPREVIOUS"), 2},
        {QStringLiteral("XLASCENDING"), 1}, {QStringLiteral("XLDESCENDING"), 2}, {QStringLiteral("XLYES"), 1},
        {QStringLiteral("XLNO"), 2}, {QStringLiteral("XLGUESS"), 0}, {QStringLiteral("XLSHIFTDOWN"), -4121},
        {QStringLiteral("XLSHIFTTORIGHT"), -4161}, {QStringLiteral("XLSHIFTUP"), -4162}, {QStringLiteral("XLSHIFTTOLEFT"), -4159},
        {QStringLiteral("XLFORMATFROMLEFTORABOVE"), 0}, {QStringLiteral("XLFORMATFROMRIGHTORBELOW"), 1},
        {QStringLiteral("XLPASTEALL"), -4104}, {QStringLiteral("XLPASTEVALUES"), -4163}, {QStringLiteral("XLPASTEFORMATS"), -4122},
        {QStringLiteral("XLPASTEFORMULAS"), -4123}, {QStringLiteral("XLPASTEVALUESANDNUMBERFORMATS"), 12},
        {QStringLiteral("XLPASTECOMMENTS"), -4144}, {QStringLiteral("XLPASTEVALIDATION"), 6},
        {QStringLiteral("XLPASTEALLEXCEPTBORDERS"), 7}, {QStringLiteral("XLPASTECOLUMNWIDTHS"), 8},
        {QStringLiteral("XLPASTEFORMULASANDNUMBERFORMATS"), 11}, {QStringLiteral("XLPASTEALLUSINGSOURCETHEME"), 13},
        {QStringLiteral("XLPASTEALLMERGINGCONDITIONALFORMATS"), 14},
        {QStringLiteral("XLPASTESPECIALOPERATIONNONE"), -4142}, {QStringLiteral("XLPASTESPECIALOPERATIONADD"), 2},
        {QStringLiteral("XLPASTESPECIALOPERATIONSUBTRACT"), 3}, {QStringLiteral("XLPASTESPECIALOPERATIONMULTIPLY"), 4},
        {QStringLiteral("XLPASTESPECIALOPERATIONDIVIDE"), 5},
        {QStringLiteral("XLCALCULATIONAUTOMATIC"), -4105}, {QStringLiteral("XLCALCULATIONMANUAL"), -4135},
        {QStringLiteral("XLCALCULATIONSEMIAUTOMATIC"), 2}, {QStringLiteral("XLLEFT"), -4131}, {QStringLiteral("XLCENTER"), -4108},
        {QStringLiteral("XLRIGHT"), -4152}, {QStringLiteral("XLGENERAL"), 1}, {QStringLiteral("XLFILL"), 5},
        {QStringLiteral("XLTOP"), -4160}, {QStringLiteral("XLBOTTOM"), -4107}, {QStringLiteral("XLNONE"), -4142},
        {QStringLiteral("XLAUTOMATIC"), -4105}, {QStringLiteral("XLSOLID"), 1}, {QStringLiteral("XLSHEETVISIBLE"), -1},
        {QStringLiteral("XLSHEETHIDDEN"), 0}, {QStringLiteral("XLSHEETVERYHIDDEN"), 2}, {QStringLiteral("XLA1"), 1},
        {QStringLiteral("XLR1C1"), -4150}, {QStringLiteral("XLERRDIV0"), 2007}, {QStringLiteral("XLERRNA"), 2042},
        {QStringLiteral("XLERRNAME"), 2029}, {QStringLiteral("XLERRNULL"), 2000}, {QStringLiteral("XLERRNUM"), 2036},
        {QStringLiteral("XLERRREF"), 2023}, {QStringLiteral("XLERRVALUE"), 2015}, {QStringLiteral("XLWORKSHEET"), -4167},
        {QStringLiteral("XLFILTERVALUES"), 7}, {QStringLiteral("XLAND"), 1}, {QStringLiteral("XLOR"), 2},
        {QStringLiteral("XLUNDERLINESTYLENONE"), -4142}, {QStringLiteral("XLUNDERLINESTYLESINGLE"), 2}, {QStringLiteral("XLCOPY"), 1},
        {QStringLiteral("XLCUT"), 2}, {QStringLiteral("XLTOPTOBOTTOM"), 1}, {QStringLiteral("XLLEFTTORIGHT"), 2},
        {QStringLiteral("XLSORTONVALUES"), 0}, {QStringLiteral("XLSORTNORMAL"), 0}, {QStringLiteral("MSOTRUE"), -1},
        {QStringLiteral("MSOFALSE"), 0}, {QStringLiteral("XLOPENXMLWORKBOOKMACROENABLED"), 52},
        {QStringLiteral("XLOPENXMLWORKBOOK"), 51}, {QStringLiteral("XLCOMMENTS"), -4144},
    };
    if (const auto it = constants.constFind(key); it != constants.constEnd()) {
        *out = Value::longValue(it.value());
        return true;
    }
    return false;
}

} // namespace QindaOffice::CalcVba
