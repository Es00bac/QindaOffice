// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "workbook.h"
namespace QindaOffice::Calc::IO {
// One native shape/text box/connector and only its referenced media. Theme
// appearance is frozen for transfer; source cells/macros/properties are absent.
QByteArray shapePackage(const Workbook &, const ShapeSpec &, QString *error = nullptr);
// Detached decoding. The returned shape owns its assets, has a fresh runtime
// identity and no source-package provenance. Paste supplies sheet/placement.
std::optional<ShapeSpec> shapeFromPackage(const QByteArray &, QString *error = nullptr);
}
