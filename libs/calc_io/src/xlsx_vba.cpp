// SPDX-License-Identifier: GPL-3.0-or-later
// Macro workbooks' VBA projects (xlsx_vba.h).

#include "xlsx_vba.h"

#include "xlsx_parts.h"
#include "xlsx_xml.h"

#include "ooxml_package.h"
#include "vba_project.h"
#include "workbook.h"

#include <QObject>
#include <QSet>

#include <xlsxzipreader_p.h>

namespace QindaOffice::Calc::IO {
namespace {

const QString kVbaRel = QStringLiteral("http://schemas.microsoft.com/office/2006/relationships/vbaProject");
const QString kVbaType = QStringLiteral("application/vnd.ms-office.vbaProject");

VbaModuleSource::Kind modelKind(Vba::ModuleKind kind)
{
    switch (kind) {
    case Vba::ModuleKind::Standard: return VbaModuleSource::Kind::Standard;
    case Vba::ModuleKind::Class: return VbaModuleSource::Kind::Class;
    case Vba::ModuleKind::Document: return VbaModuleSource::Kind::Document;
    case Vba::ModuleKind::Form: return VbaModuleSource::Kind::Form;
    }
    return VbaModuleSource::Kind::Standard;
}

Vba::ModuleKind fileKind(VbaModuleSource::Kind kind)
{
    switch (kind) {
    case VbaModuleSource::Kind::Standard: return Vba::ModuleKind::Standard;
    case VbaModuleSource::Kind::Class: return Vba::ModuleKind::Class;
    case VbaModuleSource::Kind::Document: return Vba::ModuleKind::Document;
    case VbaModuleSource::Kind::Form: return Vba::ModuleKind::Form;
    }
    return Vba::ModuleKind::Standard;
}

} // namespace

void readVbaProject(QXlsx::ZipReader &zip, Workbook *wb)
{
    const auto rels = readRels(zip, QStringLiteral("xl/_rels/workbook.xml.rels"));
    for (auto it = rels.constBegin(); it != rels.constEnd(); ++it) {
        if (it.value().first != kVbaRel) continue;
        const QByteArray bin = zip.fileData(resolveTarget(QStringLiteral("xl"), it.value().second));
        WorkbookVba &vba = wb->vba;
        vba = WorkbookVba();
        Vba::Project project;
        QString error;
        bool writable = true;
        if (!Vba::readProject(bin, &project, &error, &writable)) {
            vba.state = WorkbookVba::State::Unreadable;
            vba.note = QObject::tr("The workbook's macros could not be read (%1). They are kept as they are, "
                                   "but cannot be shown or run.").arg(error);
            return;
        }
        vba.projectName = project.name;
        vba.codePage = project.codePage;
        vba.state = project.locked || !writable ? WorkbookVba::State::ReadOnly : WorkbookVba::State::Editable;
        if (project.locked) {
            vba.note = QObject::tr("The VBA project is locked for viewing.");
        } else if (!writable) {
            vba.note = QObject::tr("The project's code page (%1) cannot be written here; its code is read-only.")
                           .arg(project.codePage);
        }
        for (const Vba::Module &m : std::as_const(project.modules)) {
            vba.modules.append(VbaModuleSource{m.name, modelKind(m.kind), m.code});
        }
        return;
    }
}

QByteArray carriedVbaProject(const QByteArray &carried)
{
    if (carried.isEmpty()) return {};
    const std::shared_ptr<const Ooxml::Package> package = Ooxml::Package::fromData(carried);
    if (!package) return {};
    const QString workbook = QStringLiteral("xl/workbook.xml");
    for (const Ooxml::Relationship &rel : package->relationships(workbook)) {
        if (rel.type == kVbaRel && !rel.external) return package->data(package->targetPart(workbook, rel));
    }
    return {};
}

bool vbaProjectForSave(const Workbook &wb, bool macroEnabled, QByteArray *out, QString *error)
{
    out->clear();
    if (!macroEnabled || !wb.vba.edited || wb.vba.state != WorkbookVba::State::Editable) return true;
    const QByteArray source = carriedVbaProject(wb.source.carried);
    Vba::Project original;
    if (!source.isEmpty()) {
        QString why;
        if (!Vba::readProject(source, &original, &why)) {
            if (error) *error = QObject::tr("The workbook's original macros cannot be read again: %1").arg(why);
            return false;
        }
    }
    // A document module belongs to the workbook or to a sheet; one whose
    // sheet was deleted goes with it (Excel deletes a sheet's code with it).
    QSet<QString> hosts{wb.source.codeName.toUpper()};
    for (qint32 s = 0; s < wb.sheetCount(); ++s) hosts.insert(wb.sheetAt(s).source().codeName.toUpper());
    Vba::Project project;
    project.name = wb.vba.projectName;
    project.codePage = wb.vba.codePage;
    for (const VbaModuleSource &m : wb.vba.modules) {
        if (m.kind == VbaModuleSource::Kind::Document && !hosts.contains(m.name.toUpper())) continue;
        Vba::Module module;
        for (const Vba::Module &was : std::as_const(original.modules)) {
            if (was.name.compare(m.name, Qt::CaseInsensitive) == 0) module = was;
        }
        module.name = m.name;
        module.kind = fileKind(m.kind);
        module.code = m.code;
        project.modules.append(module);
    }
    return Vba::writeProject(project, source, out, error);
}

bool applyVbaProject(QHash<QString, QByteArray> *parts, const PatchManifest &manifest, QString *error)
{
    if (manifest.vbaProject.isEmpty() || !manifest.macroEnabled) return true;
    const QString path = QStringLiteral("xl/vbaProject.bin");
    if (parts->contains(path)) {
        if (error) *error = QStringLiteral("post-pass: %1 is already in the package").arg(path);
        return false;
    }
    parts->insert(path, manifest.vbaProject);
    QByteArray types = parts->value(QStringLiteral("[Content_Types].xml"));
    appendContentTypeOverride(&types, QLatin1Char('/') + path, kVbaType);
    parts->insert(QStringLiteral("[Content_Types].xml"), types);
    QByteArray rels = parts->value(QStringLiteral("xl/_rels/workbook.xml.rels"));
    if (appendRelationship(&rels, kVbaRel, QStringLiteral("vbaProject.bin")).isEmpty()) {
        if (error) *error = QStringLiteral("post-pass: broken rels part xl/_rels/workbook.xml.rels");
        return false;
    }
    parts->insert(QStringLiteral("xl/_rels/workbook.xml.rels"), rels);
    return true;
}

} // namespace QindaOffice::Calc::IO
