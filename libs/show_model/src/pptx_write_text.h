// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "pptx_write_context.h"
#include "drawing_write.h"
namespace QindaOffice::Show::Pptx {
using Drawing::IO::TextSource;
using Drawing::IO::colorElement;
using Drawing::IO::lineElement;
using Drawing::IO::emu;
[[nodiscard]] Ooxml::XmlElementPtr fillElement(PartWriter &, const QColor &, const FillStyle &);
[[nodiscard]] Ooxml::XmlElementPtr backgroundElement(PartWriter &, const Background &);
[[nodiscard]] Ooxml::XmlElementPtr textBodyElement(PartWriter &, const QString &, const QList<TextParagraph> &,
                                                  const TextBodyStyle &, const TextSource &source = {});
}
