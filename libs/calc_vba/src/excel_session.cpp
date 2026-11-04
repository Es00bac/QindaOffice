// SPDX-License-Identifier: GPL-3.0-or-later
// The session (excel_session.h): the interpreter's host — Application's
// globals, the xl constants, the document modules' objects, MsgBox,
// InputBox, Debug.Print and the checkpoint through SessionUi — and runs,
// events and the user-defined functions.

#include "excel_functions.h"
#include "excel_objects.h"

namespace QindaOffice::CalcVba {

// A UserForm's module: its name stands for a form QindaCalc does not show.
class FormObject final : public Object {
public:
    explicit FormObject(QString name)
        : m_name(std::move(name))
    {
    }
    [[nodiscard]] QString typeName() const override { return m_name; }
    Value invoke(Vba::Interpreter &, const QString &, const Args &) override
    {
        Vba::refuse(QStringLiteral("UserForm %1 (UserForms are shown read-only in the Visual Basic editor)").arg(m_name));
    }
    void assign(Vba::Interpreter &vm, const QString &name, const Args &args, const Value &, bool) override
    {
        static_cast<void>(invoke(vm, name, args));
    }

private:
    QString m_name;
};

class SessionHost final : public Vba::Host {
public:
    explicit SessionHost(SessionState *st)
        : m_st(st)
    {
    }
    std::shared_ptr<Object> globals() override
    {
        if (!m_globals) m_globals = std::make_shared<ApplicationObject>(m_st->shared_from_this(), true);
        return m_globals;
    }
    bool constant(const QString &key, Value *out) const override { return excelConstant(key, out); }
    std::shared_ptr<Object> documentObject(const QString &moduleKey) override
    {
        if (moduleKey.compare(m_st->wb->source.codeName, Qt::CaseInsensitive) == 0 && !moduleKey.isEmpty())
            return m_st->workbookObject();
        for (qint32 i = 0; i < m_st->wb->sheetCount(); ++i) {
            if (m_st->wb->sheetAt(i).source().codeName.compare(moduleKey, Qt::CaseInsensitive) == 0)
                return m_st->sheetObject(&m_st->wb->sheetAt(i));
        }
        if (const Calc::VbaModuleSource *m = m_st->wb->vba.module(moduleKey); m && m->kind == Calc::VbaModuleSource::Kind::Form)
            return std::make_shared<FormObject>(m->name);
        return nullptr;
    }
    int msgBox(const QString &prompt, int buttons, const QString &title) override
    {
        if (m_st->readOnly) raise(1004, QStringLiteral("A function used in a cell cannot show a message"));
        return m_st->ui.msgBox ? m_st->ui.msgBox(prompt, buttons, title) : 1;
    }
    std::optional<QString> inputBox(const QString &prompt, const QString &title, const QString &initial) override
    {
        if (m_st->readOnly) raise(1004, QStringLiteral("A function used in a cell cannot ask for input"));
        return m_st->ui.inputBox ? m_st->ui.inputBox(prompt, title, initial) : std::nullopt;
    }
    void debugPrint(const QString &line) override
    {
        if (m_st->ui.immediate) m_st->ui.immediate(line);
    }
    void doEvents() override
    {
        if (m_st->ui.doEvents) m_st->ui.doEvents();
    }
    bool checkpoint() override { return m_st->ui.checkpoint && m_st->ui.checkpoint(); }

private:
    SessionState *m_st;
    std::shared_ptr<Object> m_globals;
};

ExcelSession::ExcelSession(Calc::Workbook *workbook, SessionUi ui)
    : m_state(std::make_shared<SessionState>())
{
    m_state->wb = workbook;
    m_state->ui = std::move(ui);
    m_state->host = std::make_unique<SessionHost>(m_state.get());
    m_state->vm = std::make_unique<Vba::Interpreter>(m_state->host.get());
}

ExcelSession::~ExcelSession()
{
    // AGENT-GUARD: objects in module variables hold the state; the
    // interpreter goes first so that cycle is broken.
    m_state->vm.reset();
    m_state->host.reset();
}

bool ExcelSession::loadProject(QList<Vba::CompileError> *errors)
{
    m_state->editRangeGrants.clear();
    m_state->userAccessObjects.clear();
    QList<Vba::Interpreter::Source> sources;
    for (const Calc::VbaModuleSource &m : m_state->wb->vba.modules) {
        Vba::ModuleAst::Kind kind = Vba::ModuleAst::Kind::Standard;
        if (m.kind == Calc::VbaModuleSource::Kind::Class) kind = Vba::ModuleAst::Kind::Class;
        if (m.kind == Calc::VbaModuleSource::Kind::Document) kind = Vba::ModuleAst::Kind::Document;
        if (m.kind == Calc::VbaModuleSource::Kind::Form) {
            // The form's name answers with a clear refusal; its code (the
            // controls' event handlers) does not run.
            sources.append({m.name, Vba::ModuleAst::Kind::Document, QString()});
            continue;
        }
        sources.append({m.name, kind, m.code});
    }
    return m_state->vm->load(sources, errors);
}

Vba::Interpreter &ExcelSession::interpreter()
{
    return *m_state->vm;
}

QList<Vba::MacroInfo> ExcelSession::macros() const
{
    return m_state->vm->macros();
}

void ExcelSession::setView(qint32 activeSheet, const Calc::CellRange &selection, const Calc::CellAddr &activeCell)
{
    m_state->activeSheet = qBound(qint32(0), activeSheet, qMax(0, m_state->wb->sheetCount() - 1));
    m_state->selection = selection.isValid() ? selection : Calc::CellRange{activeCell, activeCell};
    m_state->selectionAreas = {m_state->selection};
    m_state->activeCell = activeCell;
}

qint32 ExcelSession::activeSheet() const
{
    return m_state->activeSheet;
}

Calc::CellRange ExcelSession::selection() const
{
    return m_state->selection;
}
void ExcelSession::setSelectionAreas(const QList<Calc::CellRange> &areas)
{
    if (areas.isEmpty()) return;
    m_state->selectionAreas = unionAreas(areas);
    m_state->selection = m_state->selectionAreas.first();
}
QList<Calc::CellRange> ExcelSession::selectionAreas() const { return m_state->selectionAreas; }

Calc::CellAddr ExcelSession::activeCell() const
{
    return m_state->activeCell;
}

namespace {

// Puts back what lasts only for a run: Calculation and ScreenUpdating.
// Every top-level run (a macro, an event the window raises) starts here.
void beginRun(SessionState &st)
{
    st.pruneEditRangeGrants();
    st.changed = false;
    st.saved.reset();
}

void endRun(SessionState &st)
{
    if (st.manualCalc) {
        st.wb->endBatch();
        st.manualCalc = false;
    }
    st.screenUpdating = true;
}

} // namespace

Vba::RunResult ExcelSession::runMacro(const QString &name)
{
    beginRun(*m_state);
    const Vba::RunResult r = m_state->vm->run(name);
    endRun(*m_state);
    return r;
}

bool ExcelSession::hasHandler(qint32 sheet, const QString &procedure) const
{
    if (sheet < 0 || sheet >= m_state->wb->sheetCount()) return false;
    const QString module = m_state->wb->sheetAt(sheet).source().codeName;
    return !module.isEmpty() && m_state->vm->hasProcedure(module, procedure);
}

namespace {

bool fire(SessionState &st, const QString &module, const QString &procedure, const Args &args, Vba::RunResult *result)
{
    if (!st.enableEvents || module.isEmpty() || !st.vm->hasProcedure(module, procedure)) return false;
    Vba::RunResult local;
    Vba::RunResult &r = result ? *result : local;
    beginRun(st);
    r = st.vm->call(module, procedure, args);
    endRun(st);
    return true;
}

Vba::CallArg byRefBoolean(const std::shared_ptr<Vba::Variable> &var)
{
    var->type.base = Vba::VType::Boolean;
    var->value = Value::boolean(false);
    return Vba::CallArg{{}, var->value, false, var};
}

} // namespace

bool ExcelSession::fireWorkbookOpen(Vba::RunResult *result)
{
    bool ran = fire(*m_state, m_state->wb->source.codeName, QStringLiteral("Workbook_Open"), {}, result);
    // Auto_Open, the older form, in a standard module.
    const QString autoModule = m_state->vm->moduleOf(QStringLiteral("Auto_Open"));
    if (m_state->enableEvents && !autoModule.isEmpty() && (!ran || !result || result->ok)) {
        Vba::RunResult r = m_state->vm->call(autoModule, QStringLiteral("Auto_Open"), {});
        endRun(*m_state);
        if (result && (!ran || result->ok)) *result = r;
        ran = true;
    }
    return ran;
}

bool ExcelSession::fireBeforeSave(bool saveAsUi, bool *cancel, Vba::RunResult *result)
{
    auto cancelVar = std::make_shared<Vba::Variable>();
    const bool ran = fire(*m_state, m_state->wb->source.codeName, QStringLiteral("Workbook_BeforeSave"),
                          {Vba::CallArg{{}, Value::boolean(saveAsUi), false, nullptr}, byRefBoolean(cancelVar)}, result);
    if (cancel) *cancel = ran && cancelVar->value.toBool();
    return ran;
}

bool ExcelSession::fireBeforeClose(bool *cancel, Vba::RunResult *result)
{
    auto cancelVar = std::make_shared<Vba::Variable>();
    const bool ran = fire(*m_state, m_state->wb->source.codeName, QStringLiteral("Workbook_BeforeClose"), {byRefBoolean(cancelVar)}, result);
    if (cancel) *cancel = ran && cancelVar->value.toBool();
    return ran;
}

bool ExcelSession::fireSheetChange(qint32 sheet, const Calc::CellRange &range, Vba::RunResult *result)
{
    if (sheet < 0 || sheet >= m_state->wb->sheetCount()) return false;
    const Calc::Sheet *s = &m_state->wb->sheetAt(sheet);
    const Value target = Value::object(m_state->range(s, range));
    return fire(*m_state, s->source().codeName, QStringLiteral("Worksheet_Change"), {Vba::CallArg{{}, target, false, nullptr}}, result);
}

bool ExcelSession::fireSelectionChange(qint32 sheet, const Calc::CellRange &range, Vba::RunResult *result)
{
    return fireAreaSelectionChange(sheet, {range}, result);
}
bool ExcelSession::fireAreaSelectionChange(qint32 sheet, const QList<Calc::CellRange> &areas, Vba::RunResult *result)
{
    if (sheet < 0 || sheet >= m_state->wb->sheetCount()) return false;
    beginRun(*m_state);
    const bool ran = m_state->selectionChanged(&m_state->wb->sheetAt(sheet), areas, result);
    endRun(*m_state);
    return ran;
}

bool ExcelSession::fireSheetCalculate(qint32 sheet, Vba::RunResult *result)
{
    if (sheet < 0 || sheet >= m_state->wb->sheetCount()) return false;
    return fire(*m_state, m_state->wb->sheetAt(sheet).source().codeName, QStringLiteral("Worksheet_Calculate"), {}, result);
}

bool ExcelSession::enableEvents() const
{
    return m_state->enableEvents;
}

bool ExcelSession::screenUpdating() const
{
    return m_state->screenUpdating;
}

bool ExcelSession::changed() const
{
    return m_state->changed;
}

std::optional<SessionCut> ExcelSession::takePendingCut()
{
    if(!m_state->clip.cut) return std::nullopt;
    const auto clip=m_state->clip; m_state->clip={};
    const auto location=Calc::resolveRangeLocation(clip.revision,m_state->wb->rangeRevision(),{clip.sheetIdentity,{clip.range}});
    if(!location || location->areas.size()!=1) return std::nullopt;
    for(qint32 s=0;s<m_state->wb->sheetCount();++s) if(m_state->wb->sheetAt(s).identity()==location->sheet)
        return SessionCut{s,location->areas.first(),{}};
    return std::nullopt;
}

void ExcelSession::refreshProtectionState() { m_state->pruneEditRangeGrants(); }

void ExcelSession::resetChanged()
{
    beginRun(*m_state);
}

std::shared_ptr<Calc::UserFunctionProvider> ExcelSession::userFunctions(qint64 budgetMs)
{
    return std::make_shared<UdfProvider>(m_state, m_state->vm->userFunctions(), budgetMs);
}

QString ExcelSession::lastFunctionProblem() const
{
    return m_state->lastProblem;
}

} // namespace QindaOffice::CalcVba
