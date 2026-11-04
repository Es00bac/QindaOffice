// SPDX-License-Identifier: GPL-3.0-or-later
// A ClipBlock as application/x-qindacalc-cells (calc_clip_block.h): the JSON
// that carries a copy between QindaCalc windows and processes, version 5 (reads versions 3 and 4 too).
// The clipboard is input from outside the process: every size and index is
// checked before it is used, and a payload that does not fit is no clip.

#include "calc_clip_block.h"

#include "calc_recovery_features.h"
#include "calc_recovery_rules.h"
#include "calc_style_json.h"

#include "range_math.h"
#include "sheet.h"

#include <QJsonArray>
#include <QJsonDocument>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;

namespace {

constexpr int kVersion = 5;
constexpr qint64 kMaxCells = 4'000'000;

QJsonObject valueToJson(const Value &value)
{
    QJsonObject out;
    if (const auto *d = std::get_if<double>(&value)) {
        out.insert(QStringLiteral("n"), *d);
    } else if (const auto *t = std::get_if<QString>(&value)) {
        out.insert(QStringLiteral("t"), *t);
    } else if (const auto *b = std::get_if<bool>(&value)) {
        out.insert(QStringLiteral("b"), *b);
    } else if (const auto *e = std::get_if<Err>(&value)) {
        out.insert(QStringLiteral("e"), errText(*e));
    }
    return out;
}

Value valueFromJson(const QJsonObject &object)
{
    if (object.contains(QStringLiteral("n"))) {
        return object.value(QStringLiteral("n")).toDouble();
    }
    if (object.contains(QStringLiteral("t"))) {
        return object.value(QStringLiteral("t")).toString();
    }
    if (object.contains(QStringLiteral("b"))) {
        return object.value(QStringLiteral("b")).toBool();
    }
    if (object.contains(QStringLiteral("e"))) {
        return errFromExport(object.value(QStringLiteral("e")).toString());
    }
    return Value();
}

QJsonArray rangeToJson(const CellRange &range)
{
    return {range.topLeft.row, range.topLeft.col, range.bottomRight.row, range.bottomRight.col};
}

std::optional<CellRange> rangeFromJson(const QJsonValue &value)
{
    const QJsonArray a = value.toArray();
    if (a.size() != 4) {
        return std::nullopt;
    }
    const CellRange range{{a.at(0).toInt(-1), a.at(1).toInt(-1)}, {a.at(2).toInt(-1), a.at(3).toInt(-1)}};
    return range.isValid() ? std::optional<CellRange>(range) : std::nullopt;
}

} // namespace

