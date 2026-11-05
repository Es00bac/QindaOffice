// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_accessibility.h"
#include "calc_host.h"
#include "standard_actions.h"
#include "number_format_catalog.h"
#include <QTimer>

namespace QindaOffice::Apps::QindaCalc {
using namespace QindaOffice::Calc;
namespace ActionId = Quick::ActionId;
CalcAccessibility::CalcAccessibility(CalcHost *host, QObject *parent) : QObject(parent), m_host(host)
{
    connect(host->spreadsheetDocument(), &SpreadsheetDocument::contentChanged, this, [this] {
        ++m_revision;
        sync();
        emit changed();
        if (!m_active || m_pending) return;
        m_pending = true;
        QTimer::singleShot(0, this, [this] { m_pending = false; if (m_active && m_scanned != m_revision) refresh(); });
    });
}
void CalcAccessibility::createActions(Quick::ActionModel *model)
{
    const auto make = [&](const char *id, const QString &label, const char *icon, const std::function<void()> &run) {
        auto *entry = model->add(QString::fromLatin1(id), label, {}, QString::fromLatin1(icon));
        connect(entry, &Quick::ActionEntry::triggered, this, run);
    };
    make(ActionId::kCalcCheckAccessibility, tr("Check &Accessibility…"), "accessibility", [this] { begin(); });
    make(ActionId::kCalcAccessibilityRefresh, tr("Refresh Check"), "refresh-cw", [this] { refresh(); });
    make(ActionId::kCalcAccessibilityGoTo, tr("Go to Finding"), "locate-fixed", [this] { m_error = goTo(); emit changed(); });
    make(ActionId::kCalcAccessibilityApply, tr("Apply Accessibility Fix"), "check", [this] { m_error = apply(m_draft); emit changed(); });
    make(ActionId::kCalcAccessibilityPrevious, tr("Previous Findings"), "chevron-left", [this] { page(-1); });
    make(ActionId::kCalcAccessibilityNext, tr("Next Findings"), "chevron-right", [this] { page(1); });
    sync();
}
void CalcAccessibility::insertMenus(Quick::MenuTree *tree)
{
    tree->appendTo(QStringLiteral("calcReviewMenu"), Quick::MenuNode::action(QString::fromLatin1(ActionId::kCalcCheckAccessibility)));
}
void CalcAccessibility::begin()
{
    m_active = true;
    m_firstFinding = 0;
    m_error.clear();
    refresh();
    emit dialogRequested();
}
void CalcAccessibility::finish() { m_active = false; sync(); }
void CalcAccessibility::refresh()
{
    const auto selected = current().key;
    const auto font = m_host->grid() ? m_host->grid()->cellFont() : QFont();
    m_scan = scanAccessibility(*m_host->spreadsheetDocument()->workbook(), font, 2000, m_firstFinding);
    const auto count = m_scan.errors + m_scan.warnings;
    if (m_firstFinding > 0 && m_scan.issues.isEmpty()) {
        m_firstFinding = count > 0 ? ((count - 1) / 2000) * 2000 : 0;
        m_scan = scanAccessibility(*m_host->spreadsheetDocument()->workbook(), font, 2000, m_firstFinding);
    }
    m_scanned = m_revision;
    if (m_objectMode) {
        m_object = m_scan.objects.isEmpty() ? -1 : qBound(0, m_object, int(m_scan.objects.size()) - 1);
        for (int i = 0; i < m_scan.objects.size(); ++i)
            if (QString::number(m_scan.objects.at(i).sheet) + QLatin1Char('|') + m_scan.objects.at(i).object.key == selected) m_object = i;
    } else {
        m_issue = m_scan.issues.isEmpty() ? -1 : qBound(0, m_issue, int(m_scan.issues.size()) - 1);
        for (int i = 0; i < m_scan.issues.size(); ++i) if (m_scan.issues.at(i).id == selected) m_issue = i;
    }
    sync();
    emit changed();
}
void CalcAccessibility::selectIssue(int index)
{
    m_objectMode = false;
    m_issue = index >= 0 && index < m_scan.issues.size() ? index : -1;
    m_error.clear(); sync(); emit changed();
}
void CalcAccessibility::selectObject(int index)
{
    m_objectMode = true;
    m_object = index >= 0 && index < m_scan.objects.size() ? index : -1;
    m_error.clear(); sync(); emit changed();
}
void CalcAccessibility::page(int direction)
{
    m_firstFinding = qMax(qint64(0), m_firstFinding + direction * qint64(2000));
    m_issue = 0;
    m_error.clear();
    refresh();
}
CalcAccessibility::Current CalcAccessibility::current() const
{
    Current item;
    const auto &book = *m_host->spreadsheetDocument()->workbook();
    if (m_objectMode && m_object >= 0 && m_object < m_scan.objects.size()) {
        const auto &record = m_scan.objects.at(m_object);
        item.sheet = record.sheet;
        item.object = &record.object;
        item.key = QString::number(item.sheet) + QLatin1Char('|') + item.object->key;
    } else if (!m_objectMode && m_issue >= 0 && m_issue < m_scan.issues.size()) {
        item.issue = &m_scan.issues.at(m_issue);
        item.sheet = item.issue->sheet;
        item.key = item.issue->id;
        item.details = item.issue->details;
        for (const auto &record : m_scan.objects) if (record.sheet == item.sheet && record.object.key == item.issue->objectKey) {
            item.object = &record.object;
            break;
        }
    }
    if (item.sheet < 0 || item.sheet >= book.sheetCount()) { item.sheet = -1; return item; }
    item.location = book.sheetName(item.sheet);
    if (book.sheetAt(item.sheet).isHidden()) item.location += tr(" (hidden)");
    CellAddr cell = item.object ? item.object->cell : item.issue ? item.issue->range.topLeft : CellAddr{};
    if (cell.isValid() && !book.sheetAt(item.sheet).isChartSheet()) item.location += QLatin1Char('!') + addrText(cell);
    if (item.object) {
        item.mode = QStringLiteral("alt");
        item.actionText = tr("Apply Alt Text");
        if (!item.object->name.isEmpty()) item.location += QStringLiteral(" — ") + item.object->name;
        if (item.details.isEmpty()) item.details = tr("Describe this object's purpose. Mark it decorative only if it adds no information.");
    } else if (item.issue) {
        switch (item.issue->rule) {
        case AccessibilityRule::SheetName: item.mode = QStringLiteral("rename"); item.actionText = tr("Rename Sheet"); break;
        case AccessibilityRule::BlankSheet: item.mode = QStringLiteral("delete"); item.actionText = tr("Delete Blank Sheet"); break;
        case AccessibilityRule::TableHeaders: item.mode = QStringLiteral("headers"); item.actionText = tr("Add Header Row"); break;
        case AccessibilityRule::MergedCells: item.mode = QStringLiteral("unmerge"); item.actionText = tr("Unmerge Cells"); break;
        case AccessibilityRule::NegativeColor: item.mode = QStringLiteral("format"); item.actionText = tr("Apply Number Format"); break;
        case AccessibilityRule::TextContrast: item.mode = QStringLiteral("contrast"); item.actionText = tr("Use Black Text on White"); break;
        default: item.mode = QStringLiteral("manual"); break;
        }
    }
    item.refusal = refusal(item);
    return item;
}
QString CalcAccessibility::refusal(const Current &item) const
{
    if (m_scanned != m_revision) return tr("The workbook changed. Refresh the check before applying a fix.");
    if (item.sheet < 0) return tr("Select a finding or drawing object.");
    const auto &book = *m_host->spreadsheetDocument()->workbook();
    const auto &sheet = book.sheetAt(item.sheet);
    if (item.mode == QLatin1String("manual")) return tr("Use the table tools to resize or move these tables into separate rectangles.");
    if ((item.mode == QLatin1String("rename") || item.mode == QLatin1String("delete")) && book.protection.lockStructure)
        return tr("Unprotect the workbook structure before changing sheets.");
    if (item.mode == QLatin1String("delete") && book.sheetCount() <= 1) return tr("A workbook must keep at least one sheet.");
    if (item.mode == QLatin1String("delete") && !sheet.isHidden()) {
        int visible = 0;
        for (int s = 0; s < book.sheetCount(); ++s) if (!book.sheetAt(s).isHidden()) ++visible;
        if (visible <= 1) return tr("A workbook must keep at least one visible sheet.");
    }
    if (sheet.protection().enabled) {
        if (item.mode == QLatin1String("alt") && sheet.protection().objects) return tr("Unprotect the sheet before editing object descriptions.");
        if (item.mode == QLatin1String("headers")) return tr("Unprotect the sheet before changing table headers.");
        const bool cellLocked = item.issue && book.isCellLocked(item.sheet, item.issue->range.topLeft);
        if ((item.mode == QLatin1String("unmerge") || ((item.mode == QLatin1String("contrast") || item.mode == QLatin1String("format")) && cellLocked)) && sheet.protection().formatCells)
            return tr("Sheet protection prevents changing cell formats.");
        if (item.mode == QLatin1String("contrast") && !sheet.condFormats().isEmpty()) return tr("Unprotect the sheet before overriding conditional formatting.");
    }
    return {};
}
void CalcAccessibility::sync()
{
    const auto item = current();
    const bool valid = item.sheet >= 0;
    const auto &book = *m_host->spreadsheetDocument()->workbook();
    auto *model = m_host->actions();
    model->setEnabled(QString::fromLatin1(ActionId::kCalcAccessibilityRefresh), m_active);
    model->setEnabled(QString::fromLatin1(ActionId::kCalcAccessibilityGoTo), m_active && m_scanned == m_revision && valid && !book.sheetAt(item.sheet).isHidden());
    model->setEnabled(QString::fromLatin1(ActionId::kCalcAccessibilityApply), m_active && valid && item.refusal.isEmpty());
    model->setEnabled(QString::fromLatin1(ActionId::kCalcAccessibilityPrevious), m_active && !m_objectMode && m_firstFinding > 0);
    model->setEnabled(QString::fromLatin1(ActionId::kCalcAccessibilityNext), m_active && !m_objectMode && m_firstFinding + m_scan.issues.size() < m_scan.errors + m_scan.warnings);
}
QString CalcAccessibility::runCommand(const QString &id, const QVariantMap &draft)
{
    if (id != QLatin1String(ActionId::kCalcAccessibilityRefresh) && id != QLatin1String(ActionId::kCalcAccessibilityGoTo)
        && id != QLatin1String(ActionId::kCalcAccessibilityApply) && id != QLatin1String(ActionId::kCalcAccessibilityPrevious)
        && id != QLatin1String(ActionId::kCalcAccessibilityNext)) return tr("Unknown accessibility command.");
    m_draft = draft;
    m_error.clear();
    sync();
    const auto *entry = m_host->actions()->entry(id);
    if (!entry || !entry->isEnabled()) m_error = current().refusal.isEmpty() ? tr("This accessibility command is not available.") : current().refusal;
    else m_host->actions()->trigger(id);
    m_draft.clear();
    emit changed();
    return m_error;
}
QString CalcAccessibility::goTo()
{
    const auto item = current();
    if (item.sheet < 0 || m_scanned != m_revision) return tr("Refresh the check before navigating.");
    const auto &book = *m_host->spreadsheetDocument()->workbook();
    if (book.sheetAt(item.sheet).isHidden()) return tr("Unhide this sheet before navigating to it.");
    int view = 0;
    for (int s = 0; s < item.sheet; ++s) if (!book.sheetAt(s).isHidden()) ++view;
    m_host->setActiveSheet(view);
    if (auto *grid = m_host->grid()) {
        const auto at = item.object ? item.object->cell : item.issue ? item.issue->range.topLeft : CellAddr{};
        if (at.isValid() && !book.sheetAt(item.sheet).isChartSheet()) grid->setCursorCell(at);
        if (item.object && item.object->kind == IO::InventoryObject::Kind::Chart && item.object->modelIndex >= 0) grid->selectChart(item.object->modelIndex);
        if (item.object && item.object->kind == IO::InventoryObject::Kind::Image && item.object->modelIndex >= 0) grid->selectPicture(book.images.at(item.object->modelIndex).id);
        if (item.object && item.object->kind == IO::InventoryObject::Kind::Shape && item.object->modelIndex >= 0) grid->selectShape(book.shapes.at(item.object->modelIndex).id);
        if (item.object && item.object->kind == IO::InventoryObject::Kind::Selector && item.object->modelIndex >= 0) grid->selectSelector(book.selectorViews.at(item.object->modelIndex).id);
    }
    return {};
}
QVariantMap CalcAccessibility::state() const
{
    const auto &book = *m_host->spreadsheetDocument()->workbook();
    const auto item = current();
    QVariantList findings, objects;
    for (const auto &issue : m_scan.issues) {
        QString location = issue.sheet >= 0 && issue.sheet < book.sheetCount() ? book.sheetName(issue.sheet) : tr("Removed sheet");
        if (issue.range.topLeft.isValid()) location += QLatin1Char('!') + addrText(issue.range.topLeft);
        findings.append(QVariantMap{{QStringLiteral("id"), issue.id}, {QStringLiteral("label"), (issue.error ? tr("Error: ") : tr("Warning: "))
            + accessibilityRuleLabel(issue.rule) + QStringLiteral(" — ") + location},
            {QStringLiteral("rule"), int(issue.rule)}, {QStringLiteral("sheet"), issue.sheet}, {QStringLiteral("cell"), addrText(issue.range.topLeft)}});
    }
    for (const auto &record : m_scan.objects) {
        const auto &object = record.object;
        const auto name = object.name.isEmpty() ? tr("Drawing object") : object.name;
        const auto sheet = record.sheet >= 0 && record.sheet < book.sheetCount() ? book.sheetName(record.sheet) : tr("Removed sheet");
        objects.append(QVariantMap{{QStringLiteral("label"), sheet + QStringLiteral(" — ") + name}});
    }
    QVariantMap current{{QStringLiteral("key"), item.key}, {QStringLiteral("mode"), item.mode},
        {QStringLiteral("location"), item.location}, {QStringLiteral("details"), item.details}, {QStringLiteral("refusal"), item.refusal},
        {QStringLiteral("actionText"), item.actionText}, {QStringLiteral("title"), item.object ? item.object->title : QString()},
        {QStringLiteral("description"), item.object ? item.object->description : QString()}, {QStringLiteral("decorative"), item.object && item.object->decorative}};
    if (item.sheet >= 0) current.insert(QStringLiteral("sheetName"), book.sheetName(item.sheet));
    if (item.issue && item.mode == QLatin1String("format") && item.sheet >= 0) {
        const auto *style = book.style(book.sheetAt(item.sheet).styleIdAt(item.issue->range.topLeft));
        const auto code = style ? style->numberFormat : QStringLiteral("General");
        auto choice = choiceFor(code);
        if (choice.category == NumberCategory::Number || choice.category == NumberCategory::Currency) choice.negative = 0;
        current.insert(QStringLiteral("format"), codeFor(choice));
    }
    const bool valid = item.sheet >= 0;
    return {{QStringLiteral("issues"), findings}, {QStringLiteral("objects"), objects}, {QStringLiteral("current"), current},
        {QStringLiteral("issueIndex"), m_issue}, {QStringLiteral("objectIndex"), m_object}, {QStringLiteral("objectMode"), m_objectMode},
        {QStringLiteral("errors"), m_scan.errors}, {QStringLiteral("warnings"), m_scan.warnings}, {QStringLiteral("checkedCells"), m_scan.checkedCells},
        {QStringLiteral("coverage"), m_scan.coverage}, {QStringLiteral("truncated"), m_scan.truncated}, {QStringLiteral("epoch"), m_scanned},
        {QStringLiteral("stale"), m_revision != m_scanned}, {QStringLiteral("error"), m_error},
        {QStringLiteral("firstFinding"), m_scan.issues.isEmpty() ? 0 : m_firstFinding + 1},
        {QStringLiteral("lastFinding"), m_firstFinding + m_scan.issues.size()}, {QStringLiteral("totalFindings"), m_scan.errors + m_scan.warnings},
        {QStringLiteral("hasPrevious"), m_firstFinding > 0}, {QStringLiteral("hasNext"), m_firstFinding + m_scan.issues.size() < m_scan.errors + m_scan.warnings},
        {QStringLiteral("canApply"), m_active && valid && item.refusal.isEmpty()},
        {QStringLiteral("canGoTo"), m_active && m_revision == m_scanned && valid && !book.sheetAt(item.sheet).isHidden()},
        {QStringLiteral("navigationReason"), valid && book.sheetAt(item.sheet).isHidden() ? tr("Unhide this sheet before navigating to it.") : QString()}};
}
} // namespace QindaOffice::Apps::QindaCalc
