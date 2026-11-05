// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "drawing_anchor.h"
#include <memory>
namespace QindaOffice::Drawing { struct Part; }
namespace QindaOffice::Calc {
// Native DrawingML shape/connector; raw formatting and assets remain shared
// and immutable across snapshots. Edits publish a new Drawing::Part.
struct ShapeSpec : DrawingAnchor {
    ShapeSpec() { lockAspect = false; }
    std::shared_ptr<const Drawing::Part> part;
    bool isValid() const;
    bool operator==(const ShapeSpec &) const = default;
};
}
