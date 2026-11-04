// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The VBA parser (M114, D-131): a module's text (vba_lexer.h) into its
// declarations and procedures (vba_ast.h). Recursive descent over logical
// lines; ':' separates statements; single-line and block If; labels and
// line numbers at the start of a line.
//
// What VBA has and QindaCalc refuses is parsed, so the module still loads:
// Declare becomes a procedure that raises a clear error when called; file
// statements (Open, Close, Print #, Kill, …), GoSub, SendKeys, Implements
// and events become "Refused" statements with the same kind of error. A
// module that does not parse is a compile error at its line.

#include "vba_ast.h"

namespace QindaOffice::Vba {

struct CompileError {
    QString module;
    int line = 0;
    QString message;
};

// Parses `text` as module `name` of `kind`; false with `*error` (line and
// message) when it does not compile.
[[nodiscard]] bool parseModule(const QString &name, ModuleAst::Kind kind, const QString &text, ModuleAst *out,
                               CompileError *error);

} // namespace QindaOffice::Vba