QByteArray clipToJson(const ClipBlock &clip)
{
    QJsonObject root;
    root.insert(QStringLiteral("v"), kVersion);
    root.insert(QStringLiteral("doc"), clip.documentId);
    root.insert(QStringLiteral("sheet"), clip.sheetName);
    if (clip.source.isValid()) {
        root.insert(QStringLiteral("src"), rangeToJson(clip.source));
    }
    if (!clip.sourceRows.isEmpty()) {
        QJsonArray rows, cols;
        for (qint32 r : clip.sourceRows) rows.append(r);
        for (qint32 c : clip.sourceCols) cols.append(c);
        root.insert(QStringLiteral("sourceRows"),rows); root.insert(QStringLiteral("sourceCols"),cols);
    }
    root.insert(QStringLiteral("nr"), clip.rows);
    root.insert(QStringLiteral("nc"), clip.cols);
    root.insert(QStringLiteral("shape"), int(clip.shape));
    root.insert(QStringLiteral("fk"), clip.formatsKnown);
    root.insert(QStringLiteral("cut"), clip.cut);

    // Styles once each; a cell names its style's row.
    QList<CellStyle> styles;
    QJsonArray cells;
    QJsonArray comments;
    QJsonArray links;
    for (qint32 row = 0; row < clip.rows; ++row) {
        for (qint32 col = 0; col < clip.cols; ++col) {
            const ClipCell &cc = clip.at(row, col);
            QJsonObject out;
            if (cc.present) {
                out.insert(QStringLiteral("p"), 1);
                const QJsonObject value = valueToJson(cc.value);
                for (auto it = value.constBegin(); it != value.constEnd(); ++it) {
                    out.insert(it.key(), it.value());
                }
                if (!cc.formula.isEmpty()) {
                    out.insert(QStringLiteral("f"), cc.formula);
                    if (cc.dynamicArray) {
                        out.insert(QStringLiteral("da"), true);
                    }
                }
                if (cc.rich != nullptr) {
                    out.insert(QStringLiteral("rich"), richToJson(*cc.rich));
                }
            }
            if (cc.style.has_value()) {
                qsizetype index = styles.indexOf(*cc.style);
                if (index < 0) {
                    index = styles.size();
                    styles.append(*cc.style);
                }
                out.insert(QStringLiteral("s"), int(index));
            }
            cells.append(out);
            if (cc.comment.has_value()) {
                comments.append(QJsonObject{{QStringLiteral("r"), row}, {QStringLiteral("c"), col},
                                            {QStringLiteral("a"), cc.comment->author}, {QStringLiteral("t"), cc.comment->text}});
            }
            if (cc.link.has_value()) {
                Hyperlink link = *cc.link;
                link.range = {{row, col}, {row, col}};
                links.append(hyperlinksToJson({link}).first());
            }
        }
    }
    root.insert(QStringLiteral("cells"), cells);
    QJsonArray styleRows;
    for (const CellStyle &style : styles) {
        styleRows.append(styleToJson(style));
    }
    root.insert(QStringLiteral("styles"), styleRows);
    root.insert(QStringLiteral("comments"), comments);
    root.insert(QStringLiteral("links"), links);
    QJsonArray widths;
    for (const qreal w : clip.colWidths) {
        widths.append(w);
    }
    QJsonArray heights;
    for (const qreal h : clip.rowHeights) {
        heights.append(h);
    }
    root.insert(QStringLiteral("cw"), widths);
    root.insert(QStringLiteral("rh"), heights);
    QJsonArray merges;
    for (const CellRange &merge : clip.merges) {
        merges.append(rangeToJson(merge));
    }
    root.insert(QStringLiteral("merges"), merges);
    root.insert(QStringLiteral("validations"), validationsToJson(clip.validations));
    root.insert(QStringLiteral("condFormats"), condFormatsToJson(clip.condFormats));
    QJsonArray arrays;
    for (const ClipArray &array : clip.arrays) {
        arrays.append(QJsonObject{{QStringLiteral("b"), rangeToJson(array.block)}, {QStringLiteral("f"), array.formula}});
    }
    root.insert(QStringLiteral("arrays"), arrays);
    root.insert(QStringLiteral("threads"), commentThreadsToJson(clip.threads));
    return QJsonDocument(root).toJson(QJsonDocument::Compact);
}

