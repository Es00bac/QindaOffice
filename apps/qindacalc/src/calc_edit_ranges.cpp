// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_edit_ranges.h"
#include "calc_edit_ranges_refs.h"
#include "calc_edit_access.h"
#include "calc_windows_identity.h"
#include "calc_host.h"
#include "standard_actions.h"
#include <QPointer>
namespace QindaOffice::Apps::QindaCalc {
using namespace QindaOffice::Calc;
namespace ActionId = Quick::ActionId;
CalcEditRanges::CalcEditRanges(CalcHost *host, QObject *parent) : QObject(parent), m_host(host)
{
    connect(host->spreadsheetDocument(), &SpreadsheetDocument::contentChanged, this, [this] { sync(); emit changed(); emit unlockChanged(); });
    connect(host->spreadsheetDocument()->editAccess(), &CalcEditAccess::changed, this, [this] { sync(); emit changed(); emit unlockChanged(); });
    // AGENT-GUARD: DocumentHost may destroy the document before its controller
    // children. A weak callback tolerates either order without accessing the
    // document from this controller's destructor or leaving a dangling `this`.
    const QPointer<CalcEditRanges> owner(this);
    host->spreadsheetDocument()->editAccess()->setPrompt([owner](qint32 s, CellAddr at, const QList<int> &candidates) {
        return owner && owner->requestUnlock(s, at, candidates);
    });
    connect(host->spreadsheetDocument()->editAccess()->windowsIdentity(), &CalcWindowsIdentity::changed, this, &CalcEditRanges::permissionsChanged);
}
CalcEditRanges::~CalcEditRanges()
{
    if (m_wait) m_wait->quit(); // ActionModel may already be gone during host teardown.
}
void CalcEditRanges::createActions(Quick::ActionModel *model)
{
    const auto make = [&](const char *id, const QString &label, const char *icon, const std::function<void()> &run) {
        auto *entry = model->add(QString::fromLatin1(id), label, {}, QString::fromLatin1(icon));
        connect(entry, &Quick::ActionEntry::triggered, this, run);
    };
    make(ActionId::kCalcAllowEditRanges, tr("Allow Edit &Ranges…"), "key-round", [this] { begin(); });
    make(ActionId::kCalcEditRangesRefresh, tr("Refresh Ranges"), "refresh-cw", [this] { m_mode = QStringLiteral("list"); refresh(); });
    make(ActionId::kCalcEditRangeNew, tr("New Range"), "plus", [this] { beginEdit(true); });
    make(ActionId::kCalcEditRangeModify, tr("Modify Range"), "pencil", [this] { beginEdit(false); });
    make(ActionId::kCalcEditRangeDelete, tr("Delete Range"), "trash-2", [this] { m_error = remove(); emit changed(); });
    make(ActionId::kCalcEditRangeSave, tr("Save Range"), "check", [this] { m_error = save(m_draft); emit changed(); });
    make(ActionId::kCalcEditRangeCancelEdit, tr("Cancel Range Edit"), "x", [this] { m_mode = QStringLiteral("list"); refresh(); });
    make(ActionId::kCalcEditRangeUseSelection, tr("Use Current Selection"), "scan", [this] { emit selectionPicked(selectionText()); });
    make(ActionId::kCalcEditRangeUnlock, tr("Unlock Range…"), "key-round", [this] { const int i = selectedIndex(); if (i >= 0) requestUnlock(sheetIndex(), {}, {i}, false); });
    make(ActionId::kCalcEditRangesRelock, tr("Lock Password Ranges Again"), "lock", [this] { m_host->spreadsheetDocument()->editAccess()->relock(); refresh(); });
    make(ActionId::kCalcEditRangeSubmitPassword, tr("Unlock Range"), "key-round", [this] { submitPassword(m_draft.value(QStringLiteral("password")).toString()); });
    make(ActionId::kCalcEditRangeCancelUnlock, tr("Cancel Unlock"), "x", [this] { finishUnlock(false); });
    createPermissionActions(model); sync();
}
void CalcEditRanges::insertMenus(Quick::MenuTree *tree) { tree->appendTo(QStringLiteral("calcReviewMenu"), Quick::MenuNode::action(QString::fromLatin1(ActionId::kCalcAllowEditRanges))); }
int CalcEditRanges::sheetIndex() const { return m_host->spreadsheetDocument()->workbook()->sheetIndex(m_sheet); }
int CalcEditRanges::selectedIndex() const
{
    const int s = sheetIndex();
    if (s < 0) return -1;
    const auto &ranges = m_host->spreadsheetDocument()->workbook()->sheetAt(s).protectedRanges();
    for (int i = 0; i < ranges.size(); ++i) if (protectedRangeAccessKey(ranges.at(i)) == m_selected) return i;
    return -1;
}
QString CalcEditRanges::definitionRefusal() const
{
    const auto *doc = m_host->spreadsheetDocument();
    if (doc->editAccess()->revision() != m_revision) return tr("The workbook changed. Refresh the range list before editing it.");
    const int s = sheetIndex();
    if (s < 0) return tr("The worksheet no longer exists.");
    const auto &sheet = doc->workbook()->sheetAt(s);
    if (!sheet.protectedRangesInitialized()) return tr("The sheet's range definitions could not be recovered.");
    if (sheet.protection().isProtected()) return tr("Unprotect this sheet before adding, modifying or deleting range definitions.");
    if (sheet.isChartSheet()) return tr("A chart sheet has no cell ranges.");
    return {};
}
QString CalcEditRanges::selectionText() const
{
    return m_host->grid() ? editRangeReferenceText(m_host->grid()->selectionAreas()) : QStringLiteral("=$A$1");
}
QString CalcEditRanges::nextTitle() const
{
    const int s = sheetIndex();
    if (s < 0) return {};
    const auto &ranges = m_host->spreadsheetDocument()->workbook()->sheetAt(s).protectedRanges();
    for (int n = 1;; ++n) {
        const auto title = tr("Range%1").arg(n);
        bool found = false;
        for (const auto &range : ranges) found = found || range.name.compare(title, Qt::CaseInsensitive) == 0;
        if (!found) return title;
    }
}
void CalcEditRanges::begin()
{
    if (m_unlockPending) return;
    finishPermissions(false);
    m_sheet = m_host->spreadsheetDocument()->workbook()->sheetName(m_host->spreadsheetDocument()->activeSheet());
    m_mode = QStringLiteral("list"); m_open = true; m_selected.clear(); refresh(); emit dialogRequested();
}
void CalcEditRanges::finish() { finishPermissions(false); m_open = false; m_draft.clear(); m_rangeDescriptor.clear(); sync(); }
void CalcEditRanges::refresh()
{
    m_revision = m_host->spreadsheetDocument()->editAccess()->revision();
    const int s = sheetIndex();
    if (s >= 0 && selectedIndex() < 0) {
        const auto &ranges = m_host->spreadsheetDocument()->workbook()->sheetAt(s).protectedRanges();
        m_selected = ranges.isEmpty() ? QByteArray{} : protectedRangeAccessKey(ranges.first());
    }
    m_initialRefs.clear(); m_error.clear(); ++m_epoch; sync(); emit changed();
}
void CalcEditRanges::select(int index)
{
    const int s = sheetIndex();
    if (s < 0 || m_mode != QLatin1String("list") || m_permissionsOpen) return;
    const auto &ranges = m_host->spreadsheetDocument()->workbook()->sheetAt(s).protectedRanges();
    m_selected = index >= 0 && index < ranges.size() ? protectedRangeAccessKey(ranges.at(index)) : QByteArray{};
    m_error.clear(); ++m_epoch; sync(); emit changed();
}
void CalcEditRanges::sync()
{
    auto *model = m_host->actions();
    const bool current = m_host->spreadsheetDocument()->editAccess()->revision() == m_revision;
    const bool list = m_mode == QLatin1String("list"), selected = selectedIndex() >= 0;
    const bool editing = m_open && !m_unlockPending && !m_permissionsOpen && definitionRefusal().isEmpty();
    const auto enabled = [&](const char *id, bool on) { model->setEnabled(QString::fromLatin1(id), on); };
    enabled(ActionId::kCalcAllowEditRanges, !m_unlockPending && !m_permissionsOpen);
    enabled(ActionId::kCalcEditRangesRefresh, m_open && !m_unlockPending && !m_permissionsOpen);
    enabled(ActionId::kCalcEditRangeNew, editing && list);
    enabled(ActionId::kCalcEditRangeModify, editing && list && selected);
    enabled(ActionId::kCalcEditRangeDelete, editing && list && selected);
    enabled(ActionId::kCalcEditRangeSave, editing && !list && !m_permissionsOpen);
    enabled(ActionId::kCalcEditRangeCancelEdit, m_open && !list && !m_unlockPending && !m_permissionsOpen);
    enabled(ActionId::kCalcEditRangeUseSelection, editing && !list && m_host->spreadsheetDocument()->activeSheet() == sheetIndex());
    const int s = sheetIndex();
    const auto &book = *m_host->spreadsheetDocument()->workbook();
    const bool protectedSheet = s >= 0 && book.sheetAt(s).protection().isProtected();
    enabled(ActionId::kCalcEditRangeUnlock, m_open && list && current && selected && protectedSheet && !m_unlockPending && !m_permissionsOpen
        && book.sheetAt(s).protection().enabled
        && !m_host->spreadsheetDocument()->editAccess()->isUnlocked(s, selectedIndex()));
    enabled(ActionId::kCalcEditRangesRelock, m_open && protectedSheet && !m_unlockPending && !m_permissionsOpen);
    enabled(ActionId::kCalcEditRangeSubmitPassword, m_unlockPending && !m_checkingPassword && m_unlockRevision == m_host->spreadsheetDocument()->editAccess()->revision());
    enabled(ActionId::kCalcEditRangeCancelUnlock, m_unlockPending);
    syncPermissions();
}
QVariantMap CalcEditRanges::state() const
{
    const auto &book = *m_host->spreadsheetDocument()->workbook();
    const int s = sheetIndex(), selected = selectedIndex();
    QVariantList definitions;
    QVariantMap current;
    if (s >= 0) for (int i = 0; i < book.sheetAt(s).protectedRanges().size(); ++i) {
        const auto &range = book.sheetAt(s).protectedRanges().at(i);
        const auto refs = range.referencesKnown ? editRangeReferenceText(range.areas) : range.unreadReference;
        QVariantMap record{{QStringLiteral("title"), range.name}, {QStringLiteral("refs"), refs},
            {QStringLiteral("label"), range.name + QStringLiteral(" — ") + refs}, {QStringLiteral("password"), range.hasPassword()},
            {QStringLiteral("known"), range.referencesKnown}, {QStringLiteral("unlocked"), m_host->spreadsheetDocument()->editAccess()->isUnlocked(s, i)},
            {QStringLiteral("identityAllowed"), m_host->spreadsheetDocument()->editAccess()->identityAllows(s, i)},
            {QStringLiteral("descriptor"), range.securityDescriptor}, {QStringLiteral("hasDescriptor"), !range.securityDescriptor.isEmpty() || range.sourceXml.contains("securityDescriptor")}};
        definitions.append(record); if (i == selected) current = record;
    }
    if (m_mode == QLatin1String("new")) current = {{QStringLiteral("title"), nextTitle()}, {QStringLiteral("refs"), m_initialRefs}};
    else if (!m_initialRefs.isEmpty()) current.insert(QStringLiteral("refs"), m_initialRefs);
    return {{QStringLiteral("sheet"), m_sheet}, {QStringLiteral("definitions"), definitions}, {QStringLiteral("selected"), selected},
        {QStringLiteral("current"), current}, {QStringLiteral("mode"), m_mode}, {QStringLiteral("error"), m_error},
        {QStringLiteral("refusal"), definitionRefusal()}, {QStringLiteral("epoch"), m_epoch},
        {QStringLiteral("stale"), m_revision != m_host->spreadsheetDocument()->editAccess()->revision()},
        {QStringLiteral("contentProtected"), s >= 0 && book.sheetAt(s).protection().enabled},
        {QStringLiteral("protectedSheet"), s >= 0 && book.sheetAt(s).protection().isProtected()}};
}
QString CalcEditRanges::runCommand(const QString &id, const QVariantMap &draft)
{
    if (!id.startsWith(QLatin1String("calcEditRange"))) return tr("Unknown editable-range command.");
    m_draft = draft; m_error.clear(); sync();
    const auto *entry = m_host->actions()->entry(id);
    if (!entry || !entry->isEnabled()) m_error = definitionRefusal().isEmpty() ? tr("This range command is not available.") : definitionRefusal();
    else m_host->actions()->trigger(id);
    m_draft.clear(); emit changed(); return m_error;
}
} // namespace QindaOffice::Apps::QindaCalc
