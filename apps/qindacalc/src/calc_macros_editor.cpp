// SPDX-License-Identifier: GPL-3.0-or-later
// CalcMacros' Visual Basic editor and Macros dialog (calc_macros.h): the
// project tree, the module shown in the editor (its visible code; the
// hidden Attribute lines are merged back, vba_source.h), Insert / Remove
// module, and the Macros dialog's Delete, Create, Edit and Options — each
// change one undo step "…" that a save writes back (WorkbookVba::edited).

#include "calc_macros.h"

#include "calc_host.h"

#include "vba_lexer.h"
#include "vba_source.h"

#include <code_document.h>

#include <QRegularExpression>

#include <algorithm>

namespace QindaOffice::Apps::QindaCalc {

using Module = QindaOffice::Calc::VbaModuleSource;
using State = QindaOffice::Calc::WorkbookVba::State;

namespace {

const QString kVirtual = QStringLiteral("@"); // a sheet without a module yet: "@<sheet name>"

// The visible line (1-based) of a stored line, past the hidden ones.
int visibleLine(const QString &stored, int storedLine)
{
    const QStringList lines = stored.split(QLatin1Char('\n'));
    const QString visible = Vba::visibleCode(stored);
    const QStringList shown = visible.split(QLatin1Char('\n'));
    if (storedLine < 1 || storedLine > lines.size()) return 1;
    // The same text, counted from the end of the hidden header.
    const QString target = lines.at(storedLine - 1);
    for (int i = 0; i < shown.size(); ++i) {
        if (shown.at(i) == target) return i + 1;
    }
    return 1;
}

QString kindName(Module::Kind kind)
{
    switch (kind) {
    case Module::Kind::Document: return QStringLiteral("document");
    case Module::Kind::Class: return QStringLiteral("class");
    case Module::Kind::Form: return QStringLiteral("form");
    default: return QStringLiteral("standard");
    }
}

} // namespace

QObject *CalcMacros::editorDocument() const
{
    return m_editor;
}

qsizetype CalcMacros::moduleIndex(const QString &name) const
{
    const QList<Module> &modules = workbook()->vba.modules;
    for (qsizetype i = 0; i < modules.size(); ++i) {
        if (modules.at(i).name.compare(name, Qt::CaseInsensitive) == 0) return i;
    }
    return -1;
}

QVariantList CalcMacros::modules() const
{
    const QindaOffice::Calc::Workbook *wb = workbook();
    QVariantList documents;
    QVariantList forms;
    QVariantList standard;
    QVariantList classes;
    const bool readOnly = wb->vba.state != State::Editable && wb->vba.present();
    const auto entry = [&](const QString &name, const QString &display, const QString &kind, bool fixed) {
        return QVariantMap{{QStringLiteral("name"), name}, {QStringLiteral("display"), display}, {QStringLiteral("kind"), kind},
                           {QStringLiteral("readOnly"), fixed || readOnly}};
    };
    // Microsoft Excel Objects: ThisWorkbook, then the sheets in tab order.
    if (wb->vba.present() && moduleIndex(wb->source.codeName) >= 0) documents.append(entry(wb->source.codeName, wb->source.codeName, QStringLiteral("document"), false));
    for (qint32 s = 0; s < wb->sheetCount(); ++s) {
        const QindaOffice::Calc::Sheet &sheet = wb->sheetAt(s);
        if (sheet.isChartSheet()) continue;
        const QString code = sheet.source().codeName;
        if (!code.isEmpty() && moduleIndex(code) >= 0) {
            documents.append(entry(code, QStringLiteral("%1 (%2)").arg(code, sheet.name()), QStringLiteral("document"), false));
        } else {
            documents.append(entry(kVirtual + sheet.name(), sheet.name(), QStringLiteral("document"), false));
        }
    }
    for (const Module &m : wb->vba.modules) {
        if (m.kind == Module::Kind::Form) forms.append(entry(m.name, m.name, kindName(m.kind), true));
        else if (m.kind == Module::Kind::Standard) standard.append(entry(m.name, m.name, kindName(m.kind), false));
        else if (m.kind == Module::Kind::Class) classes.append(entry(m.name, m.name, kindName(m.kind), false));
    }
    return documents + forms + standard + classes;
}

bool CalcMacros::editorReadOnly() const
{
    const QindaOffice::Calc::WorkbookVba &vba = workbook()->vba;
    if (m_running || (vba.present() && vba.state != State::Editable)) return true;
    const qsizetype at = moduleIndex(m_current);
    return at >= 0 && vba.modules.at(at).kind == Module::Kind::Form;
}

QString CalcMacros::editorNote() const
{
    const QindaOffice::Calc::WorkbookVba &vba = workbook()->vba;
    if (vba.state == State::ReadOnly || vba.state == State::Unreadable) return vba.note;
    const qsizetype at = moduleIndex(m_current);
    if (at >= 0 && vba.modules.at(at).kind == Module::Kind::Form)
        return tr("UserForms are not available in QindaCalc: the form and its code are kept as they are.");
    return {};
}

QVariantList CalcMacros::macroList() const
{
    const QindaOffice::Calc::WorkbookVba &vba = workbook()->vba;
    if (!vba.runnable()) return {};
    if (m_listValid && m_listedFrom == vba.modules) return m_listed;
    // Listing needs no consent: the modules are parsed, nothing runs.
    Vba::Interpreter parser(nullptr);
    QList<Vba::Interpreter::Source> sources;
    for (const Module &m : vba.modules) {
        if (m.kind == Module::Kind::Form) continue;
        sources.append({m.name, m.kind == Module::Kind::Class ? Vba::ModuleAst::Kind::Class
                                : m.kind == Module::Kind::Document ? Vba::ModuleAst::Kind::Document : Vba::ModuleAst::Kind::Standard, m.code});
    }
    parser.load(sources, nullptr);
    QVariantList out;
    for (const Vba::MacroInfo &info : parser.macros()) {
        const qsizetype at = moduleIndex(info.module);
        const Vba::MacroOptions options = at >= 0 ? Vba::macroOptions(vba.modules.at(at).code, info.procedure) : Vba::MacroOptions();
        out.append(QVariantMap{{QStringLiteral("name"), info.name}, {QStringLiteral("module"), info.module},
                               {QStringLiteral("procedure"), info.procedure}, {QStringLiteral("description"), options.description},
                               {QStringLiteral("shortcut"), options.shortcut.isNull() ? QString() : QString(options.shortcut)}});
    }
    // Excel's Macros dialog lists them by name.
    std::stable_sort(out.begin(), out.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value(QStringLiteral("name")).toString().compare(b.toMap().value(QStringLiteral("name")).toString(),
                                                                           Qt::CaseInsensitive) < 0;
    });
    m_listedFrom = vba.modules;
    m_listed = out;
    m_listValid = true;
    return out;
}

