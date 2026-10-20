// SPDX-License-Identifier: GPL-3.0-or-later
#include "drive_browser.h"

#include "drive_cache.h"
#include "drive_client.h"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QLocale>

namespace QindaOffice::Quick {

using namespace Cloud;

namespace {

constexpr int kAutoFillRows = 20;    // keep fetching while a filtered page shows fewer rows
constexpr int kAutoFillPages = 6;

QString placeName(const QString &place)
{
    if (place == QLatin1String("shared")) return DriveBrowser::tr("Shared with me");
    if (place == QLatin1String("recent")) return DriveBrowser::tr("Recent");
    if (place == QLatin1String("starred")) return DriveBrowser::tr("Starred");
    return DriveBrowser::tr("My Drive");
}

} // namespace

DriveBrowser::DriveBrowser(HubProvider hub, QObject *parent)
    : QObject(parent)
    , m_hub(std::move(hub))
{
}

QStringList DriveBrowser::suffixesOf(const QString &filter)
{
    const int open = filter.indexOf(QLatin1Char('('));
    const int close = filter.lastIndexOf(QLatin1Char(')'));
    QStringList out;
    if (open < 0 || close < open) return {QStringLiteral("*")};
    for (const QString &pattern : filter.mid(open + 1, close - open - 1).split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
        const int dot = pattern.lastIndexOf(QLatin1Char('.'));
        out.append(dot >= 0 ? pattern.mid(dot + 1).toLower() : pattern.toLower());
    }
    return out.isEmpty() ? QStringList{QStringLiteral("*")} : out;
}

bool DriveBrowser::matchesFilter(const DriveFile &file, const QString &filter)
{
    if (file.isFolder()) return true;
    const QStringList suffixes = suffixesOf(filter);
    if (file.isNative()) {
        return suffixes.contains(QStringLiteral("*")) || suffixes.contains(suffixForMime(exportMimeFor(file.mimeType)));
    }
    if (suffixes.contains(QStringLiteral("*"))) return true;
    return suffixes.contains(QFileInfo(file.name).suffix().toLower());
}

QString DriveBrowser::accountId() const
{
    return m_accountRows.value(m_accountIndex).toMap().value(QStringLiteral("id")).toString();
}

QVariantList DriveBrowser::breadcrumb() const
{
    QVariantList out{QVariantMap{{QStringLiteral("id"), QString()}, {QStringLiteral("name"), placeName(m_place)}}};
    for (const Crumb &c : m_crumbs) out.append(QVariantMap{{QStringLiteral("id"), c.id}, {QStringLiteral("name"), c.name}});
    return out;
}

bool DriveBrowser::canSaveHere() const
{
    return m_mode == QLatin1String("save") && m_accountIndex >= 0 && m_search.isEmpty()
        && (!m_crumbs.isEmpty() || m_place == QLatin1String("mydrive"));
}

QString DriveBrowser::emptyText() const
{
    if (m_busy || !m_notice.isEmpty()) return {};
    if (!m_search.isEmpty()) return tr("No files match “%1”.").arg(m_search);
    return m_crumbs.isEmpty() && m_place == QLatin1String("mydrive") ? tr("This Drive is empty.") : tr("Nothing here.");
}

void DriveBrowser::setBusy(bool busy)
{
    if (m_busy == busy) return;
    m_busy = busy;
    emit busyChanged();
}

void DriveBrowser::setNotice(const QString &kind, const QString &text, const QString &action, const QString &label)
{
    m_notice = kind.isEmpty() ? QVariantMap()
                              : QVariantMap{{QStringLiteral("kind"), kind}, {QStringLiteral("text"), text},
                                            {QStringLiteral("action"), action}, {QStringLiteral("actionLabel"), label}};
    m_noticeAction = action;
    emit noticeChanged();
}

void DriveBrowser::clearNotice()
{
    if (!m_notice.isEmpty()) setNotice({}, {});
}

void DriveBrowser::noticeFromStatus(const DriveStatus &s)
{
    using K = DriveStatus::Kind;
    switch (s.kind) {
    case K::SignInRequired: setNotice(QStringLiteral("signIn"), s.message, QStringLiteral("signIn"), tr("Sign in to Google")); break;
    case K::ConsentRequired: setNotice(QStringLiteral("consent"), s.message, QStringLiteral("signIn"), tr("Sign in again")); break;
    case K::NoClient: setNotice(QStringLiteral("noClient"), s.message); break;
    case K::Offline: setNotice(QStringLiteral("offline"), s.message, QStringLiteral("retry"), tr("Try again")); break;
    case K::Cancelled: break;
    default: setNotice(QStringLiteral("error"), s.message, QStringLiteral("retry"), tr("Try again")); break;
    }
}

void DriveBrowser::setTransfer(bool on, const QString &text, double progress)
{
    m_transferring = on;
    m_transferText = text;
    m_progress = progress;
    emit transferChanged();
}

// ---- opening the dialog -----------------------------------------------------

void DriveBrowser::begin(const QString &mode, const QStringList &filters, const QString &suggestedName)
{
    end();
    m_mode = mode == QLatin1String("save") ? mode : QStringLiteral("open");
    m_filters = filters.isEmpty() ? QStringList{tr("All files (*)")} : filters;
    m_filterIndex = 0;
    m_suggestedName = suggestedName;
    m_place = QStringLiteral("mydrive");
    m_crumbs.clear();
    m_search.clear();
    m_raw.clear();
    m_items.clear();
    m_shown.clear();
    m_nextToken.clear();
    emit modeChanged();
    emit filtersChanged();
    emit locationChanged();
    emit itemsChanged();
    clearNotice();
    openAccountList();
}

void DriveBrowser::openAccountList()
{
    DriveHub *h = hub();
    m_accountRows.clear();
    m_accountIndex = -1;
    if (h != nullptr) h->reloadAccounts();
    if (h == nullptr || h->accounts().accounts().isEmpty()) {
        emit accountsChanged();
        setNotice(QStringLiteral("noAccounts"), h != nullptr ? h->accounts().emptyExplanation()
                                                           : tr("Google Drive is not available here."));
        return;
    }
    int index = 0;
    for (const Mail::MailAccount &account : h->accounts().accounts()) {
        if (account.id == m_lastAccountId) index = m_accountRows.size();
        m_accountRows.append(QVariantMap{{QStringLiteral("id"), account.id},
                                         {QStringLiteral("label"), account.emailAddress.isEmpty() ? account.displayName
                                                                                                  : account.emailAddress}});
    }
    m_accountIndex = index;
    m_lastAccountId = accountId();
    emit accountsChanged();
    refresh();
}

void DriveBrowser::selectAccount(int index)
{
    if (index < 0 || index >= m_accountRows.size() || index == m_accountIndex) return;
    m_accountIndex = index;
    m_lastAccountId = accountId();
    m_crumbs.clear();
    m_search.clear();
    emit accountsChanged();
    emit locationChanged();
    refresh();
}

void DriveBrowser::selectPlace(const QString &place)
{
    m_place = place;
    m_crumbs.clear();
    m_search.clear();
    emit locationChanged();
    refresh();
}

void DriveBrowser::enterFolder(const QString &id, const QString &name)
{
    m_crumbs.append({id, name});
    m_search.clear();
    emit locationChanged();
    refresh();
}

void DriveBrowser::goToCrumb(int index)
{
    if (index < 0 || index > m_crumbs.size()) return;
    m_crumbs.resize(index);
    m_search.clear();
    emit locationChanged();
    refresh();
}

void DriveBrowser::search(const QString &text)
{
    const QString trimmed = text.trimmed();
    if (trimmed == m_search) return;
    m_search = trimmed;
    emit locationChanged();
    refresh();
}

void DriveBrowser::setFilterIndex(int index)
{
    if (index < 0 || index >= m_filters.size() || index == m_filterIndex) return;
    m_filterIndex = index;
    emit filtersChanged();
    rebuildItems();
    if (hasMore() && m_items.size() < kAutoFillRows) fetchPage(true);
}

// ---- listing -----------------------------------------------------------------

void DriveBrowser::end()
{
    ++m_generation;
    if (m_listJob) m_listJob->cancel();
    if (m_transferJob) m_transferJob->cancel();
    setBusy(false);
    if (m_transferring) setTransfer(false);
}

void DriveBrowser::resetListing()
{
    ++m_generation;
    if (m_listJob) m_listJob->cancel();
    m_raw.clear();
    m_nextToken.clear();
    m_autoPages = 0;
    rebuildItems();
}

void DriveBrowser::refresh()
{
    clearNotice();
    resetListing();
    if (m_accountIndex < 0) return;
    fetchPage(false);
}

void DriveBrowser::loadMore()
{
    if (hasMore() && !m_busy) fetchPage(false);
}

void DriveBrowser::fetchPage(bool autoFill)
{
    DriveHub *h = hub();
    DriveClient *client = h != nullptr ? h->client(accountId()) : nullptr;
    if (client == nullptr) {
        setNotice(QStringLiteral("noAccounts"), h != nullptr ? h->accounts().emptyExplanation() : QString());
        return;
    }
    DriveListQuery query;
    if (!m_search.isEmpty()) query.search = m_search;
    else if (!m_crumbs.isEmpty()) query.folderId = m_crumbs.last().id;
    else if (m_place == QLatin1String("shared")) query.place = DrivePlace::SharedWithMe;
    else if (m_place == QLatin1String("recent")) query.place = DrivePlace::Recent;
    else if (m_place == QLatin1String("starred")) query.place = DrivePlace::Starred;
    const int generation = m_generation;
    if (autoFill) ++m_autoPages;
    setBusy(true);
    m_listJob = client->list(query, m_nextToken, [this, generation](const DriveStatus &status, const DriveListPage &page) {
        if (generation != m_generation) return;   // the user moved on
        setBusy(false);
        if (!status.ok()) {
            noticeFromStatus(status);
            emit itemsChanged();
            return;
        }
        m_raw.append(page.files);
        m_nextToken = page.nextPageToken;
        rebuildItems();
        if (hasMore() && m_items.size() < kAutoFillRows && m_autoPages < kAutoFillPages) fetchPage(true);
    });
}

QString DriveBrowser::kindText(const DriveFile &f) const
{
    if (f.isFolder()) return tr("Folder");
    if (f.mimeType == kDocMime) return tr("Google Docs");
    if (f.mimeType == kSheetMime) return tr("Google Sheets");
    if (f.mimeType == kSlidesMime) return tr("Google Slides");
    if (f.isGoogleApp()) return tr("Google file");
    const QString suffix = QFileInfo(f.name).suffix();
    return suffix.isEmpty() ? tr("File") : suffix.toUpper();
}

QVariantMap DriveBrowser::rowFor(const DriveFile &f, bool enabled) const
{
    QString icon = QStringLiteral("file");
    if (f.isFolder()) icon = QStringLiteral("folder");
    else if (f.mimeType == kDocMime || f.mimeType == kDocxMime) icon = QStringLiteral("file-text");
    else if (f.mimeType == kSheetMime || f.mimeType == kXlsxMime) icon = QStringLiteral("file-spreadsheet");
    else if (f.mimeType == kSlidesMime || f.mimeType == kPptxMime) icon = QStringLiteral("presentation");
    const QDateTime when = QDateTime::fromString(f.modifiedTime, Qt::ISODate);
    const QLocale locale;
    return QVariantMap{
        {QStringLiteral("id"), f.id},
        {QStringLiteral("name"), f.name},
        {QStringLiteral("isFolder"), f.isFolder()},
        {QStringLiteral("iconName"), icon},
        {QStringLiteral("kind"), kindText(f)},
        {QStringLiteral("modified"), when.isValid() ? locale.toString(when.toLocalTime().date(), QLocale::ShortFormat) : QString()},
        {QStringLiteral("size"), f.size >= 0 && !f.isFolder() ? locale.formattedDataSize(f.size) : QString()},
        {QStringLiteral("enabled"), enabled},
    };
}

void DriveBrowser::rebuildItems()
{
    m_items.clear();
    m_shown.clear();
    const QString filter = m_filters.value(m_filterIndex);
    const bool open = m_mode == QLatin1String("open");
    const bool allFiles = suffixesOf(filter).contains(QStringLiteral("*"));
    for (const DriveFile &f : std::as_const(m_raw)) {
        if (f.isFolder()) {
            m_items.append(rowFor(f, true));
            m_shown.append(f);
            continue;
        }
        if (!matchesFilter(f, filter)) continue;
        // "All files" also lists Forms, Drawings ...: visible, not openable.
        const bool openable = !f.isGoogleApp() || f.isNative();
        m_items.append(rowFor(f, open && openable && !(allFiles && f.isGoogleApp() && !f.isNative())));
        m_shown.append(f);
    }
    emit itemsChanged();
}

// ---- actions -------------------------------------------------------------------

void DriveBrowser::activate(int row)
{
    if (row < 0 || row >= m_shown.size() || m_transferring) return;
    const DriveFile f = m_shown.at(row);
    if (f.isFolder()) {
        enterFolder(f.id, f.name);
        return;
    }
    if (m_mode == QLatin1String("open") && m_items.at(row).toMap().value(QStringLiteral("enabled")).toBool()) startOpen(f);
}

void DriveBrowser::confirmSave(const QString &name)
{
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty() || trimmed.contains(QLatin1Char('/')) || !canSaveHere()) {
        setNotice(QStringLiteral("error"), canSaveHere() ? tr("Type a file name without “/”.")
                                                        : tr("Open a folder in My Drive to save into."));
        return;
    }
    const QString parent = m_crumbs.isEmpty() ? QStringLiteral("root") : m_crumbs.last().id;
    emit saveChosen(accountId(), parent, trimmed);
}

