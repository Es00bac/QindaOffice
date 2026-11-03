// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Shared by the M104 (D-121) window tests of the Formulas tab
// (tst_calc_formulas_*_ui): buttons clicked and properties read by objectName,
// QML functions of a dialog called with values, a dialog that refuses its input
// (it closes and reopens with the reason, D-113), the pixels of a colour in a
// grab, named secondary windows, and a small sheet to work on.

#include "calc_m78_support.h"

#include "defined_names.h"
#include "function_catalogue.h"
#include "paths.h"
#include "qindacalc/src/calc_formulas.h"
#include "sheet.h"
#include "support/ribbon_gate.h"

#include <QFile>
#include <QSignalSpy>
#include <QUndoStack>

#include <limits>

namespace CalcTest::M104 {

using namespace CalcTest::M78;
using QindaOffice::Calc::CellAddr;
using QindaOffice::Calc::CellRange;
using QindaOffice::Calc::Err;
using QindaOffice::Calc::Value;

inline QWindow *namedWindow(const QString &name)
{
    for (QWindow *window : QGuiApplication::allWindows()) {
        if (window->objectName() == name) {
            return window;
        }
    }
    return nullptr;
}

// How many pixels of `area` are within `tolerance` (per channel) of `ink`.
inline int pixelsOf(const QImage &image, const QRect &area, const QColor &ink, int tolerance)
{
    int count = 0;
    for (int y = qMax(0, area.top()); y <= area.bottom() && y < image.height(); ++y) {
        for (int x = qMax(0, area.left()); x <= area.right() && x < image.width(); ++x) {
            const QColor c = image.pixelColor(x, y);
            if (qAbs(c.red() - ink.red()) <= tolerance && qAbs(c.green() - ink.green()) <= tolerance
                && qAbs(c.blue() - ink.blue()) <= tolerance) {
                ++count;
            }
        }
    }
    return count;
}

// A cell's number, or NaN: a failed comparison then prints the value it found (a Value prints as nothing).
inline double number(Scene &scene, int sheet, int row, int col)
{
    const Value value = scene.doc->workbook()->cellValue(sheet, row, col);
    if (const auto *n = std::get_if<double>(&value)) {
        return *n;
    }
    return std::numeric_limits<double>::quiet_NaN();
}

inline const QColor kBlue(0x1f, 0x4e, 0xc8);
inline const QColor kGreen(0x1f, 0x9d, 0x3a);

inline void click(Scene &scene, const char *name)
{
    QQuickItem *button = scene.item(QString::fromLatin1(name));
    QVERIFY2(button != nullptr, name);
    QMetaObject::invokeMethod(button, "clicked");
}

// A property of a named item as text (KeyValue's `value`, Notice's `title`, …).
inline QString prop(Scene &scene, const char *name, const char *property)
{
    QQuickItem *item = scene.item(QString::fromLatin1(name));
    return item != nullptr ? item->property(property).toString() : QStringLiteral("<no %1>").arg(QString::fromLatin1(name));
}

// A QML function of a dialog, called with up to two values.
inline void call(QObject *object, const char *method, const QVariant &a = {}, const QVariant &b = {})
{
    if (b.isValid()) {
        QMetaObject::invokeMethod(object, method, Q_ARG(QVariant, a), Q_ARG(QVariant, b));
    } else if (a.isValid()) {
        QMetaObject::invokeMethod(object, method, Q_ARG(QVariant, a));
    } else {
        QMetaObject::invokeMethod(object, method);
    }
}

// accept() on a dialog that refuses its input: it closes and, once closed, reopens
// with the reason (D-113: an open() inside the handler would be undone by the close).
inline bool refused(Scene &scene, const char *name)
{
    QObject *dialog = popup(scene, name);
    if (dialog == nullptr) {
        return false;
    }
    QSignalSpy closed(dialog, SIGNAL(closed()));
    QSignalSpy opened(dialog, SIGNAL(opened()));
    QMetaObject::invokeMethod(dialog, "accept");
    if (closed.isEmpty() && !closed.wait(4000)) {
        return false;
    }
    if (opened.isEmpty() && !opened.wait(4000)) {
        return false;
    }
    QTest::qWait(300);
    return dialog->property("opened").toBool();
}

// A1:A5 = 1..5 and B1:B5 = 10..50.
inline void fill(Scene &scene)
{
    for (int r = 0; r < 5; ++r) {
        type(scene, r, 0, QString::number(r + 1));
        type(scene, r, 1, QString::number((r + 1) * 10));
    }
}

inline QStringList nameRows(Scene &scene)
{
    QStringList rows;
    for (const QVariant &row : scene.host.formulas()->nameEntries()) {
        rows.append(row.toMap().value(QStringLiteral("name")).toString() + QLatin1Char('=')
                    + row.toMap().value(QStringLiteral("refersTo")).toString());
    }
    return rows;
}

// The recently used functions are a file under the app's config dir (the test's own temporary one).
inline void forgetRecents()
{
    QFile::remove(QindaOffice::Core::configDirFor(QindaOffice::Core::appLeaf()) + QStringLiteral("/functions.json"));
}

} // namespace CalcTest::M104
