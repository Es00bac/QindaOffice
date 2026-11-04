// SPDX-License-Identifier: GPL-3.0-or-later
// Reading and writing VBA projects (vba_project.h).

#include "vba_project.h"

#include "cfb_reader.h"
#include "cfb_writer.h"
#include "ovba_compression.h"
#include "vba_codepage.h"
#include "vba_dir.h"

#include <QRegularExpression>
#include <QSet>
#include <QUuid>

namespace QindaOffice::Vba {

using Cfb::CfbNode;
using Cfb::CfbReader;
using namespace Detail;

namespace {

bool fail(QString *error, const QString &message)
{
    if (error) *error = message;
    return false;
}

const char *kindKeyword(ModuleKind kind)
{
    switch (kind) {
    case ModuleKind::Standard: return "Module";
    case ModuleKind::Class: return "Class";
    case ModuleKind::Document: return "Document";
    case ModuleKind::Form: return "BaseClass";
    }
    return "Module";
}

ModuleKind kindOf(const DirModule &dir, const ProjectText &text, const QString &name)
{
    if (dir.procedural) return ModuleKind::Standard;
    const QString key = text.kinds.value(name.toUpper());
    if (key == QLatin1String("Document")) return ModuleKind::Document;
    if (key == QLatin1String("BaseClass")) return ModuleKind::Form;
    return ModuleKind::Class;
}

// The VBA storage's streams that are compiled state, never source.
bool isCacheStream(const QString &name)
{
    return name.startsWith(QLatin1String("__SRP_"), Qt::CaseInsensitive);
}

QString moduleText(const QByteArray &bytes, const CodePage &page)
{
    QString text = page.decode(bytes);
    text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    text.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    return text;
}

} // namespace

bool isModuleName(const QString &name)
{
    static const QRegularExpression shape(QStringLiteral("^[A-Za-z][A-Za-z0-9_]{0,30}$"));
    return shape.match(name).hasMatch();
}

bool readProject(const QByteArray &bin, Project *out, QString *error, bool *writable)
{
    *out = Project();
    if (writable) *writable = true;
    CfbReader cfb;
    QString why;
    if (!cfb.open(bin, &why)) return fail(error, why);
    const int vba = cfb.child(cfb.root(), QStringLiteral("VBA"));
    const int dirId = vba >= 0 ? cfb.child(vba, QStringLiteral("dir")) : -1;
    const int projectId = cfb.child(cfb.root(), QStringLiteral("PROJECT"));
    if (dirId < 0 || projectId < 0) return fail(error, QStringLiteral("The file is not a VBA project (no VBA/dir or PROJECT)"));
    QByteArray compressed;
    QByteArray dirBytes;
    if (!cfb.read(dirId, &compressed, &why) || !ovbaDecompress(compressed, &dirBytes, &why))
        return fail(error, QStringLiteral("The project's dir stream cannot be read: %1").arg(why));
    DirInfo dir;
    if (!parseDir(dirBytes, &dir, &why)) return fail(error, why);
    std::optional<CodePage> page = CodePage::forId(dir.codePage);
    if (!page) {
        // Shown, never written back: the text would come out wrong.
        if (writable) *writable = false;
        page = CodePage::forId(1252);
    }
    QByteArray projectBytes;
    if (!cfb.read(projectId, &projectBytes, &why)) return fail(error, why);
    const ProjectText text = parseProjectText(page->decode(projectBytes));
    out->codePage = dir.codePage;
    out->name = page->decode(dir.projectName);
    out->locked = text.locked;
    for (const DirModule &m : std::as_const(dir.modules)) {
        Module module;
        module.name = m.nameUnicode.isEmpty() ? page->decode(m.name) : m.nameUnicode;
        module.streamName = m.streamNameUnicode.isEmpty() ? page->decode(m.streamName) : m.streamNameUnicode;
        module.kind = kindOf(m, text, module.name);
        module.docString = m.docStringUnicode.isEmpty() ? page->decode(m.docString) : m.docStringUnicode;
        module.helpContext = m.helpContext;
        module.readOnly = m.readOnly;
        module.isPrivate = m.isPrivate;
        const int streamId = cfb.child(vba, module.streamName);
        QByteArray stream;
        if (streamId < 0 || !cfb.read(streamId, &stream, &why))
            return fail(error, QStringLiteral("Module %1 has no readable stream").arg(module.name));
        if (qsizetype(m.textOffset) > stream.size())
            return fail(error, QStringLiteral("Module %1's source offset is past its stream").arg(module.name));
        QByteArray source;
        if (!ovbaDecompress(stream.mid(qsizetype(m.textOffset)), &source, &why))
            return fail(error, QStringLiteral("Module %1's source cannot be read: %2").arg(module.name, why));
        module.code = moduleText(source, *page);
        out->modules.append(module);
    }
    return true;
}

bool writeProject(const Project &project, const QByteArray &source, QByteArray *out, QString *error)
{
    out->clear();
    const std::optional<CodePage> page = CodePage::forId(project.codePage);
    if (!page) return fail(error, QStringLiteral("Code page %1 cannot be written here").arg(project.codePage));
    QSet<QString> names;
    for (const Module &m : project.modules) {
        if (!isModuleName(m.name)) return fail(error, QStringLiteral("\"%1\" is not a valid module name").arg(m.name));
        if (names.contains(m.name.toUpper())) return fail(error, QStringLiteral("Two modules are named %1").arg(m.name));
        names.insert(m.name.toUpper());
    }

    CfbNode root = CfbNode::folder(QStringLiteral("Root Entry"));
    DirInfo dir;
    ProjectText text;
    QHash<QString, DirModule> previous; // upper-case name → its records as read
    if (!source.isEmpty()) {
        CfbReader cfb;
        QString why;
        if (!cfb.open(source, &why) || !Cfb::readTree(cfb, &root, &why))
            return fail(error, QStringLiteral("The original VBA project cannot be read: %1").arg(why));
        const CfbNode *vba = root.child(QStringLiteral("VBA"));
        const CfbNode *dirNode = vba ? vba->child(QStringLiteral("dir")) : nullptr;
        const CfbNode *projectNode = root.child(QStringLiteral("PROJECT"));
        QByteArray dirBytes;
        if (!dirNode || !projectNode || !ovbaDecompress(dirNode->data, &dirBytes, &why) || !parseDir(dirBytes, &dir, &why))
            return fail(error, QStringLiteral("The original VBA project cannot be read: %1").arg(why));
        if (dir.codePage != project.codePage)
            return fail(error, QStringLiteral("The project's code page changed from %1").arg(dir.codePage));
        text = parseProjectText(page->decode(projectNode->data));
        for (const DirModule &m : std::as_const(dir.modules)) {
            const QString name = m.nameUnicode.isEmpty() ? page->decode(m.name) : m.nameUnicode;
            previous.insert(name.toUpper(), m);
        }
    } else {
        bool lossless = true;
        dir.head = defaultDirHead(project.codePage, page->encode(project.name, &lossless));
        if (!lossless) return fail(error, QStringLiteral("The project name has characters code page %1 cannot hold").arg(project.codePage));
    }

    CfbNode *vba = root.child(QStringLiteral("VBA"));
    if (!vba) {
        root.children.append(CfbNode::folder(QStringLiteral("VBA")));
        vba = &root.children.last();
    }
    // Old module streams and the compiled caches go; the modules as they
    // are now come back below.
    for (const DirModule &m : std::as_const(dir.modules)) {
        vba->removeChild(m.streamNameUnicode.isEmpty() ? page->decode(m.streamName) : m.streamNameUnicode);
    }
    vba->children.removeIf([](const CfbNode &node) { return !node.storage && isCacheStream(node.name); });

    dir.modules.clear();
    QList<QPair<QString, QString>> moduleKinds;
    QList<QPair<QByteArray, QString>> nameMap;
    for (const Module &m : project.modules) {
        DirModule record = previous.value(m.name.toUpper());
        const QString streamName = m.streamName.isEmpty() ? m.name : m.streamName;
        bool lossless = true;
        bool ok = true;
        record.name = page->encode(m.name, &ok);
        lossless = lossless && ok;
        record.nameUnicode = m.name;
        record.streamName = page->encode(streamName, &ok);
        lossless = lossless && ok;
        record.streamNameUnicode = streamName;
        record.docString = page->encode(m.docString, &ok);
        lossless = lossless && ok;
        record.docStringUnicode = m.docString;
        record.textOffset = 0;
        record.helpContext = m.helpContext;
        record.procedural = m.kind == ModuleKind::Standard;
        record.readOnly = m.readOnly;
        record.isPrivate = m.isPrivate;
        QString code = m.code;
        code.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
        code.replace(QLatin1Char('\n'), QStringLiteral("\r\n"));
        const QByteArray bytes = page->encode(code, &ok);
        if (!lossless || !ok)
            return fail(error, QStringLiteral("Module %1 has characters code page %2 cannot hold").arg(m.name).arg(project.codePage));
        vba->putChild(CfbNode::stream(streamName, ovbaCompress(bytes)));
        dir.modules.append(record);
        moduleKinds.append({m.name, QString::fromLatin1(kindKeyword(m.kind))});
        nameMap.append({record.name, m.name});
    }
    vba->putChild(CfbNode::stream(QStringLiteral("dir"), ovbaCompress(writeDir(dir))));
    // MS-OVBA 2.3.4.1 for a writer: version 0xFFFF, no performance cache.
    vba->putChild(CfbNode::stream(QStringLiteral("_VBA_PROJECT"), QByteArray::fromHex("CC61FFFF000000")));

    QByteArray id = text.id.toLatin1();
    if (id.startsWith('"')) id = id.mid(1, id.size() - 2);
    if (source.isEmpty()) id = QUuid::createUuid().toString(QUuid::WithBraces).toUpper().toLatin1();
    bool ok = true;
    const QByteArray projectBytes = page->encode(writeProjectText(text, moduleKinds, project.name, id), &ok);
    if (!ok) return fail(error, QStringLiteral("The PROJECT stream has characters code page %1 cannot hold").arg(project.codePage));
    root.putChild(CfbNode::stream(QStringLiteral("PROJECT"), projectBytes));
    root.putChild(CfbNode::stream(QStringLiteral("PROJECTwm"), writeNameMap(nameMap)));
    return Cfb::writeCompoundFile(root, out, error);
}

} // namespace QindaOffice::Vba
