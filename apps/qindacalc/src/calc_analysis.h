// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Data ▸ Forecast ▸ Forecast Sheet and Data ▸ Analysis ▸ Data Analysis in
// QindaCalc (M108, D-125): the two dialogs' models over calc_engine's
// forecast_sheet.h and toolpak.h.
//
// Forecast Sheet: the state the dialog opens on (the two ranges read from the
// selection, the default Forecast End, the season length the data suggest),
// the preview chart's numbers (a scratch workbook runs the real code, so
// preview and result agree), and Create — the new sheet, its table and its
// chart as ONE undo step "Forecast Sheet".
//
// Data Analysis: the tool list and, per tool, the fields Excel's dialog shows
// as descriptors the generic parameter dialog renders; Run reads the answers
// into ToolPak::Params, runs the tool and writes its static tables at the
// output range or on a new worksheet, ONE undo step named for the tool.
//
// AGENT-CONTRACT: nothing here reads a file or the network. The ToolPak
// writes numbers and labels, never formulas (as Excel's does); only Forecast
// Sheet writes formulas (FORECAST.ETS …), over the history on its own sheet.

#include <QObject>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

namespace QindaOffice::Quick {
class ActionModel;
class MenuTree;
}

namespace QindaOffice::Apps::QindaCalc {

class CalcHost;

class CalcAnalysis final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by CalcHost.")
public:
    explicit CalcAnalysis(CalcHost *host);

    void createActions(Quick::ActionModel *model);
    void insertMenus(Quick::MenuTree *tree);
    void sync(Quick::ActionModel *model, bool worksheet);

    // ---- Forecast Sheet (calc_analysis_forecast.cpp) ----
    // {ok, error, timeline, values (range texts), dates, last, lastText, end,
    //  endText, step, monthly, points, seasonality}. `ok` false: the selection
    // does not hold a timeline and values; `error` says why and the dialog
    // still opens so the ranges can be typed.
    Q_INVOKABLE QVariantMap forecastState() const;
    // The same fields for ranges the user typed.
    Q_INVOKABLE QVariantMap forecastDefaults(const QString &timeline, const QString &values) const;
    // {error, at: [], history: [], forecast: [], lower: [], upper: [], forecastRows}
    // — null entries where a series has no point.
    Q_INVOKABLE QVariantMap forecastPreview(const QVariantMap &options) const;
    // Create: "" when the sheet was made, else what is wrong.
    Q_INVOKABLE QString createForecast(const QVariantMap &options);
    // A Forecast End / Start as typed (a date or a number) to its serial, NaN
    // when it is neither; and back to the text the field shows.
    Q_INVOKABLE double timeFromText(const QString &text) const;
    Q_INVOKABLE QString timeToText(double serial, bool dates) const;

    // ---- Data Analysis (calc_analysis_tools.cpp, calc_analysis_fields.cpp) ----
    Q_INVOKABLE QStringList toolNames() const;
    // The dialog of `tool` as descriptors: [{key, kind: section | range |
    // check | number | text | choice, label, value, choices, refresh, hint}].
    // `values` are the answers so far (a field the user has not touched has
    // its default); fields that depend on an answer (a distribution's
    // parameters) are chosen by it.
    Q_INVOKABLE QVariantList toolFields(int tool, const QVariantMap &values) const;
    // Run: "" when the output was written, else Excel's message.
    Q_INVOKABLE QString runTool(int tool, const QVariantMap &values);

signals:
    void forecastRequested();
    void dataAnalysisRequested();

private:
    CalcHost *m_host;
};

} // namespace QindaOffice::Apps::QindaCalc
