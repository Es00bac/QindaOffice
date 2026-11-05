// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QByteArray>
#include <QString>
namespace QindaOffice::Calc {
// A worksheet's tiled screen background. It is not a floating picture and
// never prints. Imported bytes remain unchanged, even if a renderer lacks
// their codec. initialized=false is only the old-recovery compatibility
// path: the carry package still owns an unmodeled background in that case.
struct SheetBackground {
    QByteArray data;
    QString mediaType;
    QString extension;
    bool initialized = true;
    bool operator==(const SheetBackground &) const = default;
};
}
