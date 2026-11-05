// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "workbook.h"
#include <functional>
namespace QindaOffice::Calc {
// Borrowed references are valid only until either object list is mutated.
// Structural operations share placement logic without copying image bytes
// or reaching into native shape trees.
inline QList<std::reference_wrapper<DrawingAnchor>> drawingAnchors(Workbook &book)
{
    QList<std::reference_wrapper<DrawingAnchor>> out; out.reserve(book.images.size() + book.shapes.size());
    for (auto &image : book.images) out.append(image);
    for (auto &shape : book.shapes) out.append(shape);
    return out;
}
inline QList<std::reference_wrapper<const DrawingAnchor>> drawingAnchors(const Workbook &book)
{
    QList<std::reference_wrapper<const DrawingAnchor>> out; out.reserve(book.images.size() + book.shapes.size());
    for (const auto &image : book.images) out.append(image);
    for (const auto &shape : book.shapes) out.append(shape);
    return out;
}
}
