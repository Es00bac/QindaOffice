// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Other workbooks a workbook refers to (M103, D-119): Excel's externalLink
// parts as the engine holds them, and everything the engine does with them
// that needs no file — reading a reference from the cache, turning what was
// typed ([Book2.xlsx]Sheet1!A1) into the link's number, showing a formula
// the way the formula bar does, refreshing a link from a workbook the caller
// has read, and breaking a link into the values it stands for.
//
// AGENT-NOTE: a workbook never reads another workbook's FILE here (the engine
// is Qt Core only and no file is read without the user asking): a reference
// to [n] reads the cache the file carried — each external sheet's cells as
// Excel last saw them (<sheetDataSet>). A sheet without a cache is #REF!,
// which is Excel's answer too. calc_io fills `externalLinks` on read and
// writes it back; QindaCalc's Edit Links dialog reads a source through
// calc_io and hands the result to refreshExternalLink.
//
// AGENT-CONTRACT: the number of a link in a formula ([1]) is its place in
// Workbook::externalLinks plus one, and so is its place in the file's
// <externalReferences>. Every change to the list that is not an append
// (breakExternalLink) renumbers the formulas in the same call.

#include "parser.h"
#include "value.h"

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

namespace QindaOffice::Calc {

class Workbook;

// A sheet's cache: <sheetData sheetId=…>. Blank cells are not stored.
struct ExternalSheetCache {
    qint32 sheetId = 0;          // index into ExternalLink::sheetNames
    bool refreshError = false;   // refreshError="1": cells it lacks are #REF!, not blank
    QHash<quint64, Value> cells; // CellAddr::key() → the value Excel cached
    bool operator==(const ExternalSheetCache &) const = default;
};

// A defined name of the other workbook, <definedName name refersTo sheetId/>.
struct ExternalName {
    QString name;
    QString refersTo;     // as written, leading '='
    qint32 sheetId = -1;  // the sheet it is scoped to (index into sheetNames); -1: the workbook
    bool operator==(const ExternalName &) const = default;
};

struct ExternalLink {
    // Excel's externalLink holds a workbook, a DDE link or an OLE link. Only
    // a workbook is read from and written back; the others are kept as the
    // file had them and listed, but nothing can be updated or broken.
    enum class Kind : quint8 { Workbook, Dde, Ole };
    // Edit Links' Status column. Session state: a file says nothing of it.
    enum class Status : quint8 { NotUpdated, Ok, SourceNotFound, SheetNotFound };

    Kind kind = Kind::Workbook;
    QString target;         // the externalLinkPath relationship's Target, as written
    QString targetType;     // that relationship's Type ("" = externalLinkPath)
    QStringList sheetNames; // <sheetNames>
    QList<ExternalName> names;
    QList<ExternalSheetCache> caches;
    Status status = Status::NotUpdated;
    // The part this link came from in WorkbookSource::carried; empty for one
    // made here. A link the session did not change (`modified` false) is
    // written back from that part byte for byte.
    QString sourcePart;
    bool modified = false;

    [[nodiscard]] const ExternalSheetCache *cacheFor(qint32 sheetId) const;
    bool operator==(const ExternalLink &) const = default;
};

// ---- addressing: an external sheet as the evaluator numbers it ----
inline constexpr qint32 kExternalSheetsPerBook = 4096;
[[nodiscard]] constexpr qint32 externalSheetNumber(qint32 book, qint32 sheetId)
{
    return kExternalSheetBase + (book - 1) * kExternalSheetsPerBook + sheetId;
}

// ---- a link for people ----
// The path the target names, decoded ("file:///home/me/Book2.xlsx" is
// "/home/me/Book2.xlsx"; "My%20Book.xlsx" is "My Book.xlsx"), its directory
// with the trailing separator ("" for a bare file name) and its file name.
[[nodiscard]] QString externalLinkPath(const ExternalLink &link);
[[nodiscard]] QString externalLinkDirectory(const ExternalLink &link);
[[nodiscard]] QString externalLinkFileName(const ExternalLink &link);
// The target a typed path becomes: a bare or relative path stays relative,
// an absolute POSIX path is file:/// and percent-encoded.
[[nodiscard]] QString externalTargetForPath(const QString &path);

// ---- typed references ----
// `ast` with every reference or name that names its workbook by file turned
// into the link's number (a link is made when there is none), and every 3-D
// span in sheet order (a span on one sheet is that sheet). The same tree is
// returned when nothing changed.
[[nodiscard]] NodePtr resolveExternalBooks(Workbook &book, const NodePtr &ast);
// A formula of `book` as the formula bar shows it: [1]Sheet1!A1 as
// [Book2.xlsx]Sheet1!A1, or '/data/[Book2.xlsx]Sheet1'!A1 when the link has
// a directory. The text comes back unchanged when it has no external
// reference.
[[nodiscard]] QString externalFormulaForDisplay(const Workbook &book, const QString &formula);

// ---- links ----
// True when a formula on sheet `sheet` uses link `linkNumber` (1-based; 0:
// any link), directly or through a name.
[[nodiscard]] bool usesExternalLink(const Workbook &book, const NodePtr &ast, qint32 linkNumber, qint32 sheet);
// Recalculates every formula that uses a link: after a cache changed.
void recalcExternalUsers(Workbook &book);

// Re-reads link `index` (0-based) from the workbook that is its source: the
// sheet names, the names the formulas use and, for each sheet they refer to,
// the cells they refer to — the values Excel would have cached. Status
// becomes Ok (SheetNotFound when a sheet a formula names is not in the
// source); the link is marked modified and its users recalculate.
void refreshExternalLink(Workbook &book, qint32 index, const Workbook &source);
// The link could not be read (no such file): Status SourceNotFound.
void markExternalLinkMissing(Workbook &book, qint32 index);
// Change Source: the link now names another file. Its cache stays until the
// next refresh; the part is rewritten on save.
void setExternalLinkTarget(Workbook &book, qint32 index, const QString &target);
// Break Link: every formula that uses the link becomes its current value
// (an array formula or a spill, all its cells), a name that refers into it
// becomes #REF!, the link is removed and the later links renumbered.
// False when `index` is no workbook link.
bool breakExternalLink(Workbook &book, qint32 index);

} // namespace QindaOffice::Calc
