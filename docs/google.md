<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
# Google accounts in QindaOffice

One Google sign-in in QindaMail covers everything the suite does with a
Google account ([D-114](decisions.md#d-114-one-google-sign-in-covers-mail-calendar-contacts-tasks-and-drive)):

| Service | Where it shows | Protocol | Scope |
| --- | --- | --- | --- |
| Gmail | QindaMail | IMAP/SMTP, XOAUTH2 | `https://mail.google.com/` |
| Google Calendar | QindaMail ▸ Calendar | Calendar REST v3 ([mail.md](mail.md#google-calendar)) | `…/auth/calendar` |
| Google Contacts | QindaMail ▸ People | CardDAV, bearer | `…/auth/carddav` |
| Google Tasks | QindaMail ▸ Tasks | Tasks REST v1 ([mail.md](mail.md#google-tasks)) | `…/auth/tasks` |
| Google Drive | every Office app: File ▸ Open from / Save to Google Drive | Drive REST v3 ([drive.md](drive.md)) | `…/auth/drive` |

Calendar, Tasks and Drive are switches in the account's settings (Contacts
follows the account's address-book settings). Each
service you turn on adds its scope to the one consent, so changing a switch
asks you to sign in again. Google's consent page lets you untick any box.
A service whose box was unticked says so and asks for sign-in again,
while everything else keeps working.

An app password still works for Gmail mail alone (D-112). It cannot reach
Calendar, Contacts, Tasks or Drive, because Google accepts only OAuth for
those.

## Your own Google client (one-time, about ten minutes)

Google requires every app that signs in to have a registered *client*.
QindaOffice ships none (D-043), so you register your own once. It belongs
to you, it is free, and nobody else uses it.

1. **Create a project.** Open <https://console.cloud.google.com/projectcreate>,
   name it `QindaOffice`, then choose **Create**.
2. **Turn on the APIs.** In **APIs & Services ▸ Library**, search for each
   of these and choose **Enable**:
   - **Google Calendar API** (Calendar)
   - **CardDAV API** (Contacts)
   - **Google Tasks API**
   - **Google Drive API**

   Gmail over IMAP needs no API switch.
3. **Describe the app.** Open **Google Auth Platform**
   (<https://console.cloud.google.com/auth/overview>) and choose
   **Get started**. Set App name `QindaOffice`, use your Gmail address as
   the support and contact email, set **Audience: External**, then agree and
   choose **Create**.
4. **Publish it.** In **Audience**, choose **Publish app** so the status
   reads **In production**. Left in *Testing*, Google expires every
   sign-in after 7 days. An unpublished personal app is never reviewed:
   Google shows a "Google hasn't verified this app" page (step 7), and the
   app stays limited to 100 users.
5. **Create the client.** In **Clients**, choose **Create client**, set
   **Application type: Desktop app**, enter any name (for example
   `QindaOffice`), choose **Create**, then **Download JSON**. The file is
   named `client_secret_….json`.
6. **Give it to QindaMail.** Open the Gmail account's settings (or add a
   Google account) and turn **off** "Use an app password". Choose
   **Use Google client file…** and pick the downloaded file. It is copied
   to `~/.config/qindaoffice/mail/oauth-clients.json` (owner-only). Leave
   **Sync Google Calendar**, **Sync Google Tasks** and **Open and save
   documents in Google Drive** on if you want them.
7. **Sign in.** Choose **Save and sign in**. Your browser opens Google:
   - pick the account;
   - on "Google hasn't verified this app", choose **Advanced ▸ Go to
     QindaOffice (unsafe)** (it is your own app);
   - leave every box ticked, then choose **Continue**.

   The browser then says you can close the tab.

The sign-in is kept in the desktop keyring. Each computer keeps its own
copy, so on a second computer repeat step 6 with the same file, then step 7.

## Troubleshooting

| You see | Meaning | Fix |
| --- | --- | --- |
| "No OAuth client ID is configured for Google sign-in" | step 6 not done on this computer | Use Google client file… |
| "This is a Web application client" | the wrong client type was downloaded | create a **Desktop app** client (step 5) |
| `access_denied` / "declined" in the browser | consent was cancelled, or the app is in Testing and your account is not a test user | publish the app (step 4) or add yourself under Audience ▸ Test users |
| Signed out again after a week | the app is still in Testing | publish it (step 4), then sign in again |
| "Google sign-in did not allow Google Drive" (or Tasks…) | that box was unticked on Google's page | sign in again and leave it ticked |
| "Google Calendar API is disabled…" or "… API has not been used in project …" | an API from step 2 is off | enable **Google Calendar API** (or the named API) in step 2, wait a minute, sync again |
| Secondary or shared Google calendars missing | calendar list not refreshed since adding them | open Account settings and choose **Refresh Google calendars** |
