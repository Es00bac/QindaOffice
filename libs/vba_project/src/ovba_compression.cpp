// SPDX-License-Identifier: GPL-3.0-or-later
// [MS-OVBA] 2.4.1 compression and decompression (ovba_compression.h).

#include "ovba_compression.h"

#include <QList>

namespace QindaOffice::Vba {
namespace {

constexpr qint64 kChunk = 4096;

bool fail(QString *error, const QString &message)
{
    if (error) *error = message;
    return false;
}

// 2.4.1.3.19.1 CopyToken Help: how many bits of a token are the offset at
// this position of the chunk (at least 4).
int bitCount(qint64 difference)
{
    int bits = 0;
    while ((qint64(1) << bits) < difference) ++bits;
    return qMax(bits, 4);
}

// 2.4.1.3.19.4 Matching: the longest earlier match in the chunk (the
// nearest one on a tie), or length 0 under three bytes.
//
// AGENT-NOTE (which earlier positions are candidates): the specification's
// pseudocode tries every earlier position of the chunk, but its own worked
// example (MS-OVBA 3.2.2, produced by Office) only ever copies from a
// position where an earlier token began — e.g. offset 7, not the nearer
// offset 5, for the "aaa" after "kl". Office's compressor keeps token starts
// only, and so does this one, so the output is byte for byte what Office
// writes; tst_vba_project holds the vectors. Any decompressor reads both.
// The candidates are kept as hash chains of their first three bytes (a
// match of three or more can only start where the same three bytes stand),
// nearest first.
struct MatchIndex {
    static constexpr int kBuckets = 4096;
    QList<int> head = QList<int>(kBuckets, -1);
    QList<int> previous = QList<int>(4096, -1);
    qint64 chunkStart = 0;

