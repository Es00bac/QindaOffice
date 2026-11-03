// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// M101 (D-117): the statistical worksheet functions QindaCalc lacked. Each
// file registers its own group; registerStatisticalM101Functions
// (functions.h) calls them in this order. The groups:
//   stats_dist_m101.cpp      continuous distributions and their inverses
//                            (BETA, CHISQ, F, GAMMA, LOGNORM, T, WEIBULL, GAUSS, PHI)
//   stats_discrete_m101.cpp  BINOM.DIST.RANGE, BINOM.INV, HYPGEOM.DIST, NEGBINOM.DIST
//   stats_tests_m101.cpp     the tests (CHISQ/F/T/Z.TEST, PROB, CONFIDENCE.T),
//                            STEYX, MODE.MULT, STDEVPA, VARPA
//   regression_m101.cpp      LINEST, LOGEST, TREND, GROWTH
//   forecast_ets.cpp         FORECAST.ETS and its three companions
// and the pre-2010 spellings of all of them, each beside its modern form.

#include "functions.h"

namespace QindaOffice::Calc {

void registerStatsDistributionFunctions(QHash<QString, FunctionSpec> &registry);
void registerStatsDiscreteFunctions(QHash<QString, FunctionSpec> &registry);
void registerStatsTestFunctions(QHash<QString, FunctionSpec> &registry);
void registerRegressionM101Functions(QHash<QString, FunctionSpec> &registry);
void registerForecastEtsFunctions(QHash<QString, FunctionSpec> &registry);

} // namespace QindaOffice::Calc
