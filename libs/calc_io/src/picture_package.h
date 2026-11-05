// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "workbook.h"

namespace QindaOffice::Calc::IO {
// A self-contained OPC picture fragment: one current picture, its encoded
// media and referenced picture assets. It never includes cells, workbook
// properties, macros, caches or other drawings from the source document.
QByteArray picturePackage(const Workbook &book, const ImageSpec &image, QString *error = nullptr);

struct PreparedPictureImport {
    ImageSpec image;
    WorkbookSource source;
};
// Detached preparation. The source copy gains a private drawing provenance
// for the imported picture; no live workbook is modified and no code runs.
std::optional<PreparedPictureImport> preparePictureImport(const QByteArray &package,
                                                         const WorkbookSource &destination,
                                                         QString *error = nullptr);
} // namespace QindaOffice::Calc::IO
