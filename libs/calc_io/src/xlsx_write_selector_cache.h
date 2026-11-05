// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "xlsx_manifest.h"
#include "ooxml_xml.h"
namespace QindaOffice::Calc::IO {
Ooxml::XmlElementPtr selectorCacheDefinition(const PatchManifest::SelectorCachePatch &,
    const QHash<QString, QByteArray> &parts, Ooxml::XmlElementPtr original = {});
}
