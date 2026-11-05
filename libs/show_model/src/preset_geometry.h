// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// D-153: DrawingML geometry is shared by Calc, Show and Word. Keep this
// source-compatible Show boundary; implementations live in office_ooxml.
#include "ooxml_geometry.h"
namespace QindaOffice::Show { namespace Geometry = Ooxml::Geometry; }