QVariantList CalcMacros::shortcuts() const
{
    QVariantList out;
    for (const QVariant &v : macroList()) {
        const QVariantMap m = v.toMap();
        const QString key = m.value(QStringLiteral("shortcut")).toString();
        if (key.isEmpty()) continue;
        const QString sequence = key.at(0).isUpper() ? QStringLiteral("Ctrl+Shift+%1").arg(key.toUpper()) : QStringLiteral("Ctrl+%1").arg(key.toUpper());
        out.append(QVariantMap{{QStringLiteral("sequence"), sequence}, {QStringLiteral("macro"), m.value(QStringLiteral("name"))}});
    }
    return out;
}

void CalcMacros::openEditor()
{
    if (m_current.isEmpty()) {
        const QVariantList list = modules();
        // Start on the first standard module, as VBE shows the code you wrote.
        for (const QVariant &v : list) {
            if (v.toMap().value(QStringLiteral("kind")).toString() == QLatin1String("standard")) {
                selectModule(v.toMap().value(QStringLiteral("name")).toString());
                break;
            }
        }
        if (m_current.isEmpty() && !list.isEmpty()) selectModule(list.first().toMap().value(QStringLiteral("name")).toString());
    }
    emit editorRequested();
}

void CalcMacros::loadEditor()
{
    const qsizetype at = moduleIndex(m_current);
    const QindaOffice::Calc::WorkbookVba &vba = workbook()->vba;
    QString shown;
    if (at >= 0) shown = vba.state == State::ReadOnly && vba.note.contains(QLatin1String("locked")) ? QString() : Vba::visibleCode(vba.modules.at(at).code);
    m_editorBaseline = shown;
    m_editor->setText(shown);
    highlightEditor();
}

void CalcMacros::selectModule(const QString &name)
{
    commitEditor();
    m_current = name;
    m_editorLine = 0;
    loadEditor();
    emit currentModuleChanged();
}

