// SPDX-License-Identifier: GPL-3.0-or-later
#include "shape_spec.h"
#include "drawing_doc.h"
namespace QindaOffice::Calc {
bool ShapeSpec::isValid() const
{
    return part && part->tree && part->tree->ns == u"http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing"
        && Drawing::Doc(part).isValid();
}
}
