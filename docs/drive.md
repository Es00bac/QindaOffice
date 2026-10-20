<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
# Google Drive in every Office app (D-114)

File ▸ **Open from Google Drive…** and **Save to Google Drive…** are in the
File menu and File ribbon tab of every document app (QindaWrite, QindaCalc,
QindaShow, QindaNote, QindaPlan, QindaDiagram, QindaBase, QindaBooks). A Drive
file is opened into an ordinary local file in a cache, edited as any
document, and saved back to Drive when you press Save. QindaMail has no
document, so it shows the two commands disabled.

Code: `libs/office_cloud` (accounts, OAuth session, REST client, cache),
`libs/office_quick/src/drive_browser.*` (the dialog's model),
`drive_sync.*` (the upload), `document_host_drive.cpp` (the save flow),
`libs/office_quick/qml/DriveDialog.qml`.

## Accounts and consent

- **Accounts.** A Google account appears in the dialog when QindaMail has it
  with *Google Drive* turned on (`MailAccount::google.drive`, which needs
  Google sign-in; an app-password Gmail account has none). `DriveAccounts`
  reads `$XDG_CONFIG_HOME/qindaoffice/mail/accounts.json` **read-only**: it
  never writes the file and never moves a damaged one aside the way
  `AccountStore` does, because that file is QindaMail's. It is re-read every
  time the dialog opens.
- **Scope.** The OAuth resource `drive` = `https://www.googleapis.com/auth/drive`
  (full Drive: a native app has no Google Picker, and `drive.file` would show
  only files this app created). It joins the account's one Google consent
  (mail, calendar, contacts, tasks, drive).
- **Tokens.** `DriveSession` configures an `OAuth2Session` from the account
  and asks for the `drive` token before each request. The refresh token is
  the one QindaMail stored in the keyring (service `qindaoffice-mail`, key
  `<accountId>/oauth-refresh-google`); any Office process of the same user
  reads it. Access tokens stay in C++ (`DriveSession::accessToken`) and go
  only into an `Authorization` header; nothing logs one, and no status or
  QML property carries one.
- **States the dialog explains.** `ready`; `signInRequired` (no saved
  sign-in: the dialog offers *Sign in to Google*, which runs the browser flow
  and stores the refresh token like QindaMail); `consentRequired` (Drive's
  box was unticked on Google's page: *Sign in again*, the refresh token is
  kept); `offline` (retry); `noClient` (no Google OAuth client configured,
  see [mail.md](mail.md#oauth-client-ids)). With no account at all the dialog
  says "Add your Google account in QindaMail with Google Drive turned on."
- A consent gap is reported for **any** scope the account's `drive` resource
  lists that the token lacks (that includes Gmail and Calendar, because the
  one consent covers them): the message names what is missing.

## Opening

1. The dialog lists *My Drive*, *Shared with me*, *Recent*, *Starred*, a
   search (name or full text) and a breadcrumb. Folders come first; files are
   filtered by the application's own open filters, plus the Google Docs /
   Sheets / Slides the app can import (an app that opens `.docx` shows Google
   Docs; `.xlsx` Sheets; `.pptx` Slides). *All files* shows everything, with
   what the app cannot open greyed. Pages are 100 files; *Load more* fetches
   the next, and a filtered view fetches further pages by itself until about
   twenty rows show.
2. Choosing a file downloads it (`alt=media`, streamed into a `.part` file,
   renamed on success, at most 1 GiB) or exports it (`files.export` to
   OOXML). Progress and Cancel are in the dialog. Google refuses to export
   files over about 10 MB; that is reported as such ("Download it from Drive
   in a browser instead") and nothing is left behind.
3. The cached file and its binding are written, and the path goes through the
   application's normal open flow (`openPathsRequested`): one document, one
   window, the same load code as a local file.
4. **Never replaced under you.** If the cached copy is open in a window, or
   its last save never reached Drive (`pendingUpload`), Open uses the copy as
   it is and says so instead of downloading over it.

## Saving

Save on a bound document is the normal local save, then:

1. `files.get` and compare `version` (and `headRevisionId`) with the binding.
   Different: **conflict** — the window asks *Overwrite* / *Save a copy in
   Drive* / *Cancel*. A copy is a new file named `<name> (copy).<ext>` in the
   same folder, and the document is rebound to it. Cancel leaves the local
   save and the document marked unsaved.
2. Upload: multipart up to 5 MiB, the resumable protocol above (8 MiB chunks,
   `308` until `200`). On success the binding's version moves.
3. The upload is asynchronous; the status bar says so. **On failure the local
   copy stays**, the window says plainly it is saved on this computer but not
   in Drive, and offers *Retry* (or *Sign in and retry*; no retry button when
   retrying cannot help: file gone, forbidden, too large). Until Drive has the
   bytes the document is **unsynced**: dirty mark in the title, close consent,
   and the cache copy is protected from re-download and pruning.
4. Auto-save never uploads (it would clear the dirty mark while Drive still
   has the old version); Save does.
5. Closing while an upload is in flight is refused with a status message.

**Save to Google Drive…** (any document, also a bound one) picks account and
folder and a name, saves to a fresh staging path in the cache
(`<account>/_new-<uuid>/`), uploads as a new file, moves the file into
`<account>/<fileId>/` and binds the document. The name gets the app's save
suffix when it has none. A failed first upload keeps the staging binding
(`fileId` empty), so Retry creates the file rather than updating a missing
one. **Save As** to a local path detaches the binding: an ordinary local file
from then on, Drive untouched.

### Google Docs / Sheets / Slides

A native Google file is opened as its OOXML export (`Plan` → `Plan.docx`) and
the binding keeps `googleType`. Save first tries `files.update` of the OOXML
bytes on the **native file** with the native `mimeType` in the metadata, which
asks Drive to convert them back (the same convention uploads use). If Drive
refuses (4xx), the window offers *Save new file*: a new Word / Excel /
PowerPoint file in the same folder, and the document is rebound to it (a
plain Drive file from then on). The Google file is never touched in that case.
Whether Drive converts on update is checked against the real service in the
manual checklist below; the headless tests exercise both answers through the
fake server (`NativeUpdate::Convert` / `Refuse`).

## The cache

`$XDG_CACHE_HOME/qindaoffice/drive/<accountId>/<fileId>/<name>` plus
`binding.json` in the same directory (schema `qindaoffice.drive.binding/1`:
`accountId`, `fileId`, `name`, `mimeType`, `googleType`, `version`,
`headRevisionId`, `modifiedTime`, `parentId`, `localName`, `pendingUpload`;
ids and names only, never a token). The sidecar is the binding: Open Recent
and crash-recovery restores of a cache path find it again.

Bounded: entries unused for 30 days, then least recently used entries beyond
2 GiB, are removed — **never** a path open in any window, a path with a
crash-recovery journal entry (`AppServices::protectedPaths`), or an entry
touched in the last 24 hours (another Office process may hold it; a bound
window touches its entry every 10 minutes). Pruning runs when the dialog
opens. File names are made safe (`/`, control characters, leading dots,
over-long names) and keep their suffix.

## Limits

| Limit | Value |
| --- | --- |
| Download / upload size | 1 GiB |
| Multipart upload | up to 5 MiB; resumable above, 8 MiB chunks |
| Google export | about 10 MB (Google's limit) |
| Idle timeout | 30 s without a byte moving in either direction |
| List page | 100 files |
| Transport | https only; http only to loopback (tests); redirects re-checked, the credential dropped when the host changes |
| Cache | 2 GiB, 30 days, 24 h grace |

Not done: shared-drive-specific browsing (shared-drive files are reachable
through *Shared with me* and search, requests carry `supportsAllDrives`),
creating folders, renaming, resuming an interrupted resumable upload (it
fails and Retry starts again), per-user sign-in other than the account's own,
trash.

## Degradation (AGENTS.md rule 9)

Outside a QindaQt session, with no accounts file, with no keyring, with Drive
off or offline, nothing blocks and nothing is read until the first Drive
command: the hub, sessions and network manager are built lazily. Each case
is a notice with the button that fixes it.

## Gates

Headless (offscreen, software Quick, fake Drive server on 127.0.0.1, in-memory
keyring):

- `tst_cloud_client` — listing, paging, query escaping, places and search;
  download streaming and its cap, redirect without the credential; export and
  Google's limit; multipart vs resumable upload; update; native convert and
  refuse; the 401 → refresh → retry once; 403 scope → consent; rate limit,
  429, 5xx, dead server → offline and retryable; 404; cancel; http to a
  non-loopback host refused; no token in any logged line.
- `tst_cloud_session` — which accounts offer Drive, the unreadable accounts
  file left untouched, ready / sign-in (browser flow, refresh token stored in
  the keyring) / consent gap / offline / rejected refresh token.
- `tst_cloud_cache` — safe names, the binding sidecar, staging promotion,
  pruning by age and size without touching protected or recent entries.
- `tst_drive_flow` — through the real `DocumentHost`: open → edit → Save
  uploads; conflict (cancel, copy, overwrite); failed upload keeps the local
  copy and Retry; an unsent save is not replaced by a fresh download; Save to
  Google Drive creates and binds, a failed first upload retries as a create;
  native Google Doc export and convert-back, and the refused-update fallback;
  Save As detaches; a cached path finds its binding; every notice; paging,
  filters, search, places.
- The structural fixtures and the ribbon / menu-export gates cover the two
  new commands in every app; `tst_dialog_reopen_lint` covers `DriveDialog.qml`.

Manual, on the desktop (never against a real account from CI):

1. QindaMail: edit the Google account, tick Google Drive, sign in again, leave
   Drive ticked on Google's page.
2. QindaWrite: File ▸ Open from Google Drive…, open a `.docx`, edit, Save;
   check the file in Drive; edit it in the browser, then Save in the app and
   confirm the conflict question and each answer.
3. Open a Google Doc: check the `.docx` export, edit, Save, and note whether
   Drive converted the update in place or the app offered a new Word file.
4. QindaCalc and QindaShow: the same with a Sheet and a Slides file.
5. Save to Google Drive… from an untitled document into a subfolder.
6. Unplug the network, Save, check the unsaved mark and the message, plug it
   in, Retry.
7. Untick Drive on Google's page and check *Sign in again*; remove the
   keyring entry and check *Sign in to Google*.
8. A file over 10 MB as a Google Doc: the export message.
9. Dark and light themes, comfortable density, the dialog at a narrow width.
