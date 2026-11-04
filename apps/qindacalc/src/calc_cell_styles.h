// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Home ▸ Styles ▸ Cell Styles (M107, D-124): Excel's gallery of cell styles —
// Custom first, then Good, Bad and Neutral, Data and Model, Titles and
// Headings, Themed Cell Styles, Number Format — drawn as live previews of the
// style's own font, fill and lines; applying one to the selection; New Cell
// Style, Modify (name, "Style includes" Number / Alignment / Font / Border /
// Fill / Protection, and Format… — Format Cells over the style itself),
// Duplicate, Delete, and Merge Styles from another workbook file. The styles
// are model state (calc_engine's named_styles.h): applying copies the groups
// the style includes and links the cells to it, modifying carries the change
// into every cell that still follows the style, one undo step each.

#include "cell_style.h"
#include "named_styles.h"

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

class CalcCellStyles final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by CalcHost.")
public:
    explicit CalcCellStyles(CalcHost *host);

    void createActions(Quick::ActionModel *model);
    void insertMenus(Quick::MenuTree *tree);

    // The gallery: [{id, label, items: [{id, label, name, fill, ink, bold, italic, size, line…}]}].
    Q_INVOKABLE QVariantList gallery() const;
    // Applies the style `name` to the selection; one undo step ("" or why not).
    Q_INVOKABLE QString apply(const QString &name);

    // New Cell Style (name ""), Modify (an existing name): the dialog's state — {name, original,
    // includes: [bool × 6], groups: [{label, text}], isBuiltin}. The format is held here
    // between calls; formatCells.beginStyleEdit works on it.
    Q_INVOKABLE QVariantMap begin(const QString &name);
    Q_INVOKABLE QVariantMap refresh() const; // the descriptions after Format… changed the format
    // OK: the name (validated), which groups it includes. "" or Excel's message.
    Q_INVOKABLE QString save(const QString &name, const QVariantList &includes);
    Q_INVOKABLE QString duplicate(const QString &name);
    Q_INVOKABLE bool remove(const QString &name);
    // Merge Styles: the styles of the workbook file at `path` come in; `replace` takes the incoming
    // definition of a style that has the same name. {merged, error}.
    Q_INVOKABLE QVariantMap merge(const QString &path, bool replace);

    // The draft format (Format… edits it).
    [[nodiscard]] CalcEng::CellStyle draftFormat() const { return m_draft.format; }
    void setDraftFormat(const CalcEng::CellStyle &format) { m_draft.format = format; }

signals:
    void galleryRequested();
    void dialogRequested(const QString &name); // "" for New
    void mergeRequested();

private:
    [[nodiscard]] QVariantMap description() const;

    CalcHost *m_host;
    CalcEng::NamedStyle m_draft;
    QString m_original; // the style Modify edits ("" for a new one)
};

} // namespace QindaOffice::Apps::QindaCalc
