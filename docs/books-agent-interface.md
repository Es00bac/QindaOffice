<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
# QindaBooks: the same accounting workflows for people and agents

QindaBooks exposes its live company through the installed `qinda-agent` CLI,
MCP stdio server, and QindaTK's local JSON-RPC socket. Codex, Claude, Hermes,
OpenClaw and other harnesses use the same public contract. There is no
model-specific integration, paid model dependency, hidden browser, or separate
agent database. This requires QindaTK's D-362 SDK (`dev-libs/qindatk-0.1.0-r22`
or later) and this Books provider.

The provider registers **184 service operations** and fifteen workflow operations.
Its explicit inventory is `apps/qindabooks/src/books_agent_catalog.cpp`.
`tst_qindabooks_agent` compares every public BooksService/PayrollService method
against that inventory so new features cannot silently omit agent support.
An inherited QObject method, arbitrary property write, SQL statement or
credential read is not an accounting operation and cannot be invoked.

## Connect any harness

Open a company with the native **AI > Allow Local Agents to Read This Company** or
**Allow Local Agents to Control This Company** commands, or explicitly grant a new process:

```sh
qindabooks --agent-edit /absolute/path/company.qbooks
qinda-agent documents
qinda-agent inspect DOCUMENT_ID
qinda-agent actions DOCUMENT_ID
```

To work without a display, launch with `QT_QPA_PLATFORM=offscreen` and
`QT_QUICK_BACKEND=software`. For a company already open, grant its existing window. The launch flags create
a new process; concurrent editing of the same company file is not yet supported.
A normal launch starts disconnected. Grants are
window/session scoped; agents cannot increase them. The cooperative boundary
is the current OS user, using a private Unix socket, not an Internet listener.
Read access covers company and payroll data, including full identity/filing
fields returned by native payroll setup/employee editors and their masked
display alternatives. Bank/provider API credentials remain in the keyring.

A harness that supports MCP can launch the standard server:

```json
{"mcpServers":{"qindaoffice":{"command":"qinda-agent","args":["mcp"]}}}
```

The client tools discover granted companies, inspect revisions, discover typed
actions, invoke one, and poll activity. A harness with only shell tools can use
the CLI. A custom client can use the newline-delimited JSON-RPC contract in
[the shared interface](agent-interface.md). No harness settings are changed by
the application.

## Read, reason, then act

`inspect` gives the actual file, company settings/currency, closed date, active
workspace and accountant destination, selected transaction/customer/vendor, visible modals,
persistent UI commands, the last 32 bounded native notifications, asynchronous job state, and the opaque current revision.
Query the domain instead of guessing from a screenshot:

```sh
qinda-agent invoke DOCUMENT_ID books.accounts --args '{}' \
  --if-revision REVISION --request-id read-accounts
qinda-agent invoke DOCUMENT_ID books.documents \
  --args '{"filter":{"kind":"invoice","status":"open"}}' \
  --if-revision REVISION --request-id read-open-invoices
qinda-agent invoke DOCUMENT_ID books.runReport \
  --args '{"id":"profit_and_loss","options":{"from":"2026-01-01","to":"2026-03-31","basis":"accrual"}}' \
  --if-revision REVISION --request-id read-quarter
```

Action schemas name service parameters exactly. `books.saveDocument` takes
`{"draft":{...}}`; list/payment/settings writes usually take `{"map":{...}}`.
`payroll.runPayroll` takes `{"run":{...}}`. The catalog includes the existing
service documentation. Domain schemas describe transaction lines, payments,
credit/refund applications, journals, reports and time entries; the remaining
service maps use their existing read/draft/preview contracts in
[Books](books.md) and the public service headers.

Money inputs are decimal **text** in company currency (`"125.50"`) or, where
the schema permits it, integer **minor units** (`12550`). Never pass a floating
point monetary value. Quantity/rate fields are text. Outputs retain integer
minor units and formatted/plain text. Top-level qint64 parameters also accept
decimal strings for exact IDs outside JavaScript's safe integer range.
Nonempty dates must be actual ISO `yyyy-MM-dd` dates. File destinations are
absolute local `file:///` URLs with special characters percent encoded.

Every const service operation is explicitly `readOnly: true` and works under
Read or Edit. Read calls return fresh facts, check their revision/schema, and
do not consume mutation receipts. List results default to 200 rows. Supply
`"_page":{"offset":200,"limit":200}` and follow `page.next_offset` until null.
For maps, `_page.path` names a top-level array, such as a report's `rows` or a
statement's `lines`; those primary arrays are selected automatically. Whole
rows are omitted at the byte bound, with explicit page metadata. Oversized
fields are reported in `omitted_fields`; use a narrower query or file export.
Paging uses existing service queries, which still compute their full result
before the provider bounds the response.

## Posting, retries, and corrections

The native **Control This Company** grant (protocol value `edit`) covers
accounting posts/corrections, exports/backups, print submission and connection
management for this company. Its discovered operations state their effects.
All writes run the **same service/engine functions as QML**. A write requires
Edit, the latest revision, valid arguments and a unique request ID. If delivery
is uncertain, repeat the **identical request with the same ID**. The application
returns its original receipt rather than posting a duplicate. A replay is
historical: inspect for current state. The shared service retains up to 1,024
mutation receipts per process; a restart ends that deduplication session.