void CalcMacros::highlightEditor()
{
    QVariantList tokens;
    for (const Vba::Highlight &h : Vba::highlightModule(m_editor->text())) {
        tokens.append(QVariantMap{{QStringLiteral("start"), h.start}, {QStringLiteral("length"), h.length}, {QStringLiteral("kind"), h.kind}});
    }
    m_editor->publishSyntaxTokens(m_editor->revision(), tokens);
    // The current module's compile error, at its line.
    QVariantList diagnostics;
    const qsizetype at = moduleIndex(m_current);
    static const QRegularExpression where(QStringLiteral("^Compile error in (\\S+), line (\\d+): (.*)$"));
    const QRegularExpressionMatch m = where.match(m_compileError);
    if (at >= 0 && m.hasMatch() && m.captured(1).compare(m_current, Qt::CaseInsensitive) == 0) {
        const int line = visibleLine(workbook()->vba.modules.at(at).code, m.captured(2).toInt());
        const int start = m_editor->positionForLineColumn(line, 1);
        const int next = m_editor->positionForLineColumn(line + 1, 1);
        diagnostics.append(QVariantMap{{QStringLiteral("start"), qMax(0, start)},
                                       {QStringLiteral("length"), qMax(1, (next > start ? next - start : 1) - 1)},
                                       {QStringLiteral("severity"), QStringLiteral("error")},
                                       {QStringLiteral("message"), m.captured(3)}});
    }
    m_editor->publishDiagnostics(m_editor->revision(), diagnostics);
}

void CalcMacros::createProject()
{
    QindaOffice::Calc::Workbook *wb = workbook();
    if (wb->vba.present()) return;
    wb->vba = QindaOffice::Calc::WorkbookVba();
    wb->vba.state = State::Editable;
    if (wb->source.codeName.isEmpty()) wb->source.codeName = QStringLiteral("ThisWorkbook");
    wb->vba.modules.append({wb->source.codeName, Module::Kind::Document, Vba::newModuleCode(Vba::NewModuleKind::Workbook, wb->source.codeName)});
    for (qint32 s = 0; s < wb->sheetCount(); ++s) {
        QindaOffice::Calc::Sheet &sheet = wb->sheetAt(s);
        if (sheet.isChartSheet()) continue;
        QindaOffice::Calc::SheetSource source = sheet.source();
        if (source.codeName.isEmpty()) {
            for (int n = s + 1;; ++n) {
                const QString candidate = QStringLiteral("Sheet%1").arg(n);
                if (moduleIndex(candidate) < 0) {
                    source.codeName = candidate;
                    break;
                }
            }
            sheet.setSource(source);
        }
        wb->vba.modules.append({source.codeName, Module::Kind::Document, Vba::newModuleCode(Vba::NewModuleKind::Worksheet, source.codeName)});
    }
}

void CalcMacros::commitProject(const WorkbookSnapshot &before, const QString &undoText)
{
    workbook()->vba.edited = true;
    // contentChanged() reloads the session's code and announces it.
    m_host->spreadsheetDocument()->commitSnapshotStep(before, undoText);
    // Code the owner writes here runs without asking (D-131).
    setEnabled(true);
    if (!m_session) static_cast<void>(session());
}

bool CalcMacros::commitEditor()
{
    if (m_current.isEmpty() || m_running) return false;
    const QString text = m_editor->text();
    if (text == m_editorBaseline || editorReadOnly()) return false;
    const auto before = m_host->spreadsheetDocument()->snapshotNow();
    QindaOffice::Calc::Workbook *wb = workbook();
    createProject();
    qsizetype at = moduleIndex(m_current);
    if (at < 0 && m_current.startsWith(kVirtual)) {
        // The sheet's first code: its module (and code name) now.
        const qint32 index = wb->sheetIndex(m_current.mid(kVirtual.size()));
        if (index < 0) return false;
        QindaOffice::Calc::SheetSource source = wb->sheetAt(index).source();
        for (int n = index + 1; source.codeName.isEmpty() || moduleIndex(source.codeName) >= 0; ++n) source.codeName = QStringLiteral("Sheet%1").arg(n);
        wb->sheetAt(index).setSource(source);
        wb->vba.modules.append({source.codeName, Module::Kind::Document, Vba::newModuleCode(Vba::NewModuleKind::Worksheet, source.codeName)});
        m_current = source.codeName;
        at = wb->vba.modules.size() - 1;
    }
    if (at < 0) return false;
    Module &module = wb->vba.modules[at];
    module.code = Vba::mergeVisibleCode(module.code, text);
    m_editorBaseline = text;
    commitProject(*before, tr("Edit macro code"));
    highlightEditor();
    emit currentModuleChanged();
    return true;
}

