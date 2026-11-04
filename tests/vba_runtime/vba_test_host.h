// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// A VBA host for the runtime's tests (M114, D-131): Debug.Print lines are
// collected, MsgBox and InputBox answer from scripts, the checkpoint can
// ask the run to stop. No application objects.

#include "vba_interpreter.h"

#include <QtTest>

namespace VbaTest {

using namespace QindaOffice::Vba;

class TestHost : public Host {
public:
    std::shared_ptr<Object> globals() override { return m_globals; }
    bool constant(const QString &key, Value *out) const override
    {
        if (key == QLatin1String("XLUP")) {
            *out = Value::longValue(-4162);
            return true;
        }
        return false;
    }
    std::shared_ptr<Object> documentObject(const QString &) override { return nullptr; }
    int msgBox(const QString &prompt, int buttons, const QString &title) override
    {
        boxes.append(QStringLiteral("%1|%2|%3").arg(prompt).arg(buttons).arg(title));
        return answers.isEmpty() ? 1 : answers.takeFirst();
    }
    std::optional<QString> inputBox(const QString &prompt, const QString &, const QString &initial) override
    {
        boxes.append(prompt + QLatin1Char('|') + initial);
        if (inputs.isEmpty()) return std::nullopt;
        return inputs.takeFirst();
    }
    void debugPrint(const QString &line) override { printed.append(line); }
    void doEvents() override { ++events; }
    bool checkpoint() override
    {
        ++checkpoints;
        return stopAfter > 0 && checkpoints >= stopAfter;
    }

    QStringList printed;
    QStringList boxes;
    QList<int> answers;
    QStringList inputs;
    int events = 0;
    int checkpoints = 0;
    int stopAfter = 0;
    std::shared_ptr<Object> m_globals;
};

// Loads `code` as Module1 (plus `more` modules) and runs Main; the printed
// lines, or the error as "ERROR <n>: <text>".
inline QStringList run(const QString &code, const QList<Interpreter::Source> &more = {}, TestHost *hostOut = nullptr,
                       const QString &macro = QStringLiteral("Main"))
{
    TestHost local;
    TestHost &host = hostOut ? *hostOut : local;
    Interpreter vm(&host);
    QList<Interpreter::Source> sources{{QStringLiteral("Module1"), ModuleAst::Kind::Standard, code}};
    sources += more;
    QList<CompileError> errors;
    if (!vm.load(sources, &errors)) {
        return {QStringLiteral("COMPILE %1 line %2: %3").arg(errors.first().module).arg(errors.first().line).arg(errors.first().message)};
    }
    const RunResult result = vm.run(macro);
    QStringList out = host.printed;
    if (!result.ok) {
        out.append(result.stopped ? QStringLiteral("STOPPED: %1").arg(result.stopReason)
                                  : QStringLiteral("ERROR %1: %2").arg(result.errorNumber).arg(result.errorText));
    }
    return out;
}

} // namespace VbaTest
