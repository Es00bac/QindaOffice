// SPDX-License-Identifier: GPL-3.0-or-later
// What each Paste Special choice brings (calc_paste.h) and the entries of the
// Paste gallery and the Paste Options button.

#include "calc_paste.h"

#include <QCoreApplication>

namespace QindaOffice::Apps::QindaCalc {

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("CalcPaste", text);
}

} // namespace

PasteParts partsOf(const PasteOptions &options)
{
    PasteParts p;
    switch (options.what) {
    case PasteWhat::All:
        p = {true, false, true, true, true, true, false, true, true, true, true, false, false, false};
        p.replaceComments = true;
        break;
    case PasteWhat::AllSourceTheme:
        p = {true, false, true, true, true, true, false, true, true, true, true, false, true, false};
        p.replaceComments = true;
        break;
    case PasteWhat::AllExceptBorders:
        p = {true, false, true, true, false, true, false, true, true, true, true, false, false, false};
        p.replaceComments = true;
        break;
    case PasteWhat::AllMergingConditionalFormats:
        p = {true, false, true, true, true, true, true, true, true, true, true, false, false, false};
        p.replaceComments = true;
        break;
    case PasteWhat::Formulas:
        p.contents = true;
        break;
    case PasteWhat::Values:
        p.contents = p.asValues = true;
        break;
    case PasteWhat::Formats:
        p.numberFormat = p.otherFormats = p.borders = p.conditional = p.merges = true;
        break;
    case PasteWhat::CommentsAndNotes:
        p.comments = true;
        break;
    case PasteWhat::Validation:
        p.validation = true;
        break;
    case PasteWhat::ColumnWidths:
        p.columnWidths = true;
        break;
    case PasteWhat::FormulasAndNumberFormats:
        p.contents = p.numberFormat = true;
        break;
    case PasteWhat::ValuesAndNumberFormats:
        p.contents = p.asValues = p.numberFormat = true;
        break;
    case PasteWhat::ValuesAndSourceFormatting:
        p.contents = p.asValues = p.numberFormat = p.otherFormats = p.borders = p.sourceTheme = true;
        break;
    }
    p.columnWidths = p.columnWidths || options.keepColumnWidths;
    // Paste Link makes formulas of the contents; the operation works on values only.
    return p;
}

QList<PasteChoice> pasteChoices()
{
    const auto make = [](const char *id, const char *label, PasteWhat what, auto tweak) {
        PasteChoice choice{QString::fromLatin1(id), tr(label), {}};
        choice.options.what = what;
        tweak(&choice.options);
        return choice;
    };
    const auto none = [](PasteOptions *) {};
    return {
        make("paste", "Paste", PasteWhat::All, none),
        make("formulas", "Formulas", PasteWhat::Formulas, none),
        make("formulasNumberFormat", "Formulas & Number Formatting", PasteWhat::FormulasAndNumberFormats, none),
        make("keepSource", "Keep Source Formatting", PasteWhat::AllSourceTheme, none),
        make("noBorders", "No Borders", PasteWhat::AllExceptBorders, none),
        make("keepWidths", "Keep Source Column Widths", PasteWhat::All, [](PasteOptions *o) { o->keepColumnWidths = true; }),
        make("transpose", "Transpose", PasteWhat::All, [](PasteOptions *o) { o->transpose = true; }),
        make("values", "Values", PasteWhat::Values, none),
        make("valuesNumberFormat", "Values & Number Formatting", PasteWhat::ValuesAndNumberFormats, none),
        make("valuesSource", "Values & Source Formatting", PasteWhat::ValuesAndSourceFormatting, none),
        make("formatting", "Formatting", PasteWhat::Formats, none),
        make("link", "Paste Link", PasteWhat::All, [](PasteOptions *o) { o->link = true; }),
    };
}

} // namespace QindaOffice::Apps::QindaCalc
