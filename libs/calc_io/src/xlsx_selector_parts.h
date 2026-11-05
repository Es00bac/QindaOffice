// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "xlsx_manifest.h"
#include "ooxml_package.h"
namespace QindaOffice::Calc::IO::SelectorParts {
struct Link { QString id, type, target; };
QList<Link> links(const QHash<QString, QByteArray> &, const QString &owner);
QString addLink(QHash<QString, QByteArray> &, const QString &owner, const QString &target, const QString &type);
void removeLink(QHash<QString, QByteArray> &, const QString &owner, const QString &id);
QString uniquePart(const QHash<QString, QByteArray> &, const QString &stem);
void addReference(QHash<QString, QByteArray> &, const QString &owner, const QString &id, bool timeline, bool cache);
bool writeViews(QHash<QString, QByteArray> &, const PatchManifest &, const std::shared_ptr<const Ooxml::Package> &, QString *);
}
