// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_windows_identity.h"
#include <QCoreApplication>
#include <QEventLoop>
#include <QFutureWatcher>
#include <QProcess>
#include <QProcessEnvironment>
#include <QStandardPaths>
#include <QtConcurrent/QtConcurrent>
#ifdef Q_OS_UNIX
#include <unistd.h>
#endif
namespace QindaOffice::Apps::QindaCalc {
using namespace QindaOffice::Calc;
namespace {
QString unavailable() { return QCoreApplication::translate("CalcWindowsIdentity", "Windows identity is unavailable. A configured system Winbind service is needed for account permissions; the range password can still be used."); }
bool accountSid(const QString &sid)
{
    // UID mappings to local Unix S-1-22 identities are not proof of a Windows
    // domain account. Accept the account SID form, not a well-known group.
    return sid.startsWith(QLatin1String("S-1-5-21-")) && sid.split(QLatin1Char('-')).size() == 8;
}
}
WindowsIdentityReply runWindowsIdentityQuery(const QStringList &arguments)
{
    const auto program = QStandardPaths::findExecutable(QStringLiteral("wbinfo"), {QStringLiteral("/usr/bin"), QStringLiteral("/bin")});
    if (program.isEmpty()) return {};
    QProcess process;
    auto environment = QProcessEnvironment::systemEnvironment(); environment.insert(QStringLiteral("LC_ALL"), QStringLiteral("C"));
    process.setProcessEnvironment(environment);
    process.start(program, arguments, QIODevice::ReadOnly);
    QElapsedTimer time; time.start();
    if (!process.waitForStarted(1000)) return {};
    QByteArray output, errors;
    while (process.state() != QProcess::NotRunning && time.elapsed() < 4000) {
        process.waitForFinished(50);
        output += process.readAllStandardOutput(); errors += process.readAllStandardError();
        if (output.size() > 1024 * 1024 || errors.size() > 16384) break;
    }
    if (process.state() != QProcess::NotRunning) { process.kill(); process.waitForFinished(1000); return {}; }
    output += process.readAllStandardOutput(); errors += process.readAllStandardError();
    return {process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0 && output.size() <= 1024 * 1024 && errors.size() <= 16384, output};
}
WindowsIdentityResult queryWindowsIdentity(quint64 uid, const WindowsIdentityQuery &query)
{
    const auto fail = [] { return WindowsIdentityResult{{}, {}, unavailable()}; };
    if (!query) return fail();
    const auto reply = query({QStringLiteral("--uid-to-sid=%1").arg(uid)});
    if (!reply.success || reply.output.size() > 256) return fail();
    const auto user = rangePermissionSid(QString::fromLatin1(reply.output.trimmed()));
    if (!accountSid(user)) return fail();
    const auto reverse = query({QStringLiteral("--sid-to-uid=") + user});
    if (!reverse.success || reverse.output.trimmed() != QByteArray::number(uid)) return fail();
    const auto groups = query({QStringLiteral("--user-sids=") + user});
    if (!groups.success || groups.output.isEmpty() || groups.output.size() > 1024 * 1024) return fail();
    RangeIdentity token;
    for (const auto &line : groups.output.trimmed().split('\n')) {
        const auto sid = rangePermissionSid(QString::fromLatin1(line.trimmed()));
        if (sid.isEmpty()) return fail(); // a partial/unrecognised token cannot safely check deny ACEs
        token.enabled.insert(sid);
    }
    // Samba's GETUSERSIDS obtains wb_gettoken(..., expand_local_aliases=true).
    // Require the user SID to reject truncated or unrelated successful output.
    if (!token.enabled.contains(user)) return fail();
    token.enabled.insert(QStringLiteral("S-1-1-0"));
    token.enabled.insert(QStringLiteral("S-1-5-11"));
    return {token, user, {}};
}
QString resolveWindowsPrincipal(const QString &name, const WindowsIdentityQuery &query)
{
    if (const auto sid = rangePermissionSid(name.trimmed()); !sid.isEmpty()) return sid;
    if (name.isEmpty() || name.size() > 1024 || name.contains(QChar::Null) || name.contains(QLatin1Char('\n')) || name.contains(QLatin1Char('\r'))) return {};
    if (!query) return {};
    const auto reply = query({QStringLiteral("--name-to-sid=") + name});
    if (!reply.success || reply.output.size() > 4096) return {};
    const auto fields = QString::fromLatin1(reply.output.trimmed()).split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (fields.size() < 3) return {};
    // wbinfo prints SID, English type, (type number). Only users and groups,
    // not deleted/invalid/unknown accounts, can be authored through Check Name.
    const auto type = fields.last();
    if (type != QLatin1String("(1)") && type != QLatin1String("(2)") && type != QLatin1String("(4)") && type != QLatin1String("(5)")) return {};
    return rangePermissionSid(fields.first());
}
QString windowsPrincipalName(const QString &input, const WindowsIdentityQuery &query)
{
    const auto sid = rangePermissionSid(input);
    if (sid.isEmpty() || !query) return {};
    const auto reply = query({QStringLiteral("--sid-to-name=") + sid});
    if (!reply.success || reply.output.size() > 4096) return {};
    const auto text = QString::fromUtf8(reply.output.trimmed()); const auto split = text.lastIndexOf(QLatin1Char(' '));
    if (split <= 0 || text.contains(QLatin1Char('\n')) || text.contains(QLatin1Char('\r'))) return {};
    const auto type = text.mid(split + 1);
    if (type != QLatin1String("1") && type != QLatin1String("2") && type != QLatin1String("4") && type != QLatin1String("5")) return {};
    return text.left(split);
}
QString awaitWindowsPrincipal(const QString &nameOrSid, bool toSid)
{
    QFutureWatcher<QString> watcher; QEventLoop loop;
    QObject::connect(&watcher, &QFutureWatcher<QString>::finished, &loop, &QEventLoop::quit);
    watcher.setFuture(QtConcurrent::run([nameOrSid, toSid] {
        return toSid ? resolveWindowsPrincipal(nameOrSid, runWindowsIdentityQuery) : windowsPrincipalName(nameOrSid, runWindowsIdentityQuery);
    }));
    if (!watcher.isFinished()) loop.exec();
    return watcher.result();
}
CalcWindowsIdentity::CalcWindowsIdentity(QObject *parent) : QObject(parent)
{
    m_expiry.setSingleShot(true); m_expiry.setTimerType(Qt::PreciseTimer); m_expiry.setInterval(30000);
    connect(&m_expiry, &QTimer::timeout, this, [this] { m_age.invalidate(); emit changed(); });
    m_lookup = [] {
#ifdef Q_OS_UNIX
        return queryWindowsIdentity(quint64(getuid()), runWindowsIdentityQuery);
#else
        return WindowsIdentityResult{{}, {}, unavailable()};
#endif
    };
}
bool CalcWindowsIdentity::fresh() const { return m_age.isValid() && m_age.elapsed() < 30000 && !m_busy; }
bool CalcWindowsIdentity::valid() const { return fresh() && m_result.error.isEmpty() && !m_result.userSid.isEmpty(); }
RangeIdentity CalcWindowsIdentity::identity() const { return valid() ? m_result.identity : RangeIdentity{}; }
QString CalcWindowsIdentity::status() const
{
    if (m_busy) return tr("Checking the signed-in Windows account…");
    if (valid()) return tr("Signed-in account: %1").arg(m_result.userSid);
    return m_result.error.isEmpty() ? tr("Windows account permissions are checked against your system login when you edit a protected range.") : m_result.error;
}
void CalcWindowsIdentity::refresh(bool wait)
{
    QEventLoop loop;
    if (wait) connect(this, &CalcWindowsIdentity::finished, &loop, &QEventLoop::quit);
    if (!m_busy) {
        const auto generation = ++m_generation;
        m_busy = true; m_age.invalidate(); m_expiry.stop(); emit changed();
        auto *watcher = new QFutureWatcher<WindowsIdentityResult>(this);
        connect(watcher, &QFutureWatcher<WindowsIdentityResult>::finished, this, [this, watcher, generation] {
            const auto result = watcher->result(); watcher->deleteLater();
            if (generation != m_generation) return;
            if (m_result.identity != result.identity || m_result.userSid != result.userSid) ++m_identityRevision;
            m_result = result; m_age.start(); m_expiry.start(); m_busy = false; emit changed(); emit finished();
        });
        watcher->setFuture(QtConcurrent::run(m_lookup));
    }
    if (wait && m_busy) loop.exec();
}
void CalcWindowsIdentity::reset()
{
    ++m_generation;
    if (!m_result.identity.enabled.isEmpty() || !m_result.userSid.isEmpty()) ++m_identityRevision;
    m_busy = false; m_expiry.stop(); m_age.invalidate(); m_result = {}; emit changed(); emit finished();
}
void CalcWindowsIdentity::setLookup(Lookup lookup) { reset(); m_lookup = std::move(lookup); }
} // namespace QindaOffice::Apps::QindaCalc
