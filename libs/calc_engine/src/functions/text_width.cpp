// SPDX-License-Identifier: GPL-3.0-or-later
// ASC, DBCS and JIS: the full-width / half-width conversions (M102, D-118).
//
// AGENT-NOTE: the katakana tables are not typed in. A half-width character
// (U+FF61..U+FFDC) has a Unicode compatibility mapping to its full-width
// form, which QString::normalized(NFKC) knows; toFullWidth applies it (so
// ｶ + ﾞ composes to ガ), and toHalfWidth is the same table read backwards,
// built once. Only the half-width block goes through normalization — NFKC on
// arbitrary text would also unfold ligatures and superscripts, which ASC and
// JIS do not.

#include "text_m102.h"

#include <QHash>

namespace QindaOffice::Calc {

namespace {

constexpr char16_t kHalfwidthFirst = 0xFF61;
constexpr char16_t kHalfwidthLast = 0xFFDC;
constexpr char16_t kVoicedMark = 0xFF9E;     // ﾞ
constexpr char16_t kSemiVoicedMark = 0xFF9F; // ﾟ

// The full-width forms of the currency signs, in order U+FFE0..U+FFE6.
constexpr char16_t kSignHalf[] = {0x00A2, 0x00A3, 0x00AC, 0x00AF, 0x00A6, 0x00A5, 0x20A9};

bool inHalfwidthBlock(char16_t c)
{
    return c >= kHalfwidthFirst && c <= kHalfwidthLast;
}

QString normalized(char16_t c)
{
    return QString(QChar(c)).normalized(QString::NormalizationForm_KC);
}

// full-width form → its half-width character, from the compatibility table.
const QHash<char16_t, char16_t> &halfwidthOf()
{
    static const QHash<char16_t, char16_t> table = [] {
        QHash<char16_t, char16_t> t;
        for (char16_t h = kHalfwidthFirst; h <= kHalfwidthLast; ++h) {
            const QString full = normalized(h);
            if (full.size() == 1 && full.at(0).unicode() != h) {
                t.insert(full.at(0).unicode(), h);
            }
        }
        // The spacing voiced marks ゛゜ have no compatibility decomposition to
        // the half-width ones in this direction.
        t.insert(0x309B, kVoicedMark);
        t.insert(0x309C, kSemiVoicedMark);
        return t;
    }();
    return table;
}

} // namespace

QString toHalfWidth(const QString &text)
{
    const QHash<char16_t, char16_t> &table = halfwidthOf();
    QString out;
    out.reserve(text.size());
    for (const QChar qc : text) {
        const char16_t c = qc.unicode();
        if (c == 0x3000) {
            out.append(QLatin1Char(' '));
        } else if (c >= 0xFF01 && c <= 0xFF5E) {
            out.append(QChar(char16_t(c - 0xFEE0)));
        } else if (c >= 0xFFE0 && c <= 0xFFE6) {
            out.append(QChar(kSignHalf[c - 0xFFE0]));
        } else if (const auto hit = table.constFind(c); hit != table.constEnd()) {
            out.append(QChar(hit.value()));
        } else if (c >= 0x3000 && c <= 0x30FF) {
            // A voiced / semi-voiced katakana: base + mark (ガ → ｶ + ﾞ).
            const QString parts = QString(qc).normalized(QString::NormalizationForm_D);
            const auto base = parts.size() == 2 ? table.constFind(parts.at(0).unicode()) : table.constEnd();
            if (base != table.constEnd() && (parts.at(1).unicode() == 0x3099 || parts.at(1).unicode() == 0x309A)) {
                out.append(QChar(base.value()));
                out.append(QChar(parts.at(1).unicode() == 0x3099 ? kVoicedMark : kSemiVoicedMark));
            } else {
                out.append(qc);
            }
        } else {
            out.append(qc);
        }
    }
    return out;
}

QString toFullWidth(const QString &text)
{
    QString out;
    out.reserve(text.size());
    for (qsizetype i = 0; i < text.size(); ++i) {
        const char16_t c = text.at(i).unicode();
        if (c == 0x20) {
            out.append(QChar(char16_t(0x3000)));
        } else if (c >= 0x21 && c <= 0x7E) {
            out.append(QChar(char16_t(c + 0xFEE0)));
        } else if (c == 0x20A9 || c == 0x00A2 || c == 0x00A3 || c == 0x00AC || c == 0x00AF || c == 0x00A6 || c == 0x00A5) {
            for (qsizetype k = 0; k < 7; ++k) {
                if (kSignHalf[k] == c) {
                    out.append(QChar(char16_t(0xFFE0 + k)));
                }
            }
        } else if (inHalfwidthBlock(c)) {
            // A kana followed by a voiced mark composes with it (ｶﾞ → ガ).
            const char16_t next = i + 1 < text.size() ? text.at(i + 1).unicode() : char16_t(0);
            if (next == kVoicedMark || next == kSemiVoicedMark) {
                const QString composed = QString(QChar(c)).append(QChar(next)).normalized(QString::NormalizationForm_KC);
                if (composed.size() == 1) {
                    out.append(composed);
                    ++i;
                    continue;
                }
            }
            const QString full = normalized(c);
            out.append(full.size() == 1 ? full : QString(QChar(c)));
        } else {
            out.append(QChar(c));
        }
    }
    return out;
}

} // namespace QindaOffice::Calc