QString CalcMacros::insertModule(const QString &kind)
{
    if (m_running) return {};
    const bool isClass = kind == QLatin1String("class");
    commitEditor();
    if (workbook()->vba.present() && workbook()->vba.state != State::Editable) {
        m_host->showStatusMessage(workbook()->vba.note, 8000);
        return {};
    }
    const auto before = m_host->spreadsheetDocument()->snapshotNow();
    createProject();
    QString name;
    for (int n = 1; name.isEmpty() || moduleIndex(name) >= 0; ++n) name = (isClass ? QStringLiteral("Class%1") : QStringLiteral("Module%1")).arg(n);
    workbook()->vba.modules.append({name, isClass ? Module::Kind::Class : Module::Kind::Standard,
                                    Vba::newModuleCode(isClass ? Vba::NewModuleKind::Class : Vba::NewModuleKind::Standard, name)});
    commitProject(*before, isClass ? tr("Insert class module") : tr("Insert module"));
    selectModule(name);
    return name;
}

QString CalcMacros::removeModule(const QString &name)
{
    const qsizetype at = moduleIndex(name);
    if (at < 0 || m_running) return tr("There is no module %1.").arg(name);
    const Module::Kind kind = workbook()->vba.modules.at(at).kind;
    if (kind == Module::Kind::Document) return tr("A workbook's or sheet's module cannot be removed.");
    if (kind == Module::Kind::Form) return tr("UserForms are kept as they are in QindaCalc.");
    if (workbook()->vba.state != State::Editable) return workbook()->vba.note;
    if (m_current.compare(name, Qt::CaseInsensitive) == 0) {
        m_current.clear();
        m_editorBaseline.clear();
        m_editor->setText(QString());
    }
    const auto before = m_host->spreadsheetDocument()->snapshotNow();
    workbook()->vba.modules.removeAt(at);
    commitProject(*before, tr("Remove module"));
    emit currentModuleChanged();
    return {};
}

void CalcMacros::clearImmediate()
{
    m_immediate.clear();
    emit immediateChanged();
}

QPair<QString, QString> CalcMacros::locateMacro(const QString &name) const
{
    for (const QVariant &v : macroList()) {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("name")).toString().compare(name, Qt::CaseInsensitive) == 0)
            return {m.value(QStringLiteral("module")).toString(), m.value(QStringLiteral("procedure")).toString()};
    }
    return {};
}

QString CalcMacros::deleteMacro(const QString &name)
{
    const auto [module, procedure] = locateMacro(name);
    const qsizetype at = moduleIndex(module);
    if (at < 0 || m_running) return tr("Cannot find the macro '%1'.").arg(name);
    if (workbook()->vba.state != State::Editable) return workbook()->vba.note;
    commitEditor();
    const auto before = m_host->spreadsheetDocument()->snapshotNow();
    Module &m = workbook()->vba.modules[at];
    m.code = Vba::withoutProcedure(m.code, procedure);
    commitProject(*before, tr("Delete macro"));
    if (m_current.compare(module, Qt::CaseInsensitive) == 0) loadEditor();
    return {};
}

QString CalcMacros::createMacro(const QString &name)
{
    static const QRegularExpression shape(QStringLiteral("^[A-Za-z][A-Za-z0-9_]{0,254}$"));
    if (!shape.match(name).hasMatch() || Vba::isKeyword(name.toUpper())) return tr("The macro name is not valid.");
    if (!locateMacro(name).first.isEmpty()) return tr("A macro named %1 already exists.").arg(name);
    if (workbook()->vba.present() && workbook()->vba.state != State::Editable) return workbook()->vba.note;
    commitEditor();
    QString target;
    for (const Module &m : workbook()->vba.modules) {
        if (m.kind == Module::Kind::Standard) {
            target = m.name;
            break;
        }
    }
    if (target.isEmpty()) target = insertModule(QStringLiteral("module"));
    const qsizetype at = moduleIndex(target);
    if (at < 0) return tr("The macro could not be created.");
    const auto before = m_host->spreadsheetDocument()->snapshotNow();
    Module &m = workbook()->vba.modules[at];
    m.code = Vba::withProcedure(m.code, QStringLiteral("Sub %1()\n\nEnd Sub\n").arg(name));
    commitProject(*before, tr("Create macro"));
    selectModule(target);
    m_editorLine = int(m_editor->text().split(QLatin1Char('\n')).size()) - 2;
    emit currentModuleChanged();
    emit editorRequested();
    return {};
}

