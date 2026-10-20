// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// tst_drive_flow's fixtures: a text Document engine, a DocumentHost over it
// and the helpers that drive the Drive dialog model the way DriveDialog.qml
// and OfficeApplication do.

#include "document_host.h"

#include "document.h"
#include "drive_harness.h"

#include <QElapsedTimer>
#include <QFile>
#include <QSignalSpy>
#include <QtTest>

#include <functional>

namespace QindaOffice::Quick::Test {

class StubDocument final : public QindaOffice::Core::Document {
public:
    QString text;
    bool load(const QString &path, QString *error = nullptr) override
    {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) {
            if (error) *error = file.errorString();
            return false;
        }
        text = QString::fromUtf8(file.readAll());
        setCanonicalPath(path);
        refreshByteRevision();
        setDirty(false);
        return true;
    }
    bool save(const QString &path, QString *error = nullptr) override
    {
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly)) {
            if (error) *error = file.errorString();
            return false;
        }
        file.write(text.toUtf8());
        file.close();
        setCanonicalPath(path);
        refreshByteRevision();
        setDirty(false);
        return true;
    }
    [[nodiscard]] QStringList mimeTypes() const override { return {QStringLiteral("text/plain")}; }
    [[nodiscard]] QByteArray recoverySnapshot() const override { return text.toUtf8(); }
    bool loadRecovery(const QByteArray &snapshot, QString * = nullptr) override
    {
        text = QString::fromUtf8(snapshot);
        setDirty(true);
        notifyContentChanged();
        return true;
    }
    void edit(const QString &value)
    {
        text = value;
        setDirty(true);
        notifyContentChanged();
    }
};

class TextHost final : public DocumentHost {
public:
    TextHost()
    {
        setDocument(new StubDocument);
        finalizeHost();
    }
    [[nodiscard]] StubDocument *stub() const { return static_cast<StubDocument *>(document()); }

    QString openFilter = QStringLiteral("Documents (*.txt *.docx);;All files (*)");

protected:
    [[nodiscard]] QString filterString() const override { return openFilter; }
    [[nodiscard]] QString saveFilterString() const override { return QStringLiteral("Text (*.txt);;All files (*)"); }
};

inline int rowNamed(DriveBrowser *browser, const QString &name)
{
    const QVariantList items = browser->items();
    for (int i = 0; i < items.size(); ++i) {
        if (items.at(i).toMap().value(QStringLiteral("name")).toString() == name) return i;
    }
    return -1;
}

inline QByteArray bytesOf(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

inline bool waitUntil(const std::function<bool()> &condition, int timeoutMs = 10000)
{
    QElapsedTimer timer;
    timer.start();
    while (!condition() && timer.elapsed() < timeoutMs) QTest::qWait(10);
    return condition();
}

// Opens `name` through the dialog model and the host's normal load, as the
// window and OfficeApplication do. Returns the cache path.
inline QString openFromDrive(TextHost &host, const QString &name)
{
    host.driveBrowser()->begin(QStringLiteral("open"), host.openNameFilters());
    if (!waitUntil([&] { return !host.driveBrowser()->busy() && host.driveBrowser()->accounts().size() == 1 && rowNamed(host.driveBrowser(), name) >= 0; }))
        return {};
    const int row = rowNamed(host.driveBrowser(), name);
    if (row < 0) return {};
    QSignalSpy ready(host.driveBrowser(), &DriveBrowser::fileReady);
    host.driveBrowser()->activate(row);
    if (!ready.wait(10000)) return {};
    const QString path = ready.at(0).at(0).toString();
    return host.loadPath(path) ? path : QString();
}

} // namespace QindaOffice::Quick::Test
