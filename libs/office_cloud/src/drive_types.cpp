// SPDX-License-Identifier: GPL-3.0-or-later
#include "drive_types.h"

#include <QFileInfo>
#include <QMimeDatabase>

namespace QindaOffice::Cloud {

bool DriveFile::isNative() const
{
    return mimeType == kDocMime || mimeType == kSheetMime || mimeType == kSlidesMime;
}

QString exportMimeFor(const QString &nativeMime)
{
    if (nativeMime == kDocMime) return kDocxMime;
    if (nativeMime == kSheetMime) return kXlsxMime;
    if (nativeMime == kSlidesMime) return kPptxMime;
    return {};
}

QString suffixForMime(const QString &mime)
{
    if (mime == kDocxMime) return QStringLiteral("docx");
    if (mime == kXlsxMime) return QStringLiteral("xlsx");
    if (mime == kPptxMime) return QStringLiteral("pptx");
    return {};
}

QString nativeMimeFor(const QString &ooxmlMime)
{
    if (ooxmlMime == kDocxMime) return kDocMime;
    if (ooxmlMime == kXlsxMime) return kSheetMime;
    if (ooxmlMime == kPptxMime) return kSlidesMime;
    return {};
}

QString mimeForFileName(const QString &name)
{
    const QString suffix = QFileInfo(name).suffix().toLower();
    if (suffix == QLatin1String("docx")) return kDocxMime;
    if (suffix == QLatin1String("xlsx")) return kXlsxMime;
    if (suffix == QLatin1String("pptx")) return kPptxMime;
    const QString guess = QMimeDatabase().mimeTypeForFile(name, QMimeDatabase::MatchExtension).name();
    return guess.isEmpty() ? QStringLiteral("application/octet-stream") : guess;
}

} // namespace QindaOffice::Cloud
