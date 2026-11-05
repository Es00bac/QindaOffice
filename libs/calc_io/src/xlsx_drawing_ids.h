// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "xlsx_manifest.h"
#include "ooxml_package.h"
namespace QindaOffice::Calc::IO {
// Reserve source IDs before generating any objects. Preserving same-owner
// IDs keeps connector endpoints and carried extension references intact.
class DrawingIds {
public:
    explicit DrawingIds(const PatchManifest &);
    quint32 take(const QString &sheetPart, const QByteArray &writtenDrawing,
                 const QString &sourceSheet = {}, qint32 sourceObject = -1, qint64 zOrder = -1);
    quint32 connection(const QString &sheetPart, const QString &sourceSheet, quint32 sourceId) const;
    void restoreOrder(QHash<QString, QByteArray> *parts, const PatchManifest &) const;
private:
    struct SheetIds {
        QSet<quint32> reserved, assigned;
        QHash<qint32, quint32> original;
        QString source;
        QHash<QPair<QString, quint32>, quint32> mapped;
        QHash<quint32, qint64> writtenOrder;
        quint32 next = 1;
    };
    QHash<QString, SheetIds> m_sheets;
    QHash<QString, QHash<qint32, quint32>> m_original;
};
}
