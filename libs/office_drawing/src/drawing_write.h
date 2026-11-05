// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// DrawingML spelling of the model for the pptx writer (internal; D-070):
// colours, fills, outlines, and text bodies.
//
// Text is written so it READS BACK as the same effective values: a run or
// paragraph whose formatting equals one the reader produced from the
// source (same level, same values) reuses that source a:rPr / a:pPr
// verbatim, keeping its inheritance and theme links (D-068 rule 3); any
// other formatting is spelled out explicitly.

#include "drawing_context.h"

#include <functional>

namespace QindaOffice::Drawing::IO {

// Callbacks are used synchronously; the caller retains all package ownership.
// Supply image for picture fills, hyperlink for new links, carry for provenance.
struct WriteContext {
    std::function<QString(const QByteArray &, const QString &)> image;
    std::function<Ooxml::XmlElementPtr(const QString &)> hyperlink;
    std::function<void(Ooxml::XmlElement &, const QString &)> carry;
};

// a:srgbClr (with a:alpha below 100 %).
[[nodiscard]] Ooxml::XmlElementPtr colorElement(const QColor &color);
// The fill element for a plain colour or a FillStyle (a:noFill when the
// colour is transparent).
[[nodiscard]] Ooxml::XmlElementPtr fillElement(WriteContext &out, const QColor &plain, const FillStyle &style);
// a:ln; `visible` false writes <a:ln><a:noFill/></a:ln>.
[[nodiscard]] Ooxml::XmlElementPtr lineElement(const QColor &color, qreal width, const LineStyle &line, bool visible);

// Where a text body came from, for reuse.
struct TextSource {
    const Ooxml::XmlElement *txBody = nullptr;     // the source p:txBody / a:txBody
    const QList<TextParagraph> *pristine = nullptr; // what the reader produced from it
    const TextBodyStyle *pristineBody = nullptr;
    QString part;                                   // the source part (hyperlink ids)
    // M67 (D-076), table cells: a run's formatting is compared with the
    // style's look of its region factored out (sourceKey for the source's
    // runs, currentKey for the model's), so text that only moved into
    // another style region keeps its source a:rPr; generatedRun trims an
    // a:rPr the writer spells itself of what the table style supplies.
    std::function<TextRun(const TextRun &)> sourceKey{};
    std::function<TextRun(const TextRun &)> currentKey{};
    std::function<void(Ooxml::XmlElement &, const TextRun &)> generatedRun{};
};

// p:txBody (or a:txBody inside a table cell when `ns` is DrawingML's).
[[nodiscard]] Ooxml::XmlElementPtr textBodyElement(WriteContext &out, const QString &ns,
                                                   const QList<TextParagraph> &paragraphs,
                                                   const TextBodyStyle &body, const TextSource &source = {});

// Points → EMU as written in attributes.
[[nodiscard]] QString emu(qreal points);

} // namespace QindaOffice::Drawing::IO
