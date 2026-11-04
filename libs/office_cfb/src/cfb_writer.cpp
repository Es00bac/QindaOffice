// SPDX-License-Identifier: GPL-3.0-or-later
// MS-CFB compound file writer (cfb_writer.h).

#include "cfb_writer.h"

#include <QSet>

#include <algorithm>
#include <cstring>
#include <functional>

namespace QindaOffice::Cfb {
namespace {

// MS-CFB 2.1 special values.
constexpr quint32 kEndOfChain = 0xFFFFFFFE;
constexpr quint32 kFreeSect = 0xFFFFFFFF;
constexpr quint32 kFatSect = 0xFFFFFFFD;
constexpr quint32 kDifSect = 0xFFFFFFFC;
constexpr quint32 kNoStream = 0xFFFFFFFF;

constexpr int kShift = 9;
constexpr qint64 kSectorSize = 512;
constexpr qint64 kPerFat = kSectorSize / 4;
constexpr qint64 kMiniSectorSize = 64;
constexpr qint64 kMiniCutoff = 4096;
constexpr int kHeaderDifat = 109;
constexpr qsizetype kMaxNameUnits = 31;

void put16(QByteArray &bytes, qint64 at, quint16 value)
{
    bytes[at] = char(value & 0xFF);
    bytes[at + 1] = char(value >> 8);
}

void put32(QByteArray &bytes, qint64 at, quint32 value)
{
    for (int i = 0; i < 4; ++i) bytes[at + i] = char((value >> (8 * i)) & 0xFF);
}

qint64 sectorOffset(quint32 sector)
{
    return (qint64(sector) + 1) << kShift;
}

bool setError(QString *error, const QString &message)
{
    if (error) *error = message;
    return false;
}

// MS-CFB 2.6.4: shorter names first, then by the upper-cased code units.
bool nameLess(const QString &a, const QString &b)
{
    if (a.size() != b.size()) return a.size() < b.size();
    return CfbReader::upperName(a) < CfbReader::upperName(b);
}

struct Flat {
    const CfbNode *node = nullptr;
    QList<int> kids;
    int left = -1;
    int right = -1;
    int child = -1;
    quint32 start = kEndOfChain;
    qint64 size = 0;
    bool mini = false;
};

bool validName(const QString &name)
{
    if (name.isEmpty() || name.size() > kMaxNameUnits) return false;
    for (const QChar c : name) {
        if (c == QLatin1Char('/') || c == QLatin1Char('\\') || c == QLatin1Char(':') || c == QLatin1Char('!')) return false;
    }
    return true;
}

// Breadth-first: index 0 is the root; each storage lists its children.
bool flatten(const CfbNode &root, QList<Flat> *flat, QString *error)
{
    flat->append(Flat{&root, {}});
    for (qsizetype i = 0; i < flat->size(); ++i) {
        const CfbNode *node = (*flat)[i].node;
        QSet<QString> names;
        for (const CfbNode &child : node->children) {
            if (!validName(child.name))
                return setError(error, QStringLiteral("\"%1\" is not a valid compound file name").arg(child.name));
            const QString upper = CfbReader::upperName(child.name);
            if (names.contains(upper))
                return setError(error, QStringLiteral("Two entries are named \"%1\"").arg(child.name));
            names.insert(upper);
            if (!child.clsid.isEmpty() && child.clsid.size() != 16)
                return setError(error, QStringLiteral("The class id of \"%1\" is not 16 bytes").arg(child.name));
            const int id = int(flat->size());
            flat->append(Flat{&child, {}});
            (*flat)[i].kids.append(id);
        }
        if (flat->size() > CfbReader::kMaxEntries)
            return setError(error, QStringLiteral("More than %1 directory entries").arg(CfbReader::kMaxEntries));
    }
    return true;
}

// Each storage's children as a balanced binary search tree.
void buildTrees(QList<Flat> *flat)
{
    for (qsizetype i = 0; i < flat->size(); ++i) {
        QList<int> sorted = (*flat)[i].kids;
        std::sort(sorted.begin(), sorted.end(),
                  [flat](int a, int b) { return nameLess((*flat)[a].node->name, (*flat)[b].node->name); });
        const std::function<int(int, int)> build = [&](int lo, int hi) -> int {
            if (lo > hi) return -1;
            const int mid = lo + (hi - lo) / 2;
            const int id = sorted[mid];
            (*flat)[id].left = build(lo, mid - 1);
            (*flat)[id].right = build(mid + 1, hi);
            return id;
        };
        (*flat)[i].child = build(0, int(sorted.size()) - 1);
    }
}

} // namespace

CfbNode CfbNode::stream(const QString &name, const QByteArray &data)
{
    CfbNode node;
    node.name = name;
    node.data = data;
    return node;
}

CfbNode CfbNode::folder(const QString &name, const QList<CfbNode> &children)
{
    CfbNode node;
    node.name = name;
    node.storage = true;
    node.children = children;
    return node;
}

CfbNode *CfbNode::child(const QString &name)
{
    const QString upper = CfbReader::upperName(name);
    for (CfbNode &node : children) {
        if (CfbReader::upperName(node.name) == upper) return &node;
    }
    return nullptr;
}

const CfbNode *CfbNode::child(const QString &name) const
{
    return const_cast<CfbNode *>(this)->child(name);
}

bool CfbNode::removeChild(const QString &name)
{
    const QString upper = CfbReader::upperName(name);
    return children.removeIf([&upper](const CfbNode &node) { return CfbReader::upperName(node.name) == upper; }) > 0;
}

void CfbNode::putChild(const CfbNode &node)
{
    if (CfbNode *existing = child(node.name)) {
        *existing = node;
    } else {
        children.append(node);
    }
}

bool readTree(const CfbReader &reader, CfbNode *root, QString *error)
{
    if (!reader.isOpen()) return setError(error, QStringLiteral("The compound file is not open"));
    *root = CfbNode::folder(QStringLiteral("Root Entry"));
    root->clsid = reader.entry(reader.root())->clsid;
    root->stateBits = reader.entry(reader.root())->stateBits;
    // AGENT-GUARD: iterative, and the reader already proved the directory
    // a tree (no loops, no shared nodes), so this visits each entry once.
    QList<QPair<int, CfbNode *>> pending{{reader.root(), root}};
    while (!pending.isEmpty()) {
        const auto [storage, node] = pending.takeLast();
        for (const int id : reader.children(storage)) {
            const CfbReader::Entry *entry = reader.entry(id);
            if (!entry) continue;
            CfbNode child;
            child.name = entry->name;
            child.storage = entry->type == CfbReader::Entry::Storage;
            child.clsid = entry->clsid;
            child.stateBits = entry->stateBits;
            if (!child.storage && !reader.read(id, &child.data, error)) return false;
            node->children.append(child);
        }
        for (CfbNode &child : node->children) {
            if (child.storage) {
                const int id = reader.child(storage, child.name);
                if (id >= 0) pending.append({id, &child});
            }
        }
    }
    return true;
}

bool writeCompoundFile(const CfbNode &root, QByteArray *out, QString *error)
{
    out->clear();
    QList<Flat> flat;
    if (!flatten(root, &flat, error)) return false;
    buildTrees(&flat);

    // Streams under the cutoff go to the mini stream, 64-byte aligned.
    QByteArray miniStream;
    QList<int> bigStreams;
    for (qsizetype i = 1; i < flat.size(); ++i) {
        const CfbNode *node = flat[i].node;
        if (node->storage) continue;
        flat[i].size = node->data.size();
        if (node->data.isEmpty()) continue;
        if (node->data.size() < kMiniCutoff) {
            flat[i].mini = true;
            flat[i].start = quint32(miniStream.size() / kMiniSectorSize);
            miniStream += node->data;
            miniStream.append(QByteArray((kMiniSectorSize - miniStream.size() % kMiniSectorSize) % kMiniSectorSize, '\0'));
        } else {
            bigStreams.append(int(i));
        }
    }
    const qint64 miniSectors = miniStream.size() / kMiniSectorSize;
    const qint64 miniFatCount = (miniSectors + kPerFat - 1) / kPerFat;
    const qint64 miniStreamCount = (miniStream.size() + kSectorSize - 1) / kSectorSize;
    const qint64 dirCount = (flat.size() * 128 + kSectorSize - 1) / kSectorSize;
    qint64 bigCount = 0;
    for (const int i : std::as_const(bigStreams)) bigCount += (flat[i].size + kSectorSize - 1) / kSectorSize;
    const qint64 fixedCount = dirCount + miniFatCount + miniStreamCount + bigCount;
    // The FAT covers itself and the DIFAT: grow both until they fit.
    qint64 fatCount = 1;
    qint64 difatCount = 0;
    for (;;) {
        const qint64 total = fixedCount + fatCount + difatCount;
        const qint64 needFat = (total + kPerFat - 1) / kPerFat;
        const qint64 needDifat = needFat > kHeaderDifat ? (needFat - kHeaderDifat + kPerFat - 2) / (kPerFat - 1) : 0;
        if (needFat <= fatCount && needDifat <= difatCount) break;
        fatCount = qMax(fatCount, needFat);
        difatCount = qMax(difatCount, needDifat);
    }
    const qint64 totalSectors = fatCount + difatCount + fixedCount;
    if ((totalSectors + 1) * kSectorSize > CfbReader::kMaxFileSize)
        return setError(error, QStringLiteral("The compound file would be larger than 128 MiB"));

    QList<quint32> fat(qsizetype(fatCount * kPerFat), kFreeSect);
    QList<quint32> fatSectors;
    QList<quint32> difatSectors;
    QList<quint32> dirSectors;
    QList<quint32> miniFatSectors;
    quint32 next = 0;
    const auto chain = [&](qint64 count, QList<quint32> *sectors) -> quint32 {
        if (count == 0) return kEndOfChain;
        const quint32 first = next;
        for (qint64 k = 0; k < count; ++k) {
            if (sectors) sectors->append(next);
            fat[next] = k + 1 < count ? next + 1 : kEndOfChain;
            ++next;
        }
        return first;
    };
    for (qint64 k = 0; k < fatCount; ++k) {
        fatSectors.append(next);
        fat[next++] = kFatSect;
    }
    for (qint64 k = 0; k < difatCount; ++k) {
        difatSectors.append(next);
        fat[next++] = kDifSect;
    }
    const quint32 dirStart = chain(dirCount, &dirSectors);
    const quint32 miniFatStart = chain(miniFatCount, &miniFatSectors);
    const quint32 miniStreamStart = chain(miniStreamCount, nullptr);
    for (const int i : std::as_const(bigStreams)) flat[i].start = chain((flat[i].size + kSectorSize - 1) / kSectorSize, nullptr);

    QList<quint32> miniFat(qsizetype(miniFatCount * kPerFat), kFreeSect);
    for (const Flat &f : std::as_const(flat)) {
        if (!f.mini) continue;
        const qint64 count = (f.size + kMiniSectorSize - 1) / kMiniSectorSize;
        for (qint64 k = 0; k < count; ++k) miniFat[f.start + k] = k + 1 < count ? quint32(f.start + k + 1) : kEndOfChain;
    }

    QByteArray file(qsizetype((totalSectors + 1) * kSectorSize), '\0');
    static const uchar kSignature[8] = {0xD0, 0xCF, 0x11, 0xE0, 0xA1, 0xB1, 0x1A, 0xE1};
    std::memcpy(file.data(), kSignature, sizeof kSignature);
    put16(file, 0x18, 0x003E);           // minor version
    put16(file, 0x1A, 3);                // major version
    put16(file, 0x1C, 0xFFFE);           // byte order
    put16(file, 0x1E, kShift);
    put16(file, 0x20, 6);                // mini sector shift
    put32(file, 0x28, 0);                // directory sectors: 0 in version 3
    put32(file, 0x2C, quint32(fatCount));
    put32(file, 0x30, dirStart);
    put32(file, 0x38, quint32(kMiniCutoff));
    put32(file, 0x3C, miniFatCount ? miniFatStart : kEndOfChain);
    put32(file, 0x40, quint32(miniFatCount));
    put32(file, 0x44, difatCount ? difatSectors.first() : kEndOfChain);
    put32(file, 0x48, quint32(difatCount));
    for (int k = 0; k < kHeaderDifat; ++k) put32(file, 0x4C + 4 * k, k < fatCount ? fatSectors.at(k) : kFreeSect);
    qint64 listed = kHeaderDifat;
    for (qint64 d = 0; d < difatCount; ++d) {
        const qint64 at = sectorOffset(difatSectors.at(d));
        for (qint64 k = 0; k < kPerFat - 1; ++k) {
            const qint64 index = listed + k;
            put32(file, at + 4 * k, index < fatCount ? fatSectors.at(index) : kFreeSect);
        }
        listed += kPerFat - 1;
        put32(file, at + 4 * (kPerFat - 1), d + 1 < difatCount ? difatSectors.at(d + 1) : kEndOfChain);
    }
    for (qsizetype k = 0; k < fat.size(); ++k)
        put32(file, sectorOffset(fatSectors.at(k / kPerFat)) + (k % kPerFat) * 4, fat.at(k));
    for (qsizetype k = 0; k < miniFat.size(); ++k)
        put32(file, sectorOffset(miniFatSectors.at(k / kPerFat)) + (k % kPerFat) * 4, miniFat.at(k));
    if (!miniStream.isEmpty())
        std::memcpy(file.data() + sectorOffset(miniStreamStart), miniStream.constData(), size_t(miniStream.size()));
    for (const int i : std::as_const(bigStreams))
        std::memcpy(file.data() + sectorOffset(flat[i].start), flat[i].node->data.constData(), size_t(flat[i].size));

    const qint64 perDir = kSectorSize / 128;
    for (qint64 i = 0; i < dirCount * perDir; ++i) {
        const qint64 at = sectorOffset(dirSectors.at(i / perDir)) + (i % perDir) * 128;
        if (i >= flat.size()) { // unallocated: zero but for the links
            put32(file, at + 68, kNoStream);
            put32(file, at + 72, kNoStream);
            put32(file, at + 76, kNoStream);
            continue;
        }
        const Flat &f = flat.at(i);
        const QString name = i == 0 ? QStringLiteral("Root Entry") : f.node->name;
        for (qsizetype u = 0; u < name.size(); ++u) put16(file, at + 2 * u, name.at(u).unicode());
        put16(file, at + 64, quint16((name.size() + 1) * 2));
        file[at + 66] = char(i == 0 ? 5 : f.node->storage ? 1 : 2);
        file[at + 67] = 1; // black
        put32(file, at + 68, f.left < 0 ? kNoStream : quint32(f.left));
        put32(file, at + 72, f.right < 0 ? kNoStream : quint32(f.right));
        put32(file, at + 76, f.child < 0 ? kNoStream : quint32(f.child));
        if (f.node->clsid.size() == 16) std::memcpy(file.data() + at + 80, f.node->clsid.constData(), 16);
        put32(file, at + 96, f.node->stateBits);
        quint32 start = 0;
        qint64 size = 0;
        if (i == 0) {
            start = miniStream.isEmpty() ? kEndOfChain : miniStreamStart;
            size = miniStream.size();
        } else if (!f.node->storage) {
            start = f.size == 0 ? kEndOfChain : f.start;
            size = f.size;
        }
        put32(file, at + 116, start);
        put32(file, at + 120, quint32(size));
        put32(file, at + 124, 0); // version 3: the high dword is zero
    }
    *out = file;
    return true;
}

} // namespace QindaOffice::Cfb
