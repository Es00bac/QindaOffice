// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "presentation.h"
#include "drawing_context.h"
namespace QindaOffice::Show::Pptx {
namespace Ooxml = QindaOffice::Ooxml;
using Drawing::IO::nsA;
using Drawing::IO::nsP;
using Drawing::IO::nsR;
using Drawing::IO::nsC;
using Drawing::IO::nsMc;
using Drawing::IO::emuToPt;
using Drawing::IO::ThemeContext;
using Drawing::IO::parseThemeContext;
using Drawing::IO::PartContext;
using Drawing::IO::color;
using Drawing::IO::eightBit;
using Drawing::IO::childColor;
using Drawing::IO::ResolvedFill;
using Drawing::IO::fillFrom;
using Drawing::IO::fillFromReference;
using Drawing::IO::ResolvedLine;
using Drawing::IO::lineFrom;
using Drawing::IO::lineFromReference;
using Drawing::IO::RunProps;
using Drawing::IO::ParaProps;
using Drawing::IO::ListStyle;
using Drawing::IO::parseRunProps;
using Drawing::IO::parseParaProps;
using Drawing::IO::parseListStyle;
using Drawing::IO::applyBodyProps;
using Drawing::IO::officeBodyDefaults;
using Drawing::IO::resolveTypeface;
using Drawing::IO::RelatedData;
using Drawing::IO::relatedData;
using Drawing::IO::hyperlinkFrom;
[[nodiscard]] ShowAction actionFrom(const PartContext &, const Ooxml::XmlElement *);
[[nodiscard]] QString appLayoutName(const QString &type);
} // namespace QindaOffice::Show::Pptx
