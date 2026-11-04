// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "excel_state.h"
namespace QindaOffice::CalcVba {
// Internal live object handle, never a collection index or title. The sheet
// identity relocates it after Undo; deleting/recreating a title cannot retarget
// an existing object. Every access revalidates the range's unique identity.
struct EditRangeTarget {
    std::shared_ptr<SessionState> state;
    QUuid sheetIdentity;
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
[[nodiscard]] bool isSheetProtectionMember(const QString &);
[[nodiscard]] std::optional<Value> invokeSheetProtection(SessionState &, const Calc::Sheet *, Vba::Interpreter &, const QString &, const Args &);
[[nodiscard]] Value changeWorkbookProtection(SessionState &, Vba::Interpreter &, const QString &, const Args &);
} // namespace QindaOffice::CalcVba
