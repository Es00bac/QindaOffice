// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QByteArray>
#include <QHash>
#include <QStringList>
namespace QindaOffice::Calc::IO {
// Final package pass, after carry/theme resources. Keeps native ChartEx
// frames editable and refreshes real PNG alternatives for older readers.
// A Core-only caller retains its existing images and receives a warning;
// desktop applications and offscreen QGuiApplication callers render them.
bool writeChartFallbacks(QHash<QString, QByteArray> *parts, QStringList *warnings, QString *error);
}
