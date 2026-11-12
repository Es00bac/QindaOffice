<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
# QindaBooks: complete accountant and agent parity

The 2026-11-11 requirement is that a professional accountant familiar with
QuickBooks can complete the same work in QindaBooks, and any capable agent can
complete it through a harness-neutral interface. Navigation labels alone do
not establish that result. Every accounting capability needs a human workflow,
a discoverable structured agent operation, the same posting/validation rules,
inspectable outcomes, and meaningful regression coverage.

Until an edition-specific preference is supplied, the target combines
**QuickBooks Desktop Enterprise/Accountant and QuickBooks Online Advanced**.
The user's new requirement supersedes older QindaBooks declarations that
inventory, job costing or multicurrency are permanently out of scope.
Those capabilities are required and currently unfinished.

## Current verified architecture

One ordinary window owns one `.qbooks` company, one ledger and one set of
BooksService/PayrollService operations. People use QindaTK controls and the
ActionModel; agents use QindaTK CLI/MCP/local JSON-RPC. No second accounting
implementation or direct-SQL agent backdoor is introduced. The initial control
delivery covers all 184 public service operations and fifteen workflow operations,
read-only queries, bounded results, audited writes and retry receipts.
See [the public agent contract](../books-agent-interface.md).

Accountant navigation now has direct centers/lists and customer/vendor
transaction histories. Existing engine customer refunds and credit application
paths are exposed through both UI and agents. These are concrete improvements
to the existing product, not a claim of complete Enterprise/Advanced parity.

## Required remaining capability families

| Family | Existing foundation | Work still required for the full target |
| --- | --- | --- |
| Sales and receivables | Estimates, invoices/drafts, receipts, credit memos, payment applications, refunds, statements, recurring invoices | Sales orders and fulfillment; progress invoicing; billable expenses; price levels/rules; batch invoicing and review; accountant reclassification/corrections |
| Purchases and payables | Bills, credits, checks, grouped bill payments, purchase orders and partial receipts | Full receiving/fulfillment and landed costs; recurring/batch purchasing; approval flows; advanced purchasing controls |
| Inventory | Non-inventory products, quantities on document lines, purchase receipts | Stock ledger; valuation and COGS; average/FIFO costing as required; adjustments, assemblies, units, sites/bins, lots/serials and barcode workflows |
| Jobs/projects | Customer tags on document lines, billable time and reports | Hierarchical customer:jobs/projects; expense and labor allocation; actual-versus-estimate cost/profitability; billing rates; WIP and progress billing |
| Banking | Statement files, matching/rules, registers, reconciliation, Mercury/Stripe | Broader connection/provider coverage; comprehensive reconciliation history/correction UI; professional period-end and exception workflows |
| Accountant tools and reports | Cash/accrual reports, drill-down, budgets, audit, closing locks, CSV/Excel/PDF | Coverage against the reference report catalog; advanced customization/memorization; batch corrections and accountant review; fixed assets/depreciation and accountant exchange workflows |
| Currency and entities | One functional currency and one company per file | Foreign-currency documents/payments, rate tables and realized/unrealized gains; consolidated/intercompany reporting and entity controls where the chosen reference supports them |
| Payroll and compliance | Federal/Colorado calculations, configurable other tax items, paychecks, liabilities and filing exports | Qualification for each required jurisdiction/year; direct-deposit/payment integrations; e-filing/remittance routes; complete 1099 workflows |
| Collaboration and controls | Single-user file, append-only accounting audit, explicit local agent grants | Multi-user concurrency, roles/permissions, approval enforcement, attachments/custom fields and controlled external integrations |
| Interchange | QuickBooks IIF/list import/export with preview/refusals, Excel/CSV/PDF reports | Measured migration coverage for advanced objects, source-to-target balance reconciliation and explicit treatment of unsupported data; native QBB/QBW compatibility must not be implied |
| Human and agent reachability | Full current service catalog; familiar centers; native domain dialogs | New features must add UI and agent support together; complete nested schemas, large-company query performance, long-running job/cancellation handling and durable integration qualification |

## Acceptance for every capability

Use a realistic company fixture and a concrete accountant task. Verify the
native UI path at wide and narrow sizes and its keyboard/command-search route.
Run the same task through CLI/MCP; compare documents, postings, applications,
totals and reports. Exercise refusals, locked periods, retries, stale revisions
and corrections. Save/reopen or export/import and reconcile the balances.
Record external-service qualification separately from offline engine evidence.
Do not label an unsupported operation complete because its menu is present.

The control provider's coverage test is a continuing gate: a new public service
method must be explicitly registered, described and classified as Read or Edit.
New capability work must also update this matrix and the user verification
checklist. No model fan-out or independent model review is required or authorized.

## Reference scope

Intuit's [Enterprise feature catalog](https://quickbooks.intuit.com/desktop/enterprise/features/)
describes advanced inventory, permissions, order management, job costing,
payroll and reporting. Its [Enterprise Accountant product page](https://quickbooks.intuit.com/accountants/products-solutions/accounting/desktop/)
describes accountant workflows and advanced reporting/inventory. The
[Online Advanced catalog](https://quickbooks.intuit.com/online/advanced/)
also anchors permissions, workflow automation, batch transactions, project
financials and configurable analytics. The
[chart-of-accounts guide](https://quickbooks.intuit.com/learn-support/en-us/help-article/chart-accounts/learn-chart-accounts-quickbooks/L5KDqxweR_US_en_US)
and [list/center workflow](https://quickbooks.intuit.com/learn-support/en-ca/help-article/chart-accounts/merge-list-entries-quickbooks-desktop/L4MX2KlUy_CA_en_CA)
anchor familiar navigation terminology. Consult the exact edition's current
documentation while implementing each feature; this matrix is a source audit
and program definition, not an assertion that the reference products have
identical capabilities. Sources checked 2026-11-11.
