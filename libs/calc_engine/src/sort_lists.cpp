// SPDX-License-Identifier: GPL-3.0-or-later
// The ordered lists of Sort ▸ Order ▸ Custom List… (sort_range.h, M108, D-125).

#include "custom_lists.h"
#include "sort_range.h"

namespace QindaOffice::Calc {

QList<QStringList> sortOrderLists()
{
    return CustomLists::builtinLists();
}

} // namespace QindaOffice::Calc