QString CalcMacros::editMacro(const QString &name)
{
    const auto [module, procedure] = locateMacro(name);
    if (module.isEmpty()) return tr("Cannot find the macro '%1'.").arg(name);
    selectModule(module);
    const qsizetype at = moduleIndex(module);
    if (const auto lines = Vba::procedureLines(Vba::visibleCode(workbook()->vba.modules.at(at).code), procedure)) m_editorLine = lines->first + 1;
    emit currentModuleChanged();
    emit editorRequested();
    return {};
}

QVariantMap CalcMacros::macroOptions(const QString &name) const
{
    const auto [module, procedure] = locateMacro(name);
    const qsizetype at = moduleIndex(module);
    if (at < 0) return {};
    const Vba::MacroOptions options = Vba::macroOptions(workbook()->vba.modules.at(at).code, procedure);
    return {{QStringLiteral("name"), name}, {QStringLiteral("description"), options.description},
            {QStringLiteral("shortcut"), options.shortcut.isNull() ? QString() : QString(options.shortcut)}};
}

QString CalcMacros::setMacroOptions(const QString &name, const QString &shortcut, const QString &description)
{
    const auto [module, procedure] = locateMacro(name);
    const qsizetype at = moduleIndex(module);
    if (at < 0 || m_running) return tr("Cannot find the macro '%1'.").arg(name);
    if (shortcut.size() > 1 || (shortcut.size() == 1 && !shortcut.at(0).isLetter())) return tr("The shortcut key must be a letter.");
    if (workbook()->vba.state != State::Editable) return workbook()->vba.note;
    commitEditor();
    const auto before = m_host->spreadsheetDocument()->snapshotNow();
    Module &m = workbook()->vba.modules[at];
    m.code = Vba::withMacroOptions(m.code, procedure, Vba::MacroOptions{description, shortcut.isEmpty() ? QChar() : shortcut.at(0)});
    commitProject(*before, tr("Macro Options"));
    if (m_current.compare(module, Qt::CaseInsensitive) == 0) loadEditor();
    return {};
}

void CalcMacros::runFromEditor(int position)
{
    commitEditor();
    const QString text = m_editor->text().left(qMax(0, position));
    static const QRegularExpression declaration(
        QStringLiteral("^\\s*(?:Public\\s+|Private\\s+)?(?:Static\\s+)?Sub\\s+([A-Za-z_][A-Za-z0-9_]*)"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression ending(QStringLiteral("^\\s*End\\s+(Sub|Function|Property)\\b"), QRegularExpression::CaseInsensitiveOption);
    const QStringList before = text.split(QLatin1Char('\n'));
    QString procedure;
    for (qsizetype i = before.size() - 1; i >= 0; --i) {
        if (ending.match(before.at(i)).hasMatch() && i != before.size() - 1) break;
        const QRegularExpressionMatch m = declaration.match(before.at(i));
        if (m.hasMatch()) {
            procedure = m.captured(1);
            break;
        }
    }
    const qsizetype at = moduleIndex(m_current);
    if (procedure.isEmpty() || at < 0) {
        emit macrosRequested();
        return;
    }
    const QString name = workbook()->vba.modules.at(at).kind == Module::Kind::Standard ? procedure : m_current + QLatin1Char('.') + procedure;
    if (locateMacro(name).first.isEmpty()) {
        emit macrosRequested(); // a Sub with arguments, or a private one
        return;
    }
    const QString why = runMacro(name);
    if (!why.isEmpty()) m_host->showStatusMessage(why, 8000);
}

void CalcMacros::debugAt(const QString &module, int line)
{
    const qsizetype at = moduleIndex(module);
    if (at < 0) return;
    selectModule(workbook()->vba.modules.at(at).name);
    m_editorLine = visibleLine(workbook()->vba.modules.at(at).code, line);
    emit currentModuleChanged();
    emit editorRequested();
}

} // namespace QindaOffice::Apps::QindaCalc
