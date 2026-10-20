// SPDX-License-Identifier: GPL-3.0-or-later
// OAuthClientRegistry::importGoogleClientFile (D-114): Google's downloaded
// client file becomes the user file's "google" entry.
#include "oauth_client_registry.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

namespace QindaOffice::Mail {
namespace {

constexpr qint64 kMaxFile = 64 * 1024;

bool readObject(const QString &path, QJsonObject *out, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        *error = QStringLiteral("Cannot read %1: %2").arg(QFileInfo(path).fileName(), file.errorString());
        return false;
    }
    if (file.size() > kMaxFile) {
        *error = QStringLiteral("%1 is larger than 64 KiB.").arg(QFileInfo(path).fileName());
        return false;
    }
    QJsonParseError parse;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parse);
    if (parse.error != QJsonParseError::NoError || !doc.isObject()) {
        *error = QStringLiteral("%1 is not a JSON client file.").arg(QFileInfo(path).fileName());
        return false;
    }
    *out = doc.object();
    return true;
}

} // namespace

OAuthClientRegistry::Resolution OAuthClientRegistry::importGoogleClientFile(const QString &path) const
{
    Resolution r;
    QJsonObject source;
    if (!readObject(path, &source, &r.error)) return r;
    if (source.contains(QLatin1String("web")) && !source.contains(QLatin1String("installed"))) {
        r.error = QStringLiteral("This is a “Web application” client. Create a “Desktop app” client in Google "
                                 "Cloud Console and download that one.");
        return r;
    }
    const QJsonObject installed = source.value(QLatin1String("installed")).toObject();
    const QString clientId = installed.value(QLatin1String("client_id")).toString().trimmed();
    const QString secret = installed.value(QLatin1String("client_secret")).toString().trimmed();
    if (installed.isEmpty() || clientId.isEmpty() || secret.isEmpty()) {
        r.error = QStringLiteral("This is not a Google client file (no “installed” client ID and secret).");
        return r;
    }
    if (!clientId.endsWith(QLatin1String(".apps.googleusercontent.com"))) {
        r.error = QStringLiteral("The client ID is not a Google one (…apps.googleusercontent.com).");
        return r;
    }

    // AGENT-GUARD: keep the Microsoft entry and unknown keys; an unreadable
    // user file is an error, never silently replaced.
    QJsonObject target;
    if (QFile::exists(m_userPath) && !readObject(m_userPath, &target, &r.error)) return r;
    target.insert(QStringLiteral("schema"), QStringLiteral("qindaoffice.mail.oauth-clients/1"));
    QJsonObject google = target.value(QLatin1String("google")).toObject();
    google.insert(QStringLiteral("clientId"), clientId);
    google.insert(QStringLiteral("clientSecret"), secret);
    target.insert(QStringLiteral("google"), google);

    if (!QDir().mkpath(QFileInfo(m_userPath).absolutePath())) {
        r.error = QStringLiteral("Cannot create %1.").arg(QFileInfo(m_userPath).absolutePath());
        return r;
    }
    QSaveFile out(m_userPath);
    if (!out.open(QIODevice::WriteOnly)) {
        r.error = QStringLiteral("Cannot write %1: %2").arg(m_userPath, out.errorString());
        return r;
    }
    out.write(QJsonDocument(target).toJson(QJsonDocument::Indented));
    if (!out.commit()) {
        r.error = QStringLiteral("Cannot write %1: %2").arg(m_userPath, out.errorString());
        return r;
    }
    // The secret is not confidential for a desktop client (Google says so),
    // but the file is still the user's alone.
    QFile::setPermissions(m_userPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    r.ok = true;
    r.client = {QStringLiteral("google"), clientId, secret, {}, QStringLiteral("user")};
    return r;
}

} // namespace QindaOffice::Mail
