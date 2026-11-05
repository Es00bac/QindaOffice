// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QByteArray>
#include <QString>
#include <QVariantMap>
namespace QindaOffice::Calc {
class Workbook;
// Mutates only on a valid complete DrawingML theme. Re-resolves cached
// theme colors/fonts while keeping explicit RGB/font choices and style ids.
// The caller owns undo, repaint and lifetime, on the document's GUI thread.
// This resolver leaves resource ownership alone; importers use calc_io's
// setDocumentTheme to replace XML and its resource package atomically.
QString documentThemeProblem(const QByteArray &xml);
bool applyDocumentTheme(Workbook &book, const QByteArray &xml, QString *error = nullptr);
QVariantMap documentThemeState(const QByteArray &xml);
// Edit the theme's named palette and Latin heading/body fonts, keeping its
// effect and non-Latin font schemes. Empty output means validation failed.
QByteArray editDocumentTheme(const QByteArray &base, const QVariantMap &changes, QString *error = nullptr);
}
