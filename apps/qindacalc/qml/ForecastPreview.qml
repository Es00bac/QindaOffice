// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk

// The preview in Data ▸ Forecast Sheet (M108, D-125): the history, the
// forecast and — when asked for — the confidence band, as a line or as
// columns, drawn from the numbers the real sheet would hold
// (CalcAnalysis::forecastPreview). Every colour is a Tk.Theme role.
Canvas {
    id: canvas

    // {at: [], history: [], forecast: [], lower: [], upper: []}; null entries are gaps.
    property var series: ({})
    property bool columns: false

    objectName: "forecastPreview"
    implicitHeight: Tk.Theme.size.row * 6
    onSeriesChanged: requestPaint()
    onColumnsChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    Connections {
        target: Tk.Theme
        function onChanged() { canvas.requestPaint() }
    }

    function present(v) { return v !== null && v !== undefined && !isNaN(v) }

    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        const at = canvas.series.at || []
        if (at.length === 0) return
        const pad = 10
        const w = canvas.width - 2 * pad
        const h = canvas.height - 2 * pad
        let lo = Infinity, hi = -Infinity
        for (const key of ["history", "forecast", "lower", "upper"]) {
            for (const v of (canvas.series[key] || [])) {
                if (canvas.present(v)) { lo = Math.min(lo, v); hi = Math.max(hi, v) }
            }
        }
        if (!isFinite(lo)) return
        if (hi === lo) { hi += 1; lo -= 1 }
        if (canvas.columns) lo = Math.min(lo, 0)
        const x0 = at[0], x1 = at[at.length - 1]
        const px = function(i) { return pad + (at.length === 1 ? w / 2 : (at[i] - x0) / (x1 - x0) * w) }
        const py = function(v) { return pad + h - (v - lo) / (hi - lo) * h }
        // Baseline and light guides.
        ctx.lineWidth = 1
        ctx.strokeStyle = Tk.Theme.color.divider
        for (let g = 0; g <= 3; ++g) {
            const y = pad + h * g / 3
            ctx.beginPath(); ctx.moveTo(pad, y); ctx.lineTo(pad + w, y); ctx.stroke()
        }
        const lower = canvas.series.lower || [], upper = canvas.series.upper || []
        // The band, over the stretch that has bounds.
        ctx.fillStyle = Tk.Theme.color.accentSubtle
        let open = []
        for (let i = 0; i < at.length; ++i) {
            if (canvas.present(lower[i]) && canvas.present(upper[i])) open.push(i)
        }
        if (open.length > 1 && !canvas.columns) {
            ctx.beginPath()
            ctx.moveTo(px(open[0]), py(upper[open[0]]))
            for (const i of open) ctx.lineTo(px(i), py(upper[i]))
            for (let k = open.length - 1; k >= 0; --k) ctx.lineTo(px(open[k]), py(lower[open[k]]))
            ctx.closePath(); ctx.fill()
        }
        const history = canvas.series.history || [], forecast = canvas.series.forecast || []
        if (canvas.columns) {
            const bar = Math.max(2, Math.min(18, w / at.length * 0.6))
            const base = py(Math.max(lo, 0))
            for (let i = 0; i < at.length; ++i) {
                const v = canvas.present(history[i]) ? history[i] : forecast[i]
                if (!canvas.present(v)) continue
                ctx.fillStyle = canvas.present(history[i]) ? Tk.Theme.color.text : Tk.Theme.color.accent
                ctx.fillRect(px(i) - bar / 2, Math.min(py(v), base), bar, Math.abs(base - py(v)))
            }
            return
        }
        const line = function(series, color, dash) {
            ctx.strokeStyle = color
            ctx.lineWidth = 2
            ctx.setLineDash(dash)
            ctx.beginPath()
            let started = false
            for (let i = 0; i < at.length; ++i) {
                if (!canvas.present(series[i])) { started = false; continue }
                if (started) ctx.lineTo(px(i), py(series[i])); else { ctx.moveTo(px(i), py(series[i])); started = true }
            }
            ctx.stroke()
        }
        line(history, Tk.Theme.color.text, [])
        line(forecast, Tk.Theme.color.accent, [5, 3])
    }
}
