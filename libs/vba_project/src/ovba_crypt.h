// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// [MS-OVBA] 2.4.3 data encryption (M114, D-131): the obfuscation of the
// PROJECT stream's CMG (protection state), DPB (password) and GC
// (visibility) values. It hides nothing (the key is in the data); QindaCalc
// reads it to honour "Lock project for viewing" and writes it for a new
// project's "no protection" values.
//
// Encrypted form: Seed, Version (2) ^ Seed, ProjKey ^ Seed, ignored bytes,
// the 4-byte data length and the data, each byte XORed with the sum of the
// previous encrypted byte and the previous plain byte; written as upper-case
// hexadecimal text.

#include <QByteArray>
#include <QString>

#include <optional>

namespace QindaOffice::Vba {

// The data inside an encrypted value (the hex text of CMG, DPB or GC);
// nullopt when it is not one (bad hex, wrong version, truncated).
[[nodiscard]] std::optional<QByteArray> ovbaDecrypt(const QByteArray &hexText);

// `data` encrypted for the project `projectId` (the PROJECT stream's
// "{GUID}" text, MBCS) with `seed`, as hex text. The ignored bytes are
// zero, a choice the specification leaves to the writer.
[[nodiscard]] QByteArray ovbaEncrypt(quint8 seed, const QByteArray &projectId, const QByteArray &data);

} // namespace QindaOffice::Vba
