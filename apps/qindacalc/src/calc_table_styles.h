// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Format as Table and Table Design's style commands (M107, D-124): Excel's
// gallery of 60 built-in table styles (Light 1–21, Medium 1–28, Dark 1–11)
// and the workbook's own, each drawn as the table it makes; applying one to
// the table under the cursor or to a range (which becomes a table); Table
// Style Options (Header Row, Total Row, Banded Rows, First Column, Last
// Column, Banded Columns, Filter Button); Clear; and New Table Style — a
// name, the elements (whole table, header row, stripes, columns, corner
// cells…) each with a font, fill and borders — saved in the workbook (its
// `tableStyles`) with Set as default table style for this document. Every
// change is one undo step through the engine's table_options.h.

#include "table_styles.h"

#include <QObject>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

namespace QindaOffice::Quick {
class ActionModel;
class MenuTree;
}

namespace QindaOffice::Apps::QindaCalc {

namespace CalcEng = QindaOffice::Calc;

class CalcHost;

class CalcTableStyles final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by CalcHost.")
public:
    explicit CalcTableStyles(CalcHost *host);

    void createActions(Quick::ActionModel *model);
    void insertMenus(Quick::MenuTree *tree);
    void sync(Quick::ActionModel *model);

    // The gallery: [{id, label, items: [{id, label, current, cells: [20 × {fill, ink, bold, left…}]}]}]
    // (Custom, Light, Medium, Dark); the preview is a header and four rows of four columns.
    Q_INVOKABLE QVariantList gallery() const;
    // Format as Table (a range becomes a table) or restyle the table under the cursor; "" or why not.
    Q_INVOKABLE QString apply(const QString &name);
    Q_INVOKABLE QString clear();
    // The state of the options for the table under the cursor: {inTable, headerRow, … style}.
    Q_INVOKABLE QVariantMap options() const;
    Q_INVOKABLE QString setOption(const QString &key, bool on);

    // New / Modify Table Style: the dialog's state {name, original, makeDefault, elements: [{type, label, set,
    // stripe}]}; one element's format; the answers.
    Q_INVOKABLE QVariantMap begin(const QString &name);
    Q_INVOKABLE QVariantMap element(const QString &type) const;
    Q_INVOKABLE void setElement(const QString &type, const QVariantMap &format);
    Q_INVOKABLE QVariantList draftPreview() const;
    Q_INVOKABLE QString save(const QString &name, bool makeDefault);
    Q_INVOKABLE QString duplicate(const QString &name);
    Q_INVOKABLE bool remove(const QString &name);
    // The default table style of the workbook ("Set as default").
    Q_INVOKABLE QString defaultStyle() const;

signals:
    void galleryRequested();
    void dialogRequested(const QString &name); // "" for New
    void tableChanged();

private:
    [[nodiscard]] QVariantList previewCells(const CalcEng::TableStyleDef &style) const;
    [[nodiscard]] int tableIndexAtCursor() const;

    CalcHost *m_host;
    CalcEng::TableStyleDef m_draft;
    QString m_original;
};

} // namespace QindaOffice::Apps::QindaCalc
