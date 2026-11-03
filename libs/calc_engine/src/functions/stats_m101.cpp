// SPDX-License-Identifier: GPL-3.0-or-later
// M101 (D-117): the one registration entry point of the statistics added
// with that milestone (see stats_m101.h for the files behind it).

#include "stats_m101.h"

namespace QindaOffice::Calc {

void registerStatisticalM101Functions(QHash<QString, FunctionSpec> &registry)
{
    registerStatsDistributionFunctions(registry);
    registerStatsDiscreteFunctions(registry);
    registerStatsTestFunctions(registry);
    registerRegressionM101Functions(registry);
    registerForecastEtsFunctions(registry);
}

} // namespace QindaOffice::Calc