ClipBlock clipFromJson(const QByteArray &json)
{
    ClipBlock clip;
    const QJsonDocument document = QJsonDocument::fromJson(json);
    if (!document.isObject()) {
        return clip;
    }
    const QJsonObject root = document.object();
    const int version = root.value(QStringLiteral("v")).toInt();
    if (version != kVersion && version != 4 && version != 3) {
        return clip;
    }
    const qint64 rows = root.value(QStringLiteral("nr")).toInt();
    const qint64 cols = root.value(QStringLiteral("nc")).toInt();
    const QJsonArray cells = root.value(QStringLiteral("cells")).toArray();
    if (rows <= 0 || cols <= 0 || rows > Sheet::kMaxRows || cols > Sheet::kMaxCols || rows * cols > kMaxCells
        || cells.size() != rows * cols) {
        return clip;
    }
    clip.documentId = root.value(QStringLiteral("doc")).toString();
    clip.sheetName = root.value(QStringLiteral("sheet")).toString();
    if (const auto source = rangeFromJson(root.value(QStringLiteral("src")))) {
        clip.source = *source;
    }
    clip.rows = qint32(rows);
    clip.cols = qint32(cols);
    if (root.contains(QStringLiteral("sourceRows")) || root.contains(QStringLiteral("sourceCols"))) {
        const auto axis = [](const QJsonValue &value, qint32 count, qint32 limit, QList<qint32> *out) {
            const auto entries = value.toArray(); if (entries.size()!=count) return false;
            qint32 previous=-1;
            for (const auto &entry : entries) {
                const auto at=entry.toInt(-1);
                if (!entry.isDouble() || entry.toDouble()!=at || at<=previous || at>=limit) return false;
                out->append(at); previous=at;
            }
            return true;
        };
        if (version<5 || !clip.source.isValid() || !axis(root.value(QStringLiteral("sourceRows")),clip.rows,Sheet::kMaxRows,&clip.sourceRows)
            || !axis(root.value(QStringLiteral("sourceCols")),clip.cols,Sheet::kMaxCols,&clip.sourceCols)
            || clip.sourceCell(0,0)!=clip.source.topLeft || clip.sourceCell(clip.rows-1,clip.cols-1)!=clip.source.bottomRight) return {};
    }
    clip.shape = ClipShape(qBound(0, root.value(QStringLiteral("shape")).toInt(), 2));
    clip.formatsKnown = root.value(QStringLiteral("fk")).toBool(true);
    clip.cut = root.value(QStringLiteral("cut")).toBool(false);
    QList<CellStyle> styles;
    for (const QJsonValue &style : root.value(QStringLiteral("styles")).toArray()) {
        styles.append(styleFromJson(style.toObject()));
    }
    clip.cells.reserve(cells.size());
    for (const QJsonValue &entry : cells) {
        const QJsonObject object = entry.toObject();
        ClipCell cc;
        cc.present = object.value(QStringLiteral("p")).toInt() == 1;
        if (cc.present) {
            cc.value = valueFromJson(object);
            cc.formula = object.value(QStringLiteral("f")).toString();
            cc.dynamicArray = object.value(QStringLiteral("da")).toBool(false);
            if (object.contains(QStringLiteral("rich"))) {
                cc.rich = richFromJson(object.value(QStringLiteral("rich")).toObject());
            }
            cc.text = toText(cc.value);
        }
        if (object.contains(QStringLiteral("s"))) {
            const int index = object.value(QStringLiteral("s")).toInt(-1);
            if (index >= 0 && index < styles.size()) {
                cc.style = styles.at(index);
            }
        }
        clip.cells.append(cc);
    }
    const auto at = [&clip](qint64 row, qint64 col) -> ClipCell * {
        return row >= 0 && col >= 0 && row < clip.rows && col < clip.cols ? &clip.at(qint32(row), qint32(col)) : nullptr;
    };
    for (const QJsonValue &entry : root.value(QStringLiteral("comments")).toArray()) {
        const QJsonObject object = entry.toObject();
        if (ClipCell *cc = at(object.value(QStringLiteral("r")).toInt(-1), object.value(QStringLiteral("c")).toInt(-1))) {
            cc->comment = CellComment{object.value(QStringLiteral("a")).toString(), object.value(QStringLiteral("t")).toString()};
        }
    }
    for (const Hyperlink &link : hyperlinksFromJson(root.value(QStringLiteral("links")).toArray())) {
        if (ClipCell *cc = at(link.range.topLeft.row, link.range.topLeft.col)) {
            cc->link = link;
        }
    }
    for (const QJsonValue &w : root.value(QStringLiteral("cw")).toArray()) {
        clip.colWidths.append(w.toDouble());
    }
    for (const QJsonValue &h : root.value(QStringLiteral("rh")).toArray()) {
        clip.rowHeights.append(h.toDouble());
    }
    while (clip.colWidths.size() < clip.cols) {
        clip.colWidths.append(0);
    }
    while (clip.rowHeights.size() < clip.rows) {
        clip.rowHeights.append(0);
    }
    const CellRange whole{{0, 0}, {clip.rows - 1, clip.cols - 1}};
    clip.threads = commentThreadsFromJson(root.value(QStringLiteral("threads")).toObject());
    if (!validateCommentThreads(clip.threads).isEmpty()) return {};
    for (const auto &comment : clip.threads.comments) if (!whole.contains(comment.cell)) return {};
    // The clipboard cannot claim or overwrite a package part from its producer.
    clip.threads = clipThreads(clip.threads, whole);
    for (const QJsonValue &merge : root.value(QStringLiteral("merges")).toArray()) {
        if (const auto range = rangeFromJson(merge); range && rangeContains(whole, *range)) {
            clip.merges.append(*range);
        }
    }
    clip.validations = validationsFromJson(root.value(QStringLiteral("validations")).toObject());
    clip.condFormats = condFormatsFromJson(root.value(QStringLiteral("condFormats")).toObject());
    for (const QJsonValue &entry : root.value(QStringLiteral("arrays")).toArray()) {
        const QJsonObject object = entry.toObject();
        if (const auto range = rangeFromJson(object.value(QStringLiteral("b"))); range && rangeContains(whole, *range)) {
            clip.arrays.append(ClipArray{*range, object.value(QStringLiteral("f")).toString()});
        }
    }
    return clip;
}

} // namespace QindaOffice::Apps::QindaCalc
