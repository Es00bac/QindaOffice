// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The VBA lexer (M114, D-131): a module's text as logical lines of tokens.
// Line continuations (" _") are joined, comments (' and Rem) dropped,
// conditional compilation (#If / #ElseIf / #Else / #End If / #Const with
// VBA7, Win64, Win32, Win16, Mac, VBA6) applied, and the lines Office keeps
// for itself — a class or form header (VERSION … up to the first
// Attribute) and every Attribute line — left out. Each line remembers the
// source line it starts on, for error messages and the editor.

#include "vba_value.h"

#include <QList>
#include <QString>

namespace QindaOffice::Vba {

struct Token {
    enum class Type { Ident, Number, String, Date, Op };
    Type type = Type::Op;
    QString text;        // as written (an operator's text)
    QString key;         // identifiers: upper-case, without the type character
    Value value;         // literals
    QChar suffix;        // an identifier's type character (% & ! # @ $ ^), or null
    bool spaceBefore = false;
};

struct SourceLine {
    int number = 0;      // 1-based line of the module text where it starts
    QList<Token> tokens;
};

struct LexError {
    int line = 0;
    QString message;
};

// The module's logical lines; false with `*error` for a malformed literal
// or an unbalanced #If.
[[nodiscard]] bool lexModule(const QString &text, QList<SourceLine> *out, LexError *error);

// Syntax colouring for the editor: [start, length, kind] spans over the raw
// text (kind "keyword", "string", "comment", "number").
struct Highlight {
    int start = 0;
    int length = 0;
    QString kind;
};
[[nodiscard]] QList<Highlight> highlightModule(const QString &text);

// Whether `key` (upper-case) is a reserved word of the language.
[[nodiscard]] bool isKeyword(const QString &key);

} // namespace QindaOffice::Vba
