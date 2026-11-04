// SPDX-License-Identifier: GPL-3.0-or-later
// The `dir` stream records of a VBA project (vba_dir.h).

#include "vba_dir.h"

namespace QindaOffice::Vba::Detail {
namespace {

bool fail(QString *error, const QString &message)
{
    if (error) *error = message;
    return false;
}

quint16 le16(const QByteArray &b, qsizetype at)
{
    return quint16(quint8(b.at(at)) | (quint8(b.at(at + 1)) << 8));
}

quint32 le32(const QByteArray &b, qsizetype at)
{
    return quint32(quint8(b.at(at))) | (quint32(quint8(b.at(at + 1))) << 8) | (quint32(quint8(b.at(at + 2))) << 16)
        | (quint32(quint8(b.at(at + 3))) << 24);
}

void add16(QByteArray *out, quint16 v)
{
    out->append(char(v & 0xFF));
    out->append(char(v >> 8));
}

void add32(QByteArray *out, quint32 v)
{
    for (int i = 0; i < 4; ++i) out->append(char((v >> (8 * i)) & 0xFF));
}

void record(QByteArray *out, quint16 id, const QByteArray &data)
{
    add16(out, id);
    add32(out, quint32(data.size()));
    out->append(data);
}

QByteArray utf16(const QString &text)
{
    QByteArray bytes;
    for (const QChar c : text) add16(&bytes, c.unicode());
    return bytes;
}

QString fromUtf16(const QByteArray &bytes)
{
    QString text;
    for (qsizetype i = 0; i + 1 < bytes.size(); i += 2) text.append(QChar(le16(bytes, i)));
    return text;
}

QByteArray u32(quint32 v)
{
    QByteArray b;
    add32(&b, v);
    return b;
}

QByteArray u16(quint16 v)
{
    QByteArray b;
    add16(&b, v);
    return b;
}

// REFERENCENAME + REFERENCEREGISTERED (2.3.4.2.2.2, 2.3.4.2.2.5).
void registeredReference(QByteArray *out, const QByteArray &name, const QByteArray &libid)
{
    record(out, 0x0016, name);
    record(out, 0x003E, utf16(QString::fromLatin1(name)));
    QByteArray data;
    add32(&data, quint32(libid.size()));
    data.append(libid);
    add32(&data, 0);
    add16(&data, 0);
    record(out, 0x000D, data);
}

} // namespace

bool parseDir(const QByteArray &dir, DirInfo *out, QString *error)
{
    *out = DirInfo();
    qsizetype pos = 0;
    DirModule *module = nullptr;
    bool inModules = false;
    while (true) {
        if (pos + 6 > dir.size()) return fail(error, QStringLiteral("The dir stream ends without its terminator"));
        const quint16 id = le16(dir, pos);
        const quint32 size = le32(dir, pos + 2);
        // PROJECTVERSION: Reserved (= 4), then 4 + 2 bytes of version.
        const qint64 dataSize = id == 0x0009 ? 6 : qint64(size);
        if (pos + 6 + dataSize > dir.size())
            return fail(error, QStringLiteral("A dir record (0x%1) runs past the stream").arg(id, 4, 16, QLatin1Char('0')));
        const QByteArray data = dir.mid(pos + 6, qsizetype(dataSize));
        if (id == 0x000F && !inModules) {
            out->head = dir.left(pos);
            inModules = true;
        }
        pos += 6 + qsizetype(dataSize);
        if (!inModules) {
            if (id == 0x0003 && data.size() >= 2) out->codePage = le16(data, 0);
            if (id == 0x0004) out->projectName = data;
            if (id == 0x0010) return fail(error, QStringLiteral("The dir stream has no module list"));
            continue;
        }
        switch (id) {
        case 0x0010: // dir terminator
            return true;
        case 0x0019:
            out->modules.append(DirModule());
            module = &out->modules.last();
            module->name = data;
            break;
        case 0x002B:
            module = nullptr;
            break;
        default:
            if (module == nullptr) break; // PROJECTMODULES, PROJECTCOOKIE
            switch (id) {
            case 0x0047: module->nameUnicode = fromUtf16(data); break;
            case 0x001A: module->streamName = data; break;
            case 0x0032: module->streamNameUnicode = fromUtf16(data); break;
            case 0x001C: module->docString = data; break;
            case 0x0048: module->docStringUnicode = fromUtf16(data); break;
            case 0x0031: module->textOffset = data.size() >= 4 ? le32(data, 0) : 0; break;
            case 0x001E: module->helpContext = data.size() >= 4 ? le32(data, 0) : 0; break;
            case 0x0021: module->procedural = true; break;
            case 0x0022: module->procedural = false; break;
            case 0x0025: module->readOnly = true; break;
            case 0x0028: module->isPrivate = true; break;
            default: break; // MODULECOOKIE and anything newer
            }
        }
    }
}

QByteArray writeDir(const DirInfo &info)
{
    QByteArray out = info.head;
    record(&out, 0x000F, u16(quint16(info.modules.size())));
    record(&out, 0x0013, u16(0xFFFF));
    for (const DirModule &m : info.modules) {
        record(&out, 0x0019, m.name);
        record(&out, 0x0047, utf16(m.nameUnicode));
        record(&out, 0x001A, m.streamName);
        record(&out, 0x0032, utf16(m.streamNameUnicode));
        record(&out, 0x001C, m.docString);
        record(&out, 0x0048, utf16(m.docStringUnicode));
        record(&out, 0x0031, u32(m.textOffset));
        record(&out, 0x001E, u32(m.helpContext));
        record(&out, 0x002C, u16(0xFFFF));
        record(&out, m.procedural ? 0x0021 : 0x0022, {});
        if (m.readOnly) record(&out, 0x0025, {});
        if (m.isPrivate) record(&out, 0x0028, {});
        record(&out, 0x002B, {});
    }
    record(&out, 0x0010, {});
    return out;
}

QByteArray defaultDirHead(quint16 codePage, const QByteArray &projectName)
{
    QByteArray out;
    record(&out, 0x0001, u32(1));          // PROJECTSYSKIND: Win32
    record(&out, 0x0002, u32(0x0409));     // PROJECTLCID
    record(&out, 0x0014, u32(0x0409));     // PROJECTLCIDINVOKE
    record(&out, 0x0003, u16(codePage));   // PROJECTCODEPAGE
    record(&out, 0x0004, projectName);     // PROJECTNAME
    record(&out, 0x0005, {});              // PROJECTDOCSTRING
    record(&out, 0x0040, {});
    record(&out, 0x0006, {});              // PROJECTHELPFILEPATH
    record(&out, 0x003D, {});
    record(&out, 0x0007, u32(0));          // PROJECTHELPCONTEXT
    record(&out, 0x0008, u32(0));          // PROJECTLIBFLAGS
    add16(&out, 0x0009);                   // PROJECTVERSION: Reserved 4, major, minor
    add32(&out, 4);
    add32(&out, 1);
    add16(&out, 0);
    record(&out, 0x000C, {});              // PROJECTCONSTANTS
    record(&out, 0x003C, {});
    registeredReference(&out, QByteArrayLiteral("stdole"),
                        QByteArrayLiteral("*\\G{00020430-0000-0000-C000-000000000046}#2.0#0#C:\\Windows\\System32\\stdole2.tlb#OLE Automation"));
    registeredReference(&out, QByteArrayLiteral("Office"),
                        QByteArrayLiteral("*\\G{2DF8D04C-5BFA-101B-BDE5-00AA0044DE52}#2.8#0#C:\\Program Files\\Common Files\\Microsoft Shared\\OFFICE16\\MSO.DLL#Microsoft Office 16.0 Object Library"));
    return out;
}

QByteArray writeNameMap(const QList<QPair<QByteArray, QString>> &names)
{
    QByteArray out;
    for (const auto &[mbcs, unicode] : names) {
        out.append(mbcs);
        out.append('\0');
        out.append(utf16(unicode));
        add16(&out, 0);
    }
    add16(&out, 0);
    return out;
}

} // namespace QindaOffice::Vba::Detail
