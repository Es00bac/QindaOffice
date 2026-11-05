// SPDX-License-Identifier: GPL-3.0-or-later
// The save side of the carry stage (xlsx_carry.h, M66, D-075): runs the
// phases of xlsx_carry_phases.h over the package the post-pass built.

#include "xlsx_carry.h"

#include "xlsx_carry_phases.h"
#include "xlsx_carry_chart_assets.h"
#include "xlsx_extlinks.h"
#include "xlsx_queries.h"

#include <QObject>

namespace QindaOffice::Calc::IO {
namespace {
bool writeNewChartSheets(QHash<QString, QByteArray> *parts, const PatchManifest &manifest, QString *error)
{
    bool needed = false;
    for (const auto &sheet : manifest.sheets) needed |= sheet.chartSheetNew && !sheet.chartSheetPartXml.isEmpty();
    if (!needed) return true;
    // Native chart sheets are authored by this stage even when the workbook
    // was created here and has no original package to carry from.
    const auto empty = Ooxml::Package::fromEntries(Ooxml::PackageWriter{}.entries(), error);
    if (!empty) return false;
    Carry::Context context(parts, manifest, empty);
    QList<Carry::ChartSheetSwap> swaps;
    if (!Carry::carryChartSheets(context, &swaps, error)) return false;
    return context.flush(error) && Carry::finishChartSheets(parts, swaps, error);
}
}

bool applyCarry(QHash<QString, QByteArray> *parts, const PatchManifest &manifest,
                const QList<QPair<QString, QString>> &tableSources, int *drawingPartCount, QString *error, const QList<QPair<QString, QString>> &chartSources)
{
    const auto needsChartSource = [&] {
        if (!chartSources.isEmpty()) return true;
        for (const auto &sheet : manifest.sheets) if (sheet.chartSheetNew && !sheet.chartSheetSourcePart.isEmpty()) return true;
        return false;
    };
    // M103 (D-119): the external links are written last, from the model,
    // whether or not a package was carried (a link typed here has none).
    if (manifest.source.carried.isEmpty()) {
        if (needsChartSource()) { if (error) *error = QObject::tr("The copied chart's original assets are unavailable."); return false; }
        return writeNewChartSheets(parts, manifest, error) && writeExternalLinks(parts, manifest, nullptr, error)
            && writeTextQueries(parts, manifest, nullptr, error);
    }
    QString loadError;
    const std::shared_ptr<const Ooxml::Package> source = Ooxml::Package::fromData(manifest.source.carried, &loadError);
    if (!source) {
        if (needsChartSource()) { if (error) *error = QObject::tr("The copied chart's original assets could not be read: %1").arg(loadError); return false; }
        // The copy rides undo and recovery; one that cannot be read carries
        // nothing, and the save says so rather than failing.
        if (manifest.warnings != nullptr) {
            manifest.warnings->append(QObject::tr("Parts kept from the original file could not be read back; "
                                                  "they were not saved (%1).")
                                          .arg(loadError));
        }
        return writeNewChartSheets(parts, manifest, error) && writeExternalLinks(parts, manifest, nullptr, error)
            && writeTextQueries(parts, manifest, nullptr, error);
    }
    Carry::Context ctx(parts, manifest, source);
    for (const auto &[destination, origin] : chartSources)
        if (!Carry::carryChartAssets(ctx, destination, origin, false, error)) return false;
    Carry::CarryState state;
    for (const auto &cache : manifest.selectorCaches) state.keptSlicerCaches.insert(cache.spec.name);
    state.keptCacheParts.unite(manifest.untouchedCacheParts);
    for (const auto &[written, from] : tableSources) {
        if (!from.isEmpty() && source->contains(from)) {
            state.sourceToDestTable.insert(from, written);
        }
    }
    Carry::carryPivotTables(ctx, state);
    Carry::carryWorkbookParts(ctx, state);
    if (!Carry::carryPictureProperties(ctx, error) || !Carry::carryChartFrameProperties(ctx, error)) return false;
    if (!Carry::carrySheets(ctx, state, drawingPartCount, error)) {
        return false;
    }
    QList<Carry::ChartSheetSwap> chartSheets;
    if (!Carry::carryChartSheets(ctx, &chartSheets, error)) return false;
    // The chart sheets' workbook relationships are re-pointed only once
    // flush has written every relationship part it owns (M69).
    return ctx.flush(error) && Carry::finishChartSheets(parts, chartSheets, error)
        && writeExternalLinks(parts, manifest, source.get(), error) && writeTextQueries(parts, manifest, source.get(), error);
}

} // namespace QindaOffice::Calc::IO
