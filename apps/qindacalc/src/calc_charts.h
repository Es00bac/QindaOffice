// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Charts in QindaCalc (M105, D-122): the commands of Excel's contextual Chart
// Design and Format tabs and the dialogs behind them. Every command changes
// the DrawingML tree of the chart in play through office_chart's edit
// operations (chart_doc.h) and SpreadsheetDocument::editChart, so each is one
// undo step and an edited chart is still the chart Excel wrote.
//
//   * Add Chart Element (Axes, Axis Titles, Chart Title, Data Labels, Data
//     Table, Error Bars, Gridlines, Legend, Lines, Trendline, Up/Down Bars),
//     Quick Layout, Change Colors, Chart Styles, Switch Row/Column, Select
//     Data, Change Chart Type, Move Chart, Format Selection, Delete;
//   * Insert ▸ Chart (every kind of chart_catalog.h) and the Format pane's
//     state for the element Current Selection names.
//
// AGENT-CONTRACT: the chart in play is `current()` — the one selected on the
// worksheet, or the one a chart sheet shows. Series commands act on the
// series the Current Selection names, else on every series (Excel's rule).
// Menu entries, ribbon buttons and the panel export are views of the same
// ActionEntries (AGENTS.md rules 4 and 5); this class owns the commands.

#include "chart_doc.h"
#include "chart_spec.h"

#include <QObject>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <functional>

namespace QindaOffice::Quick {
class ActionModel;
class MenuTree;
}

namespace QindaOffice::Apps::QindaCalc {

class CalcHost;

class CalcCharts final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by CalcHost.")
    // The workbook's index of the chart the commands act on, -1 for none.
    Q_PROPERTY(int current READ current NOTIFY currentChanged)
    // Current Selection: [{id, label}] — the chart's elements — and the one on.
    Q_PROPERTY(QVariantList elements READ elements NOTIFY currentChanged)
    Q_PROPERTY(QString element READ element NOTIFY elementChanged)
    // {widthPx, heightPx} of the chart in play (the Format tab's Size group).
    Q_PROPERTY(QVariantMap geometry READ geometry NOTIFY geometryChanged)
public:
    explicit CalcCharts(CalcHost *host);

    void createActions(Quick::ActionModel *model);
    void insertMenus(Quick::MenuTree *tree);
    // Enabled and checked states for the chart in play; true when there is
    // one (the "chart" ribbon context).
    bool sync(Quick::ActionModel *model);

    [[nodiscard]] int current() const;
    [[nodiscard]] QVariantList elements() const { return m_elements; }
    [[nodiscard]] QString element() const { return m_element; }
    Q_INVOKABLE void selectElement(const QString &id);
    [[nodiscard]] QVariantMap geometry() const { return m_geometry; }
    // Resizes the chart in play (one undo step; it keeps its corner).
    Q_INVOKABLE void setSize(int widthPx, int heightPx);
    Q_INVOKABLE void setPlacement(const QVariantMap &options);

    // ---- Insert Chart (calc_charts_dialogs.cpp) ----
    // [{id, label, kinds: [{id, label, icon}]}], in the dialog's order.
    Q_INVOKABLE QVariantList families() const;
    Q_INVOKABLE QVariantList recommended(const QString &range) const;
    // {range, kindId}: the selection (or the data around the cursor).
    Q_INVOKABLE QVariantMap insertState() const;
    // {headerRow, headerColumn, seriesInColumns} Excel would pick for it.
    Q_INVOKABLE QVariantMap guessLayout(const QString &range, const QString &kindId) const;
    // {kindId, range, title, headerRow, headerColumn, seriesInColumns}: the
    // answer is "" or why not.
    // Why `request` cannot make a chart ("" when it can): the dialog's OK waits for it.
    Q_INVOKABLE QString insertProblem(const QVariantMap &request) const;
    Q_INVOKABLE QString insertChart(const QVariantMap &request);

    // ---- Select Data ----
    // {series: [{index, name, nameFormula, categoryFormula, valueFormula,
    // xFormula, sizeFormula}], range, xy, visibleOnly, blanks}.
    Q_INVOKABLE QVariantMap selectDataState() const;
    Q_INVOKABLE QString selectDataProblem(const QVariantMap &state) const { return selectDataProblem(state, nullptr); }
    Q_INVOKABLE QString applySelectData(const QVariantMap &state);
    // The series a data range gives (the dialog's "Chart data range").
    Q_INVOKABLE QVariantList seriesForRange(const QString &range, bool seriesInColumns) const;

    // ---- Change Chart Type ----
    // {kindId, series: [{index, name, kindId, secondary}]}; `kindId` is "" for
    // a combination.
    Q_INVOKABLE QVariantMap changeTypeState() const;
    // `perSeries` (Combo): [{index, kindId, secondary}], else every series
    // becomes `kindId`.
    Q_INVOKABLE QString applyChangeType(const QString &kindId, const QVariantList &perSeries);

    // ---- Move Chart ----
    // {onChartSheet, sheet, sheets, suggested}.
    Q_INVOKABLE QVariantMap moveState() const;
    Q_INVOKABLE QString moveChart(bool newChartSheet, const QString &name, int targetSheet);
    // Why `name` cannot name a new chart sheet ("" when it can).
    Q_INVOKABLE QString sheetProblem(const QString &name) const;

    // ---- the Format pane (calc_charts_format.cpp) ----
    Q_INVOKABLE QVariantMap formatState(const QString &element) const;
    // `changes`: the keys formatState names, the ones that changed; one undo step.
    Q_INVOKABLE QString applyFormat(const QString &element, const QVariantMap &changes);
    // {title, kindLabel, hasSecondary}: what the dialogs head themselves with.
    Q_INVOKABLE QVariantMap info() const;

signals:
    void currentChanged();
    void elementChanged();
    void geometryChanged();
    // The chart changed under the pane (an edit, an undo): read formatState again.
    void formatChanged();
    void selectDataRequested();
    void changeTypeRequested();
    void moveRequested();
    // Format Selection and every "More … Options": the pane opens on `element`.
    void formatRequested(const QString &element);

private:
    friend class CalcChartFormat;
    using Edit = std::function<bool(QindaOffice::Chart::Doc &)>;
    // Runs `edit` on the chart in play as one undo step; refreshes the views.
    bool change(const Edit &edit, const QString &undoText);
    [[nodiscard]] QindaOffice::Chart::Model currentModel() const;
    // The series the commands target: the Current Selection's, else -1 (all).
    [[nodiscard]] int targetSeries() const;
    [[nodiscard]] QindaOffice::Calc::ChartSpec buildInsert(const QVariantMap &request, QString *problem) const;
    [[nodiscard]] QString selectDataProblem(const QVariantMap &state, QList<QindaOffice::Chart::SeriesRef> *out) const;
    void createElementActions(Quick::ActionModel *model);
    void createGalleryActions(Quick::ActionModel *model);
    void syncElements(Quick::ActionModel *model, const QindaOffice::Chart::Model &chart);
    [[nodiscard]] QVariantList buildElements(const QindaOffice::Chart::Model &chart) const;
    void switchRowColumn();
    void addLabels(const QString &position);
    void addTrendline(const QString &type);
    void addErrorBars(const QString &valueType);

    CalcHost *m_host;
    QString m_element = QStringLiteral("chartArea");
    QVariantList m_elements; // what Current Selection lists, kept up to date by sync()
    QVariantMap m_geometry;
    int m_current = -1;
};

} // namespace QindaOffice::Apps::QindaCalc
