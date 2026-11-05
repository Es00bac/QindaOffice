// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "xlsx_print_assets.h"
#include <functional>
namespace QindaOffice::Apps::QindaCalc {
// One bounded cache per grid, GUI-thread owned. Header/footer pictures depend
// on their immutable package owner and worksheet source part; cell edits,
// scrolling, zoom and a sheet rename must not unzip that package every frame.
// The loader seam also lets a headless test count actual archive reads.
class HeaderAssetsCache {
public:
    using Reader = std::function<Calc::IO::LegacyPrintAssets(const Calc::Workbook &, qint32)>;
    explicit HeaderAssetsCache(Reader read = Calc::IO::legacyPrintAssets) : m_read(std::move(read)) {}
    const Calc::IO::LegacyPrintAssets &get(const Calc::Workbook &book, qint32 sheet)
    {
        const QString part = sheet >= 0 && sheet < book.sheetCount() ? book.sheetAt(sheet).source().part : QString();
        // Adopt an equal new buffer too: subsequent frames then use its
        // shared-byte identity instead of repeatedly comparing a large ZIP.
        if (m_package.constData() != book.source.carried.constData() || m_package.size() != book.source.carried.size()) {
            if (m_package != book.source.carried) m_valid = false;
            m_package = book.source.carried;
        }
        if (!m_valid || part != m_part) {
            m_part = part;
            m_assets = part.isEmpty() || m_package.isEmpty() ? Calc::IO::LegacyPrintAssets{} : m_read(book, sheet);
            m_assets.notes.clear(); // notes depend on row edits; this cache is pictures only
            m_valid = true;
        }
        return m_assets;
    }
private:
    Reader m_read;
    QByteArray m_package;
    QString m_part;
    Calc::IO::LegacyPrintAssets m_assets;
    bool m_valid = false;
};
}
