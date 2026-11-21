// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Dialogs as Dialogs
import QindaTK as Tk
import QindaOffice.Mail.App

// Add or edit an account (D-042, D-043): pick a kind, give the address
// and a password (or sign in with Google / Microsoft), let autoconfig fill
// the servers (editable under "Server settings"), test, save. Passwords
// go straight to the keyring through the service; nothing here keeps them.
// M76 (D-085): address books — a contacts-only CardDAV account, or CardDAV
// added to a mail or calendar account (AddressBookSection).
Tk.Dialog {
    id: dialog

    property MailService service: null
    property string step: "choose"            // choose | details | testing
    property string kind: ""
    property var account: ({})
    property string editingId: ""
    property string lookupId: ""
    property string testId: ""
    property string signInId: ""
    property var testResult: null
    property string autoNote: ""
    property string accountError: ""
    // D-114: whether this computer has a Google client ({ok, source, error}).
    property var googleClient: ({})
    readonly property bool googleSignIn: kind === "gmail" && !appPassword.checked
    readonly property bool oauthKind: kind === "gmail" || kind === "microsoft365"
    readonly property bool mailKind: kind === "gmail" || kind === "imap" || kind === "pop3" || kind === "microsoft365" || kind === "exchange"
    readonly property bool calendarUrlKind: kind === "caldav" || kind === "ics" || kind === "exchange"
    readonly property bool contactsKind: kind === "carddav" || kind === "gmail" || kind === "imap" || kind === "pop3" || kind === "caldav"
    readonly property var kinds: [
        { id: "gmail", title: qsTr("Google"), text: qsTr("Gmail and Google Calendar"), iconName: "mail" },
        { id: "microsoft365", title: qsTr("Microsoft"), text: qsTr("Outlook.com and Microsoft 365"), iconName: "building" },
        { id: "imap", title: qsTr("Email (IMAP)"), text: qsTr("iCloud, Fastmail, Yahoo, your own server…"), iconName: "at-sign" },
        { id: "pop3", title: qsTr("Email (POP3)"), text: qsTr("Download mail to this computer"), iconName: "inbox" },
        { id: "exchange", title: qsTr("Exchange"), text: qsTr("An Exchange Server calendar (EWS)"), iconName: "building" },
        { id: "caldav", title: qsTr("CalDAV"), text: qsTr("Nextcloud, iCloud, Fastmail calendars"), iconName: "calendar" },
        { id: "ics", title: qsTr("Calendar feed"), text: qsTr("A published .ics / webcal link"), iconName: "calendar-range" },
        { id: "carddav", title: qsTr("Address book"), text: qsTr("CardDAV contacts: iCloud, Fastmail, Nextcloud…"), iconName: "book-user" }]

    objectName: "accountDialog"
    title: editingId.length > 0 ? qsTr("Account settings") : qsTr("Add an account")
    subtitle: step === "choose" ? qsTr("What kind of account?") : String((kinds.find(function(k) { return k.id === dialog.kind }) || {}).title || "")
    dialogWidth: Tk.Theme.size.dialogWidth * 1.4
    primaryText: signInId.length > 0 ? qsTr("Signing in…") : step === "choose" ? "" : step === "testing" ? qsTr("Save") : (oauthKind && !appPassword.checked ? qsTr("Save and sign in") : qsTr("Test and save"))
    primaryEnabled: signInId.length === 0 && (step === "testing" ? (testResult !== null && testResult.state === "accepted") : step === "details" && emailField.text.trim().length > 0)
    secondaryText: qsTr("Cancel")
    tertiaryText: step === "details" && editingId.length === 0 ? qsTr("Back") : editingId.length > 0 ? qsTr("Remove account") : ""
    destructive: false

    function openFor(accountId) {
        editingId = accountId || ""
        testResult = null; autoNote = ""
        lookupId = ""; testId = ""; signInId = ""; accountError = ""
        if (editingId.length > 0) {
            account = service.accountStore.accountById(editingId)
            accountError = String(service.accountById(editingId).lastError || "")
            kind = String(account.kind || "imap")
            loadFields()
            step = "details"
        } else {
            account = ({}); kind = ""; step = "choose"
            nameField.text = ""; emailField.text = ""; passwordField.text = ""; urlField.text = ""
        }
        open()
    }
    // People ▸ Connect Address Book: a contacts-only CardDAV account.
    function openAddressBook() {
        openFor("")
        choose("carddav")
    }
    function choose(k) {
        kind = k
        account = service.accountStore.draftFor(k, "", "")
        accountError = ""
        loadFields()
        step = "details"
        emailField.forceActiveFocus()
    }
    function loadFields() {
        nameField.text = String(account.fullName || "")
        emailField.text = String(account.emailAddress || "")
        const incoming = account.incoming || {}, outgoing = account.outgoing || {}, calendar = account.calendar || {}
        // AGENT-GUARD: saved Gmail app-password accounts reopen with a credential
        // field, and a previous account's switch state must never carry over.
        appPassword.checked = kind === "gmail" && incoming.authMechanism !== "xoauth2"
        inHost.text = String(incoming.host || ""); inPort.text = incoming.port ? String(incoming.port) : ""
        outHost.text = String(outgoing.host || ""); outPort.text = outgoing.port ? String(outgoing.port) : ""
        userField.text = String(incoming.userName || "")
        urlField.text = String(calendar.url || "")
        passwordField.text = ""
        // D-114: a new Google account starts with Calendar, Tasks and Drive on
        // (the switches say what each one asks Google for).
        const google = account.google || {}, fresh = editingId.length === 0
        googleCalendar.checked = fresh ? true : String(calendar.protocol || "none") !== "none"
        googleTasks.checked = google.tasks !== undefined ? Boolean(google.tasks) : fresh
        googleDrive.checked = google.drive !== undefined ? Boolean(google.drive) : fresh
        if (kind === "gmail" && service) googleClient = service.googleClientStatus()
        books.load(account.contacts || {}, String(account.emailAddress || ""))
    }
    function collect() {
        const out = Object.assign({}, account)
        out.kind = kind
        out.fullName = nameField.text.trim()
        out.emailAddress = emailField.text.trim()
        out.displayName = String(account.displayName || "") || out.emailAddress
        out.incoming = Object.assign({}, account.incoming || {}, { host: inHost.text.trim(), port: Number(inPort.text) || 0,
                                                                   userName: userField.text.trim() || out.emailAddress })
        out.outgoing = Object.assign({}, account.outgoing || {}, { host: outHost.text.trim(), port: Number(outPort.text) || 0 })
        if (calendarUrlKind) out.calendar = Object.assign({}, account.calendar || {}, { url: urlField.text.trim() })
        if (contactsKind) out.contacts = books.settings(account.contacts || {})
        if (oauthKind) {
            const mechanism = appPassword.checked ? "plain" : "xoauth2"
            out.incoming.authMechanism = mechanism; out.outgoing.authMechanism = mechanism
            out.oauth = Object.assign({}, account.oauth || {}, { provider: kind === "gmail" ? "google" : "microsoft" })
        }
        if (kind === "gmail") {
            out.google = Object.assign({}, account.google || {}, { tasks: googleTasks.checked, drive: googleDrive.checked })
            if (!appPassword.checked) {
                const cal = Object.assign({}, account.calendar || {})
                const calProto = String(cal.protocol || "")
                const calUrl = String(cal.url || "")
                const legacyGoogleCalDav = calProto === "caldav"
                    && (calUrl.length === 0 || calUrl.indexOf("apidata.googleusercontent.com/caldav/") >= 0)
                if (googleCalendar.checked) {
                    if (calProto.length === 0 || calProto === "none" || legacyGoogleCalDav) {
                        cal.protocol = "gcal"
                        cal.authMechanism = "bearer"
                        cal.url = ""
                    }
                } else {
                    cal.protocol = "none"
                }
                out.calendar = cal
            }
        }
        return out
    }
    function lookup() {
        books.emailAddress = emailField.text.trim()
        if (books.enabled_) books.suggestUrl()
        // An explicit Google / Microsoft account keeps its provider preset
        // even for custom Google Workspace / Microsoft 365 domains.
        if (!mailKind || oauthKind || editingId.length > 0 || emailField.text.indexOf("@") < 1) return
        lookupId = "lookup-" + Date.now()
        service.autoConfig.lookup(lookupId, emailField.text.trim())
    }
    onAccepted: {
        accountError = ""
        if (step === "details" && oauthKind && !appPassword.checked) {
            const saved = editingId.length > 0 ? service.updateAccount(collect()) : service.addAccount(collect(), "")
            if (!saved.ok) {
                accountError = String(saved.error || qsTr("The account could not be saved."))
                Qt.callLater(dialog.open)
                return
            }
            editingId = String(saved.id || editingId)
            // AGENT-GUARD: MailService replies on a later turn. Correlate
            // only this dialog's request; another window shares the service.
            signInId = service.signIn(editingId)
            const pending = signInId
            Qt.callLater(function() { if (dialog.signInId === pending) dialog.open() })
            return
        }
        if (step === "details") {
            step = "testing"; testResult = null
            testId = "test-" + Date.now()
            service.testAccount(testId, collect(), passwordField.text)
            // AGENT-GUARD: T.Dialog emits accepted() BEFORE it closes, so a
            // plain open() here is a no-op that the close then undoes: the
            // dialog vanished, Save was unreachable and nothing was saved
            // (D-113). Reopen on the next turn, as every other path here does.
            Qt.callLater(dialog.open)
            return
        }
        if (step === "testing") {
            const saved = editingId.length > 0 ? service.updateAccount(collect(), passwordField.text) : service.addAccount(collect(), passwordField.text)
            if (!saved.ok) {
                accountError = String(saved.error || qsTr("The account could not be saved."))
                Qt.callLater(dialog.open)
            } else if (books.enabled_ && books.password.length > 0) {
                // A separate password for the address books only (M76).
                service.secrets.write("books-" + Date.now(), String(saved.id), "carddav", books.password)
            }
        }
    }
    // AGENT-GUARD: dismissing or opening another account invalidates late completions;
    // an unrelated shared-service result must not reopen a window's dialog.
    onRejected: { if (signInId.length > 0 && editingId.length > 0 && service !== null) service.cancelSignIn(editingId); signInId = ""; testId = ""; lookupId = "" }
    onTertiary: {
        if (editingId.length > 0) { service.removeAccount(editingId); return }
        step = "choose"; open()
    }
    Connections {
        target: dialog.service !== null ? dialog.service.autoConfig : null
        function onFinished(requestId, result) {
            if (requestId !== dialog.lookupId || !result.ok) return
            const typedName = nameField.text
            const typedEmail = emailField.text
            dialog.account = Object.assign({}, dialog.account, result.account || {})
            dialog.autoNote = String(result.note || result.providerName || "")
            const detectedKind = String((result.account || {}).kind || "")
            if (dialog.kind === "imap" && (detectedKind === "gmail" || detectedKind === "microsoft365")) {
                dialog.kind = detectedKind
                dialog.loadFields()
                nameField.text = typedName
                emailField.text = typedEmail
                return
            }
            inHost.text = String((result.account.incoming || {}).host || inHost.text)
            inPort.text = String((result.account.incoming || {}).port || inPort.text)
            outHost.text = String((result.account.outgoing || {}).host || outHost.text)
            outPort.text = String((result.account.outgoing || {}).port || outPort.text)
        }
    }
    Connections {
        target: dialog.service
        function onAccountTestFinished(requestId, result) {
            if (requestId !== dialog.testId) return
            dialog.testResult = result
            // The address books the test found are the ones saved (all on), unless chosen already.
            if (books.enabled_ && books.found.length === 0 && result.addressBooks)
                books.found = result.addressBooks.map(function(b) { return { url: String(b.url), name: String(b.name), enabled: true } })
        }
        function onOperationFinished(requestId, state, message) {
            if (dialog.signInId.length === 0 || requestId !== dialog.signInId) return
            dialog.signInId = ""
            if (state === "accepted") {
                dialog.accountError = ""
                dialog.close()
            } else {
                dialog.accountError = String(message || qsTr("Sign-in did not complete. Please try again."))
                dialog.open()
            }
        }
    }

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm

        Tk.Notice {
            objectName: "accountProblem"
            visible: dialog.accountError.length > 0
            variant: "danger"
            title: qsTr("Account needs attention")
            text: dialog.accountError
        }

        // ---- step 1: the kind ----
        Tk.Grid {
            objectName: "accountKinds"
            visible: dialog.step === "choose"
            columns: "1fr 1fr"
            columnGap: Tk.Theme.space.sm
            rowGap: Tk.Theme.space.sm
            Repeater {
                model: dialog.kinds
                delegate: Tk.Card {
                    id: kindCard
                    required property var modelData
                    objectName: "accountKind_" + modelData.id
                    interactive: true
                    tooltip: modelData.title + " — " + modelData.text
                    Accessible.role: Accessible.Button
                    onClicked: dialog.choose(modelData.id)
                    Tk.Flex {
                        direction: Tk.Flex.Row
                        align: Tk.Flex.Center
                        gap: Tk.Theme.space.md
                        Tk.Icon { name: kindCard.modelData.iconName; size: Tk.Theme.size.iconXl; color: Tk.Theme.color.accent }
                        Tk.Flex {
                            direction: Tk.Flex.Column
                            gap: 0
                            Tk.Flex.grow: 1
                            Tk.Flex.basis: 0
                            Tk.Label { text: kindCard.modelData.title; font.weight: Font.DemiBold }
                            Tk.Caption { text: kindCard.modelData.text; wrapMode: Text.Wrap; width: parent.width }
                        }
                    }
                }
            }
        }

        // ---- step 2: details ----
        Tk.Flex {
            visible: dialog.step === "details"
            direction: Tk.Flex.Column
            gap: Tk.Theme.space.sm
            Tk.PropertyRow { label: qsTr("Your name"); Tk.TextField { id: nameField; objectName: "accountName"; placeholderText: qsTr("Shown to people you write to") } }
            Tk.PropertyRow {
                label: dialog.kind === "ics" ? qsTr("Name") : qsTr("Email address")
                Tk.TextField { id: emailField; objectName: "accountEmail"; placeholderText: dialog.kind === "ics" ? qsTr("Holidays") : "you@example.com"; onEditingFinished: dialog.lookup() }
            }
            Tk.Switch {
                id: appPassword
                objectName: "accountAppPassword"
                visible: dialog.kind === "gmail"
                text: qsTr("Use an app password instead of signing in (mail only)")
            }
            Tk.PropertyRow {
                visible: dialog.kind !== "ics" && (!dialog.oauthKind || appPassword.checked)
                label: dialog.kind === "gmail" ? qsTr("App password") : qsTr("Password")
                hint: dialog.editingId.length > 0 ? qsTr("Leave empty to keep the saved password") : qsTr("Kept in your desktop keyring, never on disk")
                Tk.TextField { id: passwordField; objectName: "accountPassword"; echoMode: TextInput.Password }
            }
            Tk.Notice {
                visible: dialog.oauthKind && !appPassword.checked
                variant: "info"
                title: qsTr("Sign in with your browser")
                text: qsTr("QindaMail opens your browser to sign in; the token stays in your keyring. Signing in needs an OAuth client ID configured for this computer (see Mail ▸ Accounts help in docs/mail.md).")
            }
            Tk.Notice {
                objectName: "accountGoogleClient"
                visible: dialog.googleSignIn
                variant: dialog.googleClient.ok ? "info" : "warning"
                title: dialog.googleClient.ok ? qsTr("Google sign-in is set up on this computer") : qsTr("Google sign-in needs your client file")
                text: dialog.googleClient.ok ? qsTr("Your own Google client is configured.")
                                             : qsTr("Google asks every app for its own client. Create a “Desktop app” client in Google Cloud Console, download its JSON file and choose it below (docs/google.md walks through it).")
                                               + (String(dialog.googleClient.error || "").length > 0 && String(dialog.googleClient.error).indexOf("No OAuth client") < 0
                                                  ? "\n" + String(dialog.googleClient.error) : "")
            }
            Tk.Button {
                objectName: "accountGoogleClientFile"
                visible: dialog.googleSignIn
                variant: "outline"
                iconName: "key-round"
                text: dialog.googleClient.ok ? qsTr("Use another Google client file…") : qsTr("Use Google client file…")
                onClicked: clientFile.open()
            }
            Tk.Switch {
                id: googleCalendar
                objectName: "accountGoogleCalendar"
                visible: dialog.googleSignIn
                text: qsTr("Sync Google Calendar")
            }
            Tk.Button {
                objectName: "accountRefreshCalendars"
                visible: dialog.googleSignIn && dialog.editingId.length > 0 && googleCalendar.checked
                variant: "outline"
                iconName: "refresh-cw"
                text: qsTr("Refresh Google calendars")
                onClicked: if (dialog.service !== null) dialog.service.refreshCalendars(dialog.editingId)
            }
            Tk.Switch {
                id: googleTasks
                objectName: "accountGoogleTasks"
                visible: dialog.googleSignIn
                text: qsTr("Sync Google Tasks with the Tasks board")
            }
            Tk.Switch {
                id: googleDrive
                objectName: "accountGoogleDrive"
                visible: dialog.googleSignIn
                text: qsTr("Open and save documents in Google Drive (every Office app)")
            }
            Tk.PropertyRow {
                visible: dialog.calendarUrlKind
                label: dialog.kind === "exchange" ? qsTr("Server") : qsTr("Calendar URL")
                Tk.TextField { id: urlField; objectName: "accountUrl"; placeholderText: dialog.kind === "exchange" ? "https://mail.example.com/EWS/Exchange.asmx" : "https://…" }
            }
            Tk.Caption { visible: dialog.autoNote.length > 0; text: dialog.autoNote; wrapMode: Text.Wrap }
            AddressBookSection {
                id: books
                visible: dialog.contactsKind
                service: dialog.service
                forced: dialog.kind === "carddav"
                bearer: dialog.kind === "gmail" && !appPassword.checked
                accountPassword: passwordField.text
            }
            Tk.FormGroup {
                objectName: "accountServers"
                visible: dialog.mailKind
                title: qsTr("Server settings")
                collapsible: true
                collapsed: true
                Tk.PropertyRow { label: qsTr("Incoming"); Tk.Flex { direction: Tk.Flex.Row; gap: Tk.Theme.space.xs
                    Tk.TextField { id: inHost; objectName: "accountInHost"; Tk.Flex.grow: 1; placeholderText: "imap.example.com" }
                    Tk.TextField { id: inPort; objectName: "accountInPort"; implicitWidth: Tk.Theme.size.controlLg * 2; placeholderText: "993" } } }
                Tk.PropertyRow { label: qsTr("Outgoing"); Tk.Flex { direction: Tk.Flex.Row; gap: Tk.Theme.space.xs
                    Tk.TextField { id: outHost; objectName: "accountOutHost"; Tk.Flex.grow: 1; placeholderText: "smtp.example.com" }
                    Tk.TextField { id: outPort; objectName: "accountOutPort"; implicitWidth: Tk.Theme.size.controlLg * 2; placeholderText: "587" } } }
                Tk.PropertyRow { label: qsTr("User name"); Tk.TextField { id: userField; objectName: "accountUser"; placeholderText: qsTr("Usually your email address") } }
            }
        }

        // ---- step 3: test ----
        Tk.Flex {
            visible: dialog.step === "testing"
            direction: Tk.Flex.Column
            gap: Tk.Theme.space.sm
            Tk.Flex {
                visible: dialog.testResult === null
                direction: Tk.Flex.Row; align: Tk.Flex.Center; gap: Tk.Theme.space.sm
                Tk.Spinner { }
                Tk.Label { text: qsTr("Connecting to %1…").arg(inHost.text || urlField.text || emailField.text) }
            }
            Tk.Notice {
                objectName: "accountTestResult"
                visible: dialog.testResult !== null
                variant: dialog.testResult !== null && dialog.testResult.state === "accepted" ? "success" : "danger"
                title: dialog.testResult !== null && dialog.testResult.state === "accepted" ? qsTr("Everything works") : qsTr("That did not work")
                text: dialog.testResult !== null ? String(dialog.testResult.error || qsTr("The servers accepted the sign-in.")) : ""
            }
        }
    }

    Dialogs.FileDialog {
        id: clientFile
        title: qsTr("Choose the Google client file")
        fileMode: Dialogs.FileDialog.OpenFile
        nameFilters: [qsTr("Google client files (*.json)")]
        onAccepted: {
            const result = dialog.service.importGoogleClient(selectedFile)
            dialog.accountError = result.ok ? "" : String(result.error || "")
            dialog.googleClient = dialog.service.googleClientStatus()
        }
    }
}
