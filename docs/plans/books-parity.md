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

## Priority: the user's game and Fresh Start contract work

The user clarified on 2026-11-11 that the immediate use case is their own
game-development activity and contract work paid by Fresh Start Center, which
they believe is 1099 work. Fresh Start is the user's client in this scope.
The older D-045 reference to keeping a nonprofit-style centre's books does
not establish that the user is managing Fresh Start's finances.

This clarification prioritizes the following acceptance cases within the
broader parity program. It does not establish a tax entity, tax election,
employment classification, jurisdiction, bank, or game sales channel. Do not
create a company per client or combine legal entities based on these notes.

| Personal workflow | Existing support and remaining qualification |
| --- | --- |
| Fresh Start contract income | Customer records, invoices, partial/full payments, time billing and receivables are implemented. Verify the actual contract's billing and payment workflow, including any reimbursements. |
| Information returns received | Reconcile any 1099 received to the underlying payment records; do not post the form as additional income. A reviewable year-end comparison still needs qualification. Issuing 1099s to contractors the user hires is a separate workflow, required if that situation applies. |
| Game-development spending | Accounts, bills, expenses and split journal entries can record costs and distinguish activities. Retaining source documents, equipment/depreciation and development-cost classifications need a complete workflow; recording a cost does not determine its tax deductibility. |
| Game income | Sales/receipts, refunds and bank reconciliation are available. Confirm the storefront, publisher or direct-payment channel, then qualify statement-to-ledger mapping, fees, refunds, withholding where applicable, and bank payouts. Generic bank imports and Stripe support do not prove another storefront's integration. |
| Owner finances and taxes | Owner payments, estimated-tax planning, set-asides and recorded tax payments exist. Configure and verify them against the actual entity, tax year, jurisdiction and other relevant income. Return preparation/submission and electronic payments require an outside workflow. |
| Delegated operation | Run the same business cycle through the human UI and CLI/MCP, preserving supporting evidence, reconciliation and audit history. Qualify any outside tools needed to send messages, move funds or submit returns. Existing temporary-company tests do not establish completion of the user's real workflow. |

Use income/expense categories or classes to distinguish the activities where
appropriate; company-file boundaries follow the confirmed business structure.
The next personal acceptance run should cover source documents, contract
billing, game costs and a representative payout, bank reconciliation, activity
reports, tax planning and year-end information-return comparison. Scope the
game-payout portion to the user's chosen channel once known.

IRS references for the information-return distinction:
[independent-contractor income and estimated taxes](https://www.irs.gov/faqs/interest-dividends-other-types-of-income/1099-misc-independent-contractors-and-self-employed/1099-misc-independent-contractors-and-self-employed-3)
and [reconciling Form 1099-K with payment records and adjustments](https://www.irs.gov/businesses/what-to-do-with-form-1099-k).
These are reference requirements, not a determination of the user's filing status.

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
