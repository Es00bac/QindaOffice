// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// MS-CFB compound file writer (M114, D-131), the counterpart of
// cfb_reader.h: a tree of storages and streams in, a version 3 compound
// file (512-byte sectors) out. VBA projects (vba_project) are written with
// it when their code changes; a project nobody edited is never rewritten.
//
// Layout, every chain contiguous: header | FAT | DIFAT | directory |
// mini FAT | mini stream | streams of 4096 bytes and more. Each storage's
// children form a balanced binary search tree in MS-CFB name order (2.6.4:
// shorter names first, then by simple upper-casing) with every node black,
// which MS-CFB 2.6.4 allows ("the simplest implementation ... mark every
// node as black"). Times are left zero; class ids and state bits are kept
// from the tree (CfbReader::Entry carries them), so a storage read and
// written again keeps what Office wrote there.
//
// AGENT-GUARD: the reader (cfb_reader.h) is the oracle of the round-trip
// tests (tst_cfb) and python's olefile reads the files the tests write
// (docs/verification.md M114); a layout change must keep both reading.

#include "cfb_reader.h"

#include <QByteArray>
#include <QList>
#include <QString>

namespace QindaOffice::Cfb {

// A storage or stream of a compound file. Value type.
struct CfbNode {
    QString name;
    bool storage = false;
    QByteArray data;     // a stream's bytes
    QByteArray clsid;    // a storage's class id: empty (all zero) or 16 bytes
    quint32 stateBits = 0;
    QList<CfbNode> children;

    [[nodiscard]] static CfbNode stream(const QString &name, const QByteArray &data);
    [[nodiscard]] static CfbNode folder(const QString &name, const QList<CfbNode> &children = {});
    // The child named `name` (compared the MS-CFB way), nullptr when absent.
    [[nodiscard]] CfbNode *child(const QString &name);
    [[nodiscard]] const CfbNode *child(const QString &name) const;
    // Removes the child named `name`; false when there was none.
    bool removeChild(const QString &name);
    // Replaces the child of that name, or appends `node` when absent.
    void putChild(const CfbNode &node);
};

// Every storage and stream of an open reader as a tree (the root's name is
// "Root Entry"). False with `*error` when a stream cannot be read; the
// reader's own size limits bound the result.
[[nodiscard]] bool readTree(const CfbReader &reader, CfbNode *root, QString *error);

// `root` (its name is ignored) as a version 3 compound file. False with
// `*error` for a name that is empty, longer than 31 UTF-16 units or holds
// '/', '\', ':' or '!', for two siblings with the same name, or for a file
// larger than CfbReader::kMaxFileSize.
[[nodiscard]] bool writeCompoundFile(const CfbNode &root, QByteArray *out, QString *error);

} // namespace QindaOffice::Cfb
