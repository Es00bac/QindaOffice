// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "image_spec.h"
#include "shape_spec.h"
#include <QJsonObject>
#include <optional>
namespace QindaOffice::Apps::QindaCalc {
QJsonObject imageToJson(const Calc::ImageSpec &);
Calc::ImageSpec imageFromJson(const QJsonObject &);
QJsonObject shapeToJson(const Calc::ShapeSpec &);
std::optional<Calc::ShapeSpec> shapeFromJson(const QJsonObject &);
}
