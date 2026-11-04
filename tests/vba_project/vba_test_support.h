// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Shared by tst_cfb and tst_vba_project (M114, D-131): python's olefile as
// an independent reader of the compound files the tests write.

#include <QCryptographicHash>
#include <QFile>
#include <QProcess>
#include <QStringList>
#include <QTemporaryDir>
#include <QtTest>

namespace VbaTest {

// "path<TAB>size<TAB>sha1" per stream, sorted — olefile's view of `bytes`;
// empty with `*why` set when python3 or olefile is not available.
inline QStringList olefileListing(const QByteArray &bytes, QString *why)
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("file.bin"));
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size()) {
        *why = QStringLiteral("cannot write the temporary file");
        return {};
    }
    file.close();
    QProcess python;
    python.start(QStringLiteral(QQO_PYTHON), {QStringLiteral("-I"), QStringLiteral(QQO_OLEFILE_CHECK), path});
    if (!python.waitForFinished(30000) || python.exitStatus() != QProcess::NormalExit) {
        *why = QStringLiteral("python3 did not run");
        return {};
    }
    if (python.exitCode() != 0) {
        *why = QString::fromUtf8(python.readAllStandardError() + python.readAllStandardOutput());
        return {};
    }
    return QString::fromUtf8(python.readAllStandardOutput()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
}

inline QString listingRow(const QString &path, const QByteArray &data)
{
    return QStringLiteral("%1\t%2\t%3")
        .arg(path)
        .arg(data.size())
        .arg(QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha1).toHex()));
}

inline bool olefileMissing(const QString &why)
{
    return why.contains(QLatin1String("No module named")) || why.contains(QLatin1String("did not run"));
}

} // namespace VbaTest
