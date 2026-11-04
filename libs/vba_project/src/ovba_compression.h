// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// [MS-OVBA] 2.4.1 compression (M114, D-131): the run-length/LZ77 scheme
// every VBA project uses for its `dir` stream and its module sources. A
// CompressedContainer is the signature byte 0x01 and chunks of at most 4096
// decompressed bytes; each chunk is a 2-byte header (size - 3 in bits 0–11,
// 0b011 in bits 12–14, compressed flag in bit 15) and either token
// sequences (a flag byte, then up to eight literal bytes or 2-byte copy
// tokens whose offset/length split depends on the position in the chunk)
// or 4096 raw bytes.
//
// AGENT-CONTRACT: compress() follows the specification's algorithm
// (2.4.1.3.6–2.4.1.3.19: greedy longest match, the nearest candidate on a
// tie) over the candidates Office's own compressor uses — the positions
// where earlier tokens began (see the note in the .cpp) — so it reproduces
// the worked examples of MS-OVBA 3.2 byte for byte; tst_vba_project holds
// them. Any MS-OVBA decompressor reads the result.

#include <QByteArray>
#include <QString>

namespace QindaOffice::Vba {

// The largest decompressed result accepted: VBA sources are kilobytes, so
// anything near this is hostile.
inline constexpr qint64 kMaxDecompressed = 64LL * 1024 * 1024;

[[nodiscard]] QByteArray ovbaCompress(const QByteArray &data);

// False with `*error` for a bad signature, a chunk header with the wrong
// signature bits, a copy token pointing before its chunk, a truncated
// token, or a result over kMaxDecompressed. AGENT-GUARD: the input is
// untrusted (a file the user opened); nothing here may read out of bounds.
[[nodiscard]] bool ovbaDecompress(const QByteArray &container, QByteArray *out, QString *error);

} // namespace QindaOffice::Vba
