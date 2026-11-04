// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The VBA library (M114, D-131): the functions and constants of VBA's own
// modules (Strings, Math, Conversion, DateTime, Information, Interaction)
// that Excel macros use, by upper-case name. Registration is split by
// area: vba_lib_text.cpp, vba_lib_math.cpp, vba_lib_date.cpp,
// vba_lib_format.cpp, vba_lib_info.cpp. What QindaCalc refuses (Shell,
// file functions, CreateObject of anything but Scripting.Dictionary, …)
// is registered too and raises a clear error, so a macro fails where it
// asks for it and says why.

#include "vba_object.h"

#include <QHash>

namespace QindaOffice::Vba {

using BuiltinFn = std::function<Value(Interpreter &vm, const Args &args)>;

struct Builtin {
    BuiltinFn fn;
    int minArgs = 0;
    int maxArgs = 0;
};

[[nodiscard]] const QHash<QString, Builtin> &builtins();
// vbCrLf, vbYesNo, vbRed, … by upper-case name.
[[nodiscard]] bool builtinConstant(const QString &key, Value *out);

// Registration, one per area.
void registerTextBuiltins(QHash<QString, Builtin> &table);
void registerMathBuiltins(QHash<QString, Builtin> &table);
void registerDateBuiltins(QHash<QString, Builtin> &table);
void registerFormatBuiltins(QHash<QString, Builtin> &table);
void registerInfoBuiltins(QHash<QString, Builtin> &table);

// Format(value, format) — VBA's named and user-defined formats.
[[nodiscard]] QString formatValue(const Value &value, const QString &format);

// Raises the error QindaCalc gives for a VBA feature it does not offer.
[[noreturn]] void refuse(const QString &what);

} // namespace QindaOffice::Vba
