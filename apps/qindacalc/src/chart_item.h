// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The chart surface of the dialogs and of a chart sheet (D-036, M105 D-122):
// a QQuickPaintedItem that draws a chart through office_chart's painter —
// the one the grid uses for charts on a sheet. It shows either a chart of
// the workbook (`chartIndex`, live: it repaints when the host says the
// charts changed) or a preview of what Insert Chart would make (`preview`:
// kind, data range, title, headers), which is how the dialog shows every kind
// with the user's own data. QtCharts' ChartView is no option (D-036: its
// title machinery needs a QApplication); this needs nothing but Gui/Quick.

#include <QQuickPaintedItem>

#include "chart_model.h"

#include <QPointer>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

namespace QindaOffice::Apps::QindaCalc {

class CalcHost;

class ChartItem : public QQuickPaintedItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QindaOffice::Apps::QindaCalc::CalcHost *host READ host WRITE setHost NOTIFY hostChanged)
    // The workbook chart shown (live); -1: the preview below.
    Q_PROPERTY(int chartIndex READ chartIndex WRITE setChartIndex NOTIFY chartIndexChanged)
    // {kindId, rangeText, title, headerRow, headerColumn, seriesInColumns}.
    Q_PROPERTY(QVariantMap preview READ preview WRITE setPreview NOTIFY previewChanged)
    // Text keeps the size it has at 100 % (a chart sheet) instead of growing
    // with the item (a dialog's preview keeps the proportions of 480×288).
    Q_PROPERTY(bool fixedScale READ fixedScale WRITE setFixedScale NOTIFY fixedScaleChanged)
public:
    explicit ChartItem(QQuickItem *parent = nullptr);

    [[nodiscard]] CalcHost *host() const { return m_host; }
    void setHost(CalcHost *host);
    [[nodiscard]] int chartIndex() const { return m_index; }
    void setChartIndex(int index);
    [[nodiscard]] QVariantMap preview() const { return m_preview; }
    void setPreview(const QVariantMap &preview);
    [[nodiscard]] bool fixedScale() const { return m_fixedScale; }
    void setFixedScale(bool fixed);

    void paint(QPainter *painter) override;

signals:
    void hostChanged();
    void chartIndexChanged();
    void previewChanged();
    void fixedScaleChanged();

private:
    void refresh();

    QPointer<CalcHost> m_host;
    int m_index = -1;
    QVariantMap m_preview;
    bool m_fixedScale = false;
    QindaOffice::Chart::Model m_model;
};

} // namespace QindaOffice::Apps::QindaCalc
