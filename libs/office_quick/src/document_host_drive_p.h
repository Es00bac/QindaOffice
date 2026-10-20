// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// DocumentHost's Google Drive state (D-114), kept out of document_host.h.
// Private to document_host*.cpp.

#include "drive_browser.h"
#include "drive_sync.h"

#include <QTimer>

#include <optional>

namespace QindaOffice::Quick {

struct DriveHostState {
    Cloud::DriveHub *injectedHub = nullptr;   // tests; not owned
    Cloud::DriveHub *ownHub = nullptr;        // built on first use; child of the host
    DriveBrowser *browser = nullptr;
    DriveSync *sync = nullptr;
    QTimer *keepAlive = nullptr;              // touches the cache entry while a window holds it
    // The Drive file the document is bound to. For a file saved "to Google
    // Drive…" whose upload has not finished, `isNew()` is true and `path` is
    // the staging path.
    std::optional<Cloud::DriveBinding> binding;
    std::optional<Cloud::DriveBinding> previous;   // the binding before a Save-to-Drive in flight
    DriveSync::Result waiting;                     // a Conflict / NativeRefused awaiting the user
    Cloud::DriveStatus lastFailure;
    bool creating = false;     // a Save-to-Drive whose local save or upload is in flight
    bool unsynced = false;     // the last local save has not reached Drive
    bool uploading = false;
};

} // namespace QindaOffice::Quick
