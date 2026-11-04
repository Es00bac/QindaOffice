// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "excel_state.h"
namespace QindaOffice::CalcVba {
// Internal live object handle, never a collection index or title. The sheet
// code name relocates it after Undo; deleting/recreating a title cannot retarget
// an existing object. Every access revalidates the range's unique identity.
struct EditRangeTarget {
    std::shared_ptr<SessionState> state;
    const Calc::Sheet *originalSheet = nullptr;
    QString codeName;
    QUuid identity;
    EditRangeTarget(std::shared_ptr<SessionState>, const Calc::Sheet *, const QUuid & = {});
    [[nodiscard]] Calc::Sheet &sheet() const;
    [[nodiscard]] int index() const;
    [[nodiscard]] Calc::ProtectedRange definition() const;
    void replace(const Calc::ProtectedRange &) const;
    void remove() const;
    void beforeChange() const;
};
[[nodiscard]] std::shared_ptr<Object> protectionObject(std::shared_ptr<SessionState>, const Calc::Sheet *);
[[nodiscard]] std::shared_ptr<Object> editRangeObject(const EditRangeTarget &);
[[nodiscard]] std::shared_ptr<Object> userAccessListObject(const EditRangeTarget &);
} // namespace QindaOffice::CalcVba