    static int bucket(const uchar *p) { return ((p[0] << 6) ^ (p[1] << 3) ^ p[2]) & (kBuckets - 1); }
    void reset(qint64 start)
    {
        head.fill(-1);
        chunkStart = start;
    }
    // A token begins at `position`: it becomes a candidate for later ones.
    void insert(const uchar *data, qint64 position, qint64 end)
    {
        if (position + 2 >= end) return;
        const int b = bucket(data + position);
        previous[int(position - chunkStart)] = head[b];
        head[b] = int(position - chunkStart);
    }
};

void matching(const uchar *data, MatchIndex &index, qint64 current, qint64 end, qint64 *offset, qint64 *length)
{
    const qint64 chunkStart = index.chunkStart;
    qint64 bestLength = 0;
    qint64 bestCandidate = 0;
    if (current + 2 < end) {
        for (int at = index.head[MatchIndex::bucket(data + current)]; at >= 0; at = index.previous[at]) {
            const qint64 candidate = chunkStart + at;
            qint64 c = candidate;
            qint64 d = current;
            qint64 len = 0;
            while (d < end && data[d] == data[c]) {
                ++len;
                ++c;
                ++d;
            }
            if (len > bestLength) {
                bestLength = len;
                bestCandidate = candidate;
            }
        }
    }
    if (bestLength >= 3) {
        const int bits = bitCount(current - chunkStart);
        const qint64 maximum = (0xFFFF >> bits) + 3;
        *length = qMin(bestLength, maximum);
        *offset = current - bestCandidate;
    } else {
        *length = 0;
        *offset = 0;
    }
}

void put16(QByteArray *out, qint64 at, quint16 value)
{
    (*out)[at] = char(value & 0xFF);
    (*out)[at + 1] = char(value >> 8);
}

} // namespace

QByteArray ovbaCompress(const QByteArray &input)
{
    const auto *data = reinterpret_cast<const uchar *>(input.constData());
    const qint64 size = input.size();
    QByteArray out;
    out.reserve(size / 2 + 16);
    out.append(char(0x01));
    qint64 current = 0;
    MatchIndex chains;
    while (current < size) {
        const qint64 chunkStart = current;
        chains.reset(chunkStart);
        const qint64 compressedChunkStart = out.size();
        const qint64 decompressedEnd = qMin(chunkStart + kChunk, size);
        const qint64 compressedEnd = compressedChunkStart + kChunk + 2;
        out.append(QByteArray(2, '\0'));
        qint64 compressedCurrent = compressedChunkStart + 2;
        // 2.4.1.3.7: token sequences while both buffers have room.
        while (current < decompressedEnd && compressedCurrent < compressedEnd) {
            const qint64 flagIndex = compressedCurrent;
            quint8 flags = 0;
            out.append(char(0));
            ++compressedCurrent;
            for (int index = 0; index < 8; ++index) {
                if (current >= decompressedEnd || compressedCurrent >= compressedEnd) break;
                qint64 offset = 0;
                qint64 length = 0;
                matching(data, chains, current, decompressedEnd, &offset, &length);
                const qint64 tokenStart = current;
                if (offset != 0) {
                    if (compressedCurrent + 1 < compressedEnd) {
                        const int bits = bitCount(current - chunkStart);
                        const quint16 token = quint16(((offset - 1) << (16 - bits)) | (length - 3));
                        out.append(QByteArray(2, '\0'));
                        put16(&out, compressedCurrent, token);
                        compressedCurrent += 2;
                        flags |= quint8(1 << index);
                        chains.insert(data, tokenStart, decompressedEnd);
                        current += length;
                    } else {
                        compressedCurrent = compressedEnd;
                    }
                } else if (compressedCurrent < compressedEnd) {
                    chains.insert(data, tokenStart, decompressedEnd);
                    out.append(char(data[current]));
                    ++compressedCurrent;
                    ++current;
                } else {
                    compressedCurrent = compressedEnd;
                }
            }
            out[flagIndex] = char(flags);
        }
        if (current < decompressedEnd) {
            // 2.4.1.3.10: the chunk did not shrink; 4096 raw bytes, padded.
            out.truncate(compressedChunkStart + 2);
            const qint64 count = decompressedEnd - chunkStart;
            out.append(input.mid(chunkStart, count));
            out.append(QByteArray(kChunk - count, '\0'));
            put16(&out, compressedChunkStart, quint16(0x3000 | (kChunk + 2 - 3)));
            current = decompressedEnd;
        } else {
            const qint64 chunkSize = out.size() - compressedChunkStart;
            put16(&out, compressedChunkStart, quint16(0xB000 | (chunkSize - 3)));
        }
    }
    return out;
}

bool ovbaDecompress(const QByteArray &container, QByteArray *out, QString *error)
{
    out->clear();
    const auto *in = reinterpret_cast<const uchar *>(container.constData());
    const qint64 size = container.size();
    if (size < 1 || in[0] != 0x01) return fail(error, QStringLiteral("Not an MS-OVBA compressed container"));
    qint64 pos = 1;
    while (pos < size) {
        if (pos + 2 > size) return fail(error, QStringLiteral("A compressed chunk header is truncated"));
        const quint16 header = quint16(in[pos] | (in[pos + 1] << 8));
        if (((header >> 12) & 0x7) != 0x3) return fail(error, QStringLiteral("A compressed chunk has a bad signature"));
        const qint64 chunkEnd = qMin(size, pos + (header & 0x0FFF) + 3);
        pos += 2;
        const qint64 chunkStart = out->size();
        if ((header & 0x8000) == 0) {
            // A raw chunk: 4096 bytes (fewer only at a damaged end).
            const qint64 count = qMin(kChunk, size - pos);
            out->append(container.mid(pos, count));
            pos += count;
        } else {
            while (pos < chunkEnd) {
                const quint8 flags = in[pos++];
                for (int bit = 0; bit < 8 && pos < chunkEnd; ++bit) {
                    if ((flags & (1 << bit)) == 0) {
                        out->append(char(in[pos++]));
                        continue;
                    }
                    if (pos + 2 > chunkEnd) return fail(error, QStringLiteral("A copy token is truncated"));
                    const quint16 token = quint16(in[pos] | (in[pos + 1] << 8));
                    pos += 2;
                    const int bits = bitCount(out->size() - chunkStart);
                    const quint16 lengthMask = quint16(0xFFFF >> bits);
                    const qint64 length = (token & lengthMask) + 3;
                    const qint64 offset = (qint64(token & ~lengthMask & 0xFFFF) >> (16 - bits)) + 1;
                    const qint64 source = out->size() - offset;
                    if (source < chunkStart) return fail(error, QStringLiteral("A copy token points before its chunk"));
                    if (out->size() + length > kMaxDecompressed)
                        return fail(error, QStringLiteral("The decompressed data is larger than 64 MiB"));
                    // Byte by byte: the source may overlap what is copied.
                    for (qint64 k = 0; k < length; ++k) out->append(out->at(source + k));
                }
            }
        }
        if (out->size() > kMaxDecompressed) return fail(error, QStringLiteral("The decompressed data is larger than 64 MiB"));
    }
    return true;
}

} // namespace QindaOffice::Vba
