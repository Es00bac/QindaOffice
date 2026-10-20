// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Sends a document's saved bytes to the Google Drive file it is bound to
// (or creates one), after checking that nobody changed that file since it
// was downloaded. One per DocumentHost; the host decides what a result means
// for the document (docs/drive.md, "Saving").
//
//   upload(binding, check)   update the bound file; with `check`, first read
//                            the file's version and report Conflict when it
//                            moved. A binding without a fileId is created.
//   createCopy(binding, name)  a NEW file named `name` in the binding's folder
//                            (the conflict answer "Save a copy in Drive").
//   createAsOoxml(binding)   the fallback when Drive will not take OOXML bytes
//                            as an update of a Google Doc/Sheet/Slides file: a
//                            new Word/Excel/PowerPoint file in the same folder.
//
// AGENT-CONTRACT: every call ends in exactly one finished(Result). A new
// file's cache copy moves into its <fileId>/ directory (DriveCache::
// promoteStaging) before finished(), and Result::binding.path says where the
// document now lives, so the host can adopt the path.

#include "drive_hub.h"

#include <QObject>
#include <QPointer>

#include <functional>

namespace QindaOffice::Quick {

class DriveSync : public QObject {
    Q_OBJECT
public:
    enum class Outcome {
        Uploaded,
        Conflict,        // the Drive file changed since `binding.version`
        NativeRefused,   // Drive refused OOXML bytes for a Google-native file
        Failed,          // see status; status.kind says whether to sign in / retry
    };
    struct Result {
        Outcome outcome = Outcome::Failed;
        Cloud::DriveStatus status;
        Cloud::DriveBinding binding;   // updated after Uploaded; the request's otherwise
        Cloud::DriveFile remote;       // Conflict: the file as Drive has it now
    };
    using HubProvider = std::function<Cloud::DriveHub *()>;

    explicit DriveSync(HubProvider hub, QObject *parent = nullptr);

    [[nodiscard]] bool busy() const { return m_busy; }
    void upload(const Cloud::DriveBinding &binding, bool checkConflict);
    void createCopy(const Cloud::DriveBinding &binding, const QString &name);
    void createAsOoxml(const Cloud::DriveBinding &binding);
    // Signs the binding's account in again (browser), then repeats the last
    // request. For SignInRequired / ConsentRequired failures.
    void signInAndRetry();
    // Repeats the last request as it was.
    void retry();
    void cancel();

    [[nodiscard]] static QString copyName(const QString &driveName);

signals:
    void finished(const QindaOffice::Quick::DriveSync::Result &result);

private:
    enum class Kind { Update, Create, Copy, Ooxml };
    struct Request {
        Kind kind = Kind::Update;
        Cloud::DriveBinding binding;
        bool check = false;
        QString name;   // Copy
    };
    void start(const Request &request);
    void doUpdate(const Request &request, Cloud::DriveClient *client);
    void doCreate(const Request &request, Cloud::DriveClient *client);
    void succeeded(const Request &request, const Cloud::DriveFile &file);
    void fail(const Request &request, const Cloud::DriveStatus &status);
    void conclude(const Result &result);

    HubProvider m_hub;
    Request m_last;
    QPointer<Cloud::DriveJob> m_job;
    bool m_busy = false;
};

} // namespace QindaOffice::Quick

Q_DECLARE_METATYPE(QindaOffice::Quick::DriveSync::Result)