void DriveBrowser::runNoticeAction()
{
    if (m_noticeAction == QLatin1String("retry")) {
        refresh();
        return;
    }
    DriveHub *h = hub();
    DriveSession *session = h != nullptr ? h->session(accountId()) : nullptr;
    if (session == nullptr) return;
    if (m_noticeAction == QLatin1String("cancelSignIn")) {
        session->cancelAuthorize();
        return;
    }
    if (m_noticeAction != QLatin1String("signIn")) return;
    setNotice(QStringLiteral("signIn"), tr("Finish signing in in your browser…"), QStringLiteral("cancelSignIn"), tr("Cancel"));
    m_noticeAction = QStringLiteral("cancelSignIn");
    session->authorize([this](const DriveSession::Outcome &outcome) {
        if (outcome.ready()) {
            refresh();
            return;
        }
        DriveStatus status;
        status.message = outcome.message;
        status.kind = outcome.state == DriveSession::State::ConsentRequired ? DriveStatus::Kind::ConsentRequired
            : outcome.state == DriveSession::State::Offline               ? DriveStatus::Kind::Offline
            : outcome.state == DriveSession::State::NoClient              ? DriveStatus::Kind::NoClient
                                                                          : DriveStatus::Kind::SignInRequired;
        noticeFromStatus(status);
    });
}

