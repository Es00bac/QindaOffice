// SPDX-License-Identifier: GPL-3.0-or-later
// M101 (D-117): FORECAST.ETS, FORECAST.ETS.CONFINT, FORECAST.ETS.SEASONALITY
// and FORECAST.ETS.STAT over the model in forecast_ets.h.
//
// Rules from Microsoft's help: seasonality 1 detects the season length, 0
// means none, a positive whole number fixes it, anything else (or more than
// 8760) is #NUM!; data_completion 1 fills missing points by interpolation and
// 0 by zeros; aggregation 1..7 is AVERAGE, COUNT, COUNTA, MAX, MEDIAN, MIN,
// SUM; the timeline needs a constant step (#NUM! otherwise), values and
// timeline the same size (#N/A otherwise); a target date before the end of
// the timeline is #NUM!; confidence_level lies strictly between 0 and 1.

#include "forecast_ets.h"
#include "stats_args.h"
#include "stats_m101.h"

#include <memory>

namespace QindaOffice::Calc {

namespace {

using namespace Stats;

constexpr double kMaxSeasonality = 8760.0;

QByteArray keyOf(const QVector<double> &values, int period)
{
    QByteArray key(reinterpret_cast<const char *>(values.constData()), qsizetype(values.size() * sizeof(double)));
    key.append(reinterpret_cast<const char *>(&period), sizeof(period));
    return key;
}

// Series longer than this are fitted every time instead of cached: the key
// is a copy of the data, and eight of them should stay small.
constexpr qsizetype kMaxCachedValues = 50000;

// Fitting costs hundreds of passes over the data, and a column of forecasts
// asks for the same fit once per cell: the last few fits are kept per thread.
std::shared_ptr<const EtsModel> modelFor(const QVector<double> &values, int period)
{
    if (values.size() > kMaxCachedValues) {
        return std::make_shared<const EtsModel>(fitEtsModel(values, period));
    }
    struct Entry {
        QByteArray key;
        std::shared_ptr<const EtsModel> model;
    };
    thread_local QVector<Entry> cache;
    const QByteArray key = keyOf(values, period);
    for (const Entry &entry : std::as_const(cache)) {
        if (entry.key == key) {
            return entry.model;
        }
    }
    auto model = std::make_shared<const EtsModel>(fitEtsModel(values, period));
    if (cache.size() >= 8) {
        cache.removeFirst();
    }
    cache.append({key, model});
    return model;
}

int detectedSeasonality(const QVector<double> &values)
{
    if (values.size() > kMaxCachedValues) {
        return detectSeasonality(values);
    }
    struct Entry {
        QByteArray key;
        int period = 1;
    };
    thread_local QVector<Entry> cache;
    const QByteArray key = keyOf(values, 0);
    for (const Entry &entry : std::as_const(cache)) {
        if (entry.key == key) {
            return entry.period;
        }
    }
    const int period = detectSeasonality(values);
    if (cache.size() >= 8) {
        cache.removeFirst();
    }
    cache.append({key, period});
    return period;
}

struct Resolved {
    EtsSeries series;
    std::shared_ptr<const EtsModel> model;
    int detected = 1; // the season length found in the data (1 = none)
};

bool wholeNumber(double v)
{
    return std::isfinite(v) && v == std::trunc(v);
}

// Reads the series and fits the model with the options as given; `fit` false
// stops after reading and detecting the season length (FORECAST.ETS.SEASONALITY).
Value resolve(const EvalContext &ctx, const Arg &values, const Arg &timeline, double seasonality, double completion,
              double aggregation, bool fit, Resolved *out)
{
    if (!wholeNumber(seasonality) || seasonality < 0.0 || seasonality > kMaxSeasonality || !wholeNumber(completion)
        || !wholeNumber(aggregation)) {
        return Err::Num;
    }
    if (const Value err = readEtsSeries(ctx, values, timeline, int(completion), int(aggregation), &out->series);
        isErr(err)) {
        return err;
    }
    if (!fit || seasonality == 1.0) {
        out->detected = detectedSeasonality(out->series.values);
    }
    if (!fit) {
        return {};
    }
    int period = 0;
    if (seasonality == 1.0) {
        period = out->detected > 1 ? out->detected : 0;
    } else if (seasonality >= 2.0) {
        period = int(seasonality);
    }
    if (period >= 2 && out->series.values.size() < 2 * period) {
        return Err::Num; // fewer than two seasons: no seasonal starting state
    }
    out->model = modelFor(out->series.values, period);
    return {};
}

// Steps beyond the last value for a target time stamp; #NUM! before it.
Value stepsAhead(const EtsSeries &series, double target, double *ahead)
{
    double position = 0.0;
    if (!series.positionOf(target, &position)) {
        return Err::Num;
    }
    const double last = double(series.values.size() - 1);
    if (position < last - 1e-9) {
        return Err::Num;
    }
    *ahead = std::max(0.0, position - last);
    return {};
}

} // namespace

void registerForecastEtsFunctions(QHash<QString, FunctionSpec> &r)
{
    add(r, "FORECAST.ETS", 3, 6, [](EvalContext &ctx, ArgReader &a) -> Arg {
        const double target = a.number(0);
        const double seasonality = a.numberOr(3, 1.0);
        const double completion = a.numberOr(4, 1.0);
        const double aggregation = a.numberOr(5, 1.0);
        if (a.failed()) {
            return a.error();
        }
        Resolved resolved;
        if (const Value err = resolve(ctx, a.arg(1), a.arg(2), seasonality, completion, aggregation, true, &resolved);
            isErr(err)) {
            return err;
        }
        double ahead = 0.0;
        if (const Value err = stepsAhead(resolved.series, target, &ahead); isErr(err)) {
            return err;
        }
        return finiteOrNum(resolved.model->forecast(ahead));
    }, 6);
    add(r, "FORECAST.ETS.CONFINT", 3, 7, [](EvalContext &ctx, ArgReader &a) -> Arg {
        const double target = a.number(0);
        const double confidence = a.numberOr(3, 0.95);
        const double seasonality = a.numberOr(4, 1.0);
        const double completion = a.numberOr(5, 1.0);
        const double aggregation = a.numberOr(6, 1.0);
        if (a.failed()) {
            return a.error();
        }
        if (!(confidence > 0.0 && confidence < 1.0)) {
            return Err::Num;
        }
        Resolved resolved;
        if (const Value err = resolve(ctx, a.arg(1), a.arg(2), seasonality, completion, aggregation, true, &resolved);
            isErr(err)) {
            return err;
        }
        double ahead = 0.0;
        if (const Value err = stepsAhead(resolved.series, target, &ahead); isErr(err)) {
            return err;
        }
        return finiteOrNum(resolved.model->interval(ahead, confidence));
    }, 6);
    add(r, "FORECAST.ETS.SEASONALITY", 2, 4, [](EvalContext &ctx, ArgReader &a) -> Arg {
        const double completion = a.numberOr(2, 1.0);
        const double aggregation = a.numberOr(3, 1.0);
        if (a.failed()) {
            return a.error();
        }
        Resolved resolved;
        if (const Value err = resolve(ctx, a.arg(0), a.arg(1), 1.0, completion, aggregation, false, &resolved);
            isErr(err)) {
            return err;
        }
        return double(resolved.detected);
    }, 3);
    add(r, "FORECAST.ETS.STAT", 3, 6, [](EvalContext &ctx, ArgReader &a) -> Arg {
        const double kind = a.number(2);
        const double seasonality = a.numberOr(3, 1.0);
        const double completion = a.numberOr(4, 1.0);
        const double aggregation = a.numberOr(5, 1.0);
        if (a.failed()) {
            return a.error();
        }
        if (!wholeNumber(kind) || kind < 1.0 || kind > 8.0) {
            return Err::Num;
        }
        Resolved resolved;
        if (const Value err = resolve(ctx, a.arg(0), a.arg(1), seasonality, completion, aggregation, true, &resolved);
            isErr(err)) {
            return err;
        }
        const EtsModel &m = *resolved.model;
        switch (int(kind)) {
        case 1: return m.alpha;
        case 2: return m.beta;
        case 3: return m.gamma;
        case 4: return finiteOrNum(m.mase);
        case 5: return m.smape;
        case 6: return m.mae;
        case 7: return m.rmse;
        default: return resolved.series.step;
        }
    }, 3);
}

} // namespace QindaOffice::Calc
