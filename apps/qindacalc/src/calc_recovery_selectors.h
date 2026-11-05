// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "selector.h"
#include <QJsonArray>
#include <optional>

namespace QindaOffice::Apps::QindaCalc {
QJsonArray selectorCachesToJson(const QList<Calc::SelectorCache> &caches);
std::optional<QList<Calc::SelectorCache>> selectorCachesFromJson(const QJsonArray &array);
QJsonArray selectorViewsToJson(const QList<Calc::SelectorView> &views);
std::optional<QList<Calc::SelectorView>> selectorViewsFromJson(const QJsonArray &array);
} // namespace QindaOffice::Apps::QindaCalc