void DriveBrowser::cancelTransfer()
{
    if (m_transferJob) m_transferJob->cancel();
}

void DriveBrowser::startOpen(const DriveFile &f)
{
    DriveHub *h = hub();
    DriveClient *client = h != nullptr ? h->client(accountId()) : nullptr;
    if (client == nullptr) return;
    if (f.size > DriveClient::kMaxTransfer) {
        setNotice(QStringLiteral("error"), tr("“%1” is larger than the 1 GiB this app opens from Drive.").arg(f.name));
        return;
    }
    const QString exportMime = f.isNative() ? exportMimeFor(f.mimeType) : QString();
    const QString localName = DriveCache::safeName(f.name, suffixForMime(exportMime));
    QString error;
    const QString path = h->cache().entryPath(accountId(), f.id, localName, &error);
    if (path.isEmpty()) {
        setNotice(QStringLiteral("error"), error);
        return;
    }
    // A copy a window holds open, or one whose last save never reached Drive,
    // is the user's work: open it as it is instead of replacing it.
    const std::optional<DriveBinding> known = QFile::exists(path) ? h->cache().bindingFor(path) : std::nullopt;
    if (QFile::exists(path) && ((m_inUse && m_inUse(path)) || (known && known->pendingUpload))) {
        emit statusMessage(known && known->pendingUpload
                               ? tr("Opened your saved copy of “%1”: its last save has not reached Google Drive yet.").arg(f.name)
                               : tr("“%1” is already open.").arg(f.name));
        emit fileReady(path);
        return;
    }
    clearNotice();
    setTransfer(true, tr("Downloading “%1”…").arg(f.name), -1);
    const int generation = m_generation;
    const QString account = accountId();
    const auto done = [this, generation, f, path, account, h](const DriveStatus &status) {
        if (generation != m_generation && status.kind == DriveStatus::Kind::Cancelled) return;
        setTransfer(false);
        if (!status.ok()) {
            noticeFromStatus(status);
            return;
        }
        DriveBinding b;
        b.accountId = account;
        b.fileId = f.id;
        b.name = f.name;
        b.mimeType = f.mimeType;
        b.googleType = f.isNative() ? f.mimeType : QString();
        b.version = f.version;
        b.headRevisionId = f.headRevisionId;
        b.modifiedTime = f.modifiedTime;
        b.parentId = f.parentId;
        b.path = path;
        QString writeError;
        if (!h->cache().writeBinding(b, &writeError)) {
            setNotice(QStringLiteral("error"), writeError);
            return;
        }
        emit fileReady(path);
    };
    m_transferJob = exportMime.isEmpty() ? client->download(f.id, path, done)
                                         : client->exportFile(f.id, exportMime, path, done);
    connect(m_transferJob, &DriveJob::progress, this, [this, f](qint64 got, qint64 total) {
        const qint64 whole = total > 0 ? total : f.size;
        setTransfer(true, whole > 0 ? tr("Downloading “%1”: %2 of %3").arg(f.name, QLocale().formattedDataSize(got), QLocale().formattedDataSize(whole))
                                    : tr("Downloading “%1”: %2").arg(f.name, QLocale().formattedDataSize(got)),
                    whole > 0 ? double(got) / double(whole) : -1);
    });
}

} // namespace QindaOffice::Quick
