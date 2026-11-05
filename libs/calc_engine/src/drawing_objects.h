// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "workbook.h"
#include <functional>
namespace QindaOffice::Calc {
// Borrowed references are valid only until an object list is mutated.
// Placement is shared; chart formulas are rewritten separately.
inline QList<std::reference_wrapper<DrawingAnchor>> drawingAnchors(Workbook &book)
{
    QList<std::reference_wrapper<DrawingAnchor>> out;
    out.reserve(book.images.size() + book.shapes.size() + book.charts.size() + book.selectorViews.size());
    for (auto &image : book.images) out.append(image);
    for (auto &shape : book.shapes) out.append(shape);
    for (auto &chart : book.charts) out.append(chart);
    for (auto &selector : book.selectorViews) out.append(selector);
    return out;
}
inline QList<std::reference_wrapper<const DrawingAnchor>> drawingAnchors(const Workbook &book)
{
    QList<std::reference_wrapper<const DrawingAnchor>> out;
    out.reserve(book.images.size() + book.shapes.size() + book.charts.size() + book.selectorViews.size());
    for (const auto &image : book.images) out.append(image);
    for (const auto &shape : book.shapes) out.append(shape);
    for (const auto &chart : book.charts) out.append(chart);
    for (const auto &selector : book.selectorViews) out.append(selector);
    return out;
}
}