An ordinary company posts immediately to SQLite. There is no unsaved agent
copy, generic accounting Undo, automatic deletion, or bypass of a locked
period. Correct an invoice/bill through the engine's audited replacement path,
or use the appropriate void/adjust operation. An explicit lock override still
needs its reason. Synchronous postings record `agent/local:<operation>` in
the ledger's existing audit user field; this identifies the local-agent path,
not an authenticated model or person. The previous native audit user is restored
after the call. Connection/keyring operations can process other event-loop
callbacks, so they retain the controller identity instead of borrowing the
accounting actor. Background provider postings retain their normal identity.

```sh
qinda-agent invoke DOCUMENT_ID books.saveDocument \
  --args '{"draft":{"kind":"invoice","partyId":CUSTOMER_ID,"date":"2026-03-01","lines":[{"accountId":INCOME_ACCOUNT_ID,"description":"Consulting","amount":"125.50"}]}}' \
  --if-revision CURRENT_REVISION --request-id invoice-consulting-001
```

Replace the uppercase placeholders with the IDs from reads before sending
this example. Inspect the receipt's `status` and `result.ok/error`; a refused
operation is not a completed posting. Engine constraints continue to reject
unbalanced entries, invalid accounts, excess applications, unsupported edits
and closed periods. Customer and vendor credits and customer refunds now have
both service operations and human dialogs over the existing engine paths.

## Asynchronous work and external effects

`books.syncConnections` and `books.createPaymentLink` return a job ID and
running/finished state. This confirms acceptance, not the final outcome. Poll
`books.job` with `{"id":"JOB_ID"}`; `outcome` contains the final bounded
receipt, including the controller's `ok/errors` or URL. `books.jobs` lists
summaries for jobs started through this provider. In-flight jobs are preserved
at the bound; new work is refused until capacity is available. Keep the process open while it runs; jobs are session-local, bounded
to 128 entries, and cleared when this window changes company.
The native connection controller pins each operation to its starting company.
Closing or Save As invalidates late callbacks, including copies that retain
the same company UUID and transaction IDs. A remote request already accepted
by a provider can still have an external effect; a late payment-link result
reports that possibility instead of attaching the link to a replacement file.

Exports, backups, connection/token changes and payment-link creation require
Edit. Tokens are inputs to the native keyring route and are never exposed in
snapshots or receipts. Use `--args-file path.json` or `--args-file -` (stdin)
for credential-bearing requests to keep them out of process arguments.
`emailDocument`/`emailStatement` open a QindaMail draft; they do not send mail.
Recording a bill payment, owner payment, payroll or refund records accounting;
it does not initiate an online bank transfer or tax remittance.

`books.printers`, `books.setPrintSource`, `books.exportPrintSource` and
`books.print` expose the native output route, including statement/check batches
and alignment pages. Printing requires an explicitly named available printer.
A successful submission does not confirm paper output or clear the check
queue; `confirmCheckPrint` remains a separate, deliberate accounting operation.
The inspected print source and revision change when a human selects another
source, preventing a prepared print action from using stale context.

## Human navigation and unfinished dialogs

One destination catalog drives the navigation rail, menu, View ribbon, command
search and `books.navigate`. Customer Center, Vendor Center, Item List,
Chart of Accounts, Use Register, General Journal, Sales Tax Center, Report
Center, Employee Center and Payroll Center are direct routes. Customers and
vendors have name lists beside their transaction histories; double-click or
Enter opens the native editor. The rail collapses to named/tooltipped icons
at narrow widths and scrolls to every destination. Selecting a name through
`books.selectParty` also selects it in the human center. New invoices, customer
payments, statements and credit/refund forms retain that customer context;
vendor forms retain the selected vendor. The lists can show inactive names/items
for editing or reactivation. Customer payments can remain unapplied credit. Existing action IDs and
Ctrl+1 through Ctrl+8 workspace shortcuts retain their meanings.

`books.activateCommand` activates a discovered persistent UI action. Its
receipt confirms activation, not that a subsequently opened form was filled
or posted. Agent-access commands cannot be activated this way. Use semantic
service calls for complete automated transactions. Writes are blocked while
a human's modal form is open. Reads remain available. To deliberately discard
that input, call `books.dismissDialog` with its inspected `object_name` and
`discard:true`, then refresh. An empty-company setup wizard can be dismissed
before `books.createCompany`. Open requests follow the ordinary one-company
per-window flow; rediscover the opened company. A native menu grant covers its
window; another window needs its own grant. Launching with --agent-edit
explicitly grants subsequent windows in that process too. Save As copies and switches
to a new destination and refuses an existing target.

## Qualification and the wider requirement

The automated gates cover service coverage, the real ledger, credit/refund
posting, lock refusal and override audit, native-edit revision invalidation,
retry deduplication, read grants, paging, PDF output, Save As, all navigation
routes, dialog protection, human credit dialogs, and real process CLI/MCP
launches under both grants. UI fixtures and grabs cover 1280 and 520 pixels.
These gates do not establish every QuickBooks feature. The full required scope
and remaining work are recorded in [the parity program](plans/books-parity.md).
