// SPDX-License-Identifier: GPL-3.0-or-later
// Source lint for D-113: T.Dialog (Qt 6.11 QQuickDialog::done) emits
// accepted()/rejected() BEFORE it calls close(). A dialog that wants to stay
// up after its primary button and calls open() from its own onAccepted or
// onRejected handler, directly or through a function of the same file that
// the handler calls, gets a no-op that the close then undoes: the dialog
// vanishes, and an error it meant to show or the next step it meant to offer
// is lost (the owner's Gmail app password was never saved this way). The fix
// is Qt.callLater(<rootId>.open). This test scans every QML file under apps/
// and libs/ whose root object is a dialog and names each offending call.
// Handlers of nested objects (a FileDialog reopening its parent after it
// closed) are not in scope: only root-level handlers are read.

#include <QDirIterator>
#include <QFile>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QTest>

namespace {

// The index of the brace closing the one at `open`, or -1.
qsizetype closingBrace(const QString &s, qsizetype open)
{
    int depth = 0;
    for (qsizetype i = open; i < s.size(); ++i) {
        if (s.at(i) == QLatin1Char('{')) ++depth;
        else if (s.at(i) == QLatin1Char('}') && --depth == 0) return i;
    }
    return -1;
}

struct Span {
    qsizetype begin = 0;
    qsizetype end = 0;
};

QStringList offences(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {path + QStringLiteral(": unreadable")};
    const QString s = QString::fromUtf8(file.readAll());
    static const QRegularExpression root(QStringLiteral("^(Tk\\.Dialog|\\w*Dialog)\\s*\\{"),
                                         QRegularExpression::MultilineOption);
    static const QRegularExpression rootId(QStringLiteral("^    id:\\s*(\\w+)"), QRegularExpression::MultilineOption);
    if (!root.match(s).hasMatch()) return {};
    const QString id = rootId.match(s).captured(1);

    // Root-level functions, by name.
    QHash<QString, Span> functions;
    static const QRegularExpression function(QStringLiteral("^    function\\s+(\\w+)\\s*\\([^)]*\\)\\s*\\{"),
                                             QRegularExpression::MultilineOption);
    for (auto it = function.globalMatch(s); it.hasNext();) {
        const auto m = it.next();
        const qsizetype brace = m.capturedEnd() - 1;
        functions.insert(m.captured(1), {brace, closingBrace(s, brace)});
    }
    // Root-level onAccepted / onRejected bodies, and the functions they call.
    QList<Span> spans;
    static const QRegularExpression handler(QStringLiteral("^    on(Accepted|Rejected)\\s*:\\s*"),
                                            QRegularExpression::MultilineOption);
    for (auto it = handler.globalMatch(s); it.hasNext();) {
        const qsizetype begin = it.next().capturedEnd();
        const qsizetype end = s.at(begin) == QLatin1Char('{') ? closingBrace(s, begin) : s.indexOf(QLatin1Char('\n'), begin);
        spans.append({begin, end});
        const QString body = s.mid(begin, end - begin);
        for (auto f = functions.cbegin(); f != functions.cend(); ++f) {
            if (body.contains(QRegularExpression(QStringLiteral("(?<![\\w.])") + f.key() + QStringLiteral("\\("))))
                spans.append(f.value());
        }
    }
    QStringList found;
    static const QRegularExpression call(QStringLiteral("(?<![\\w.])(?:(\\w+)\\.)?open\\(\\)"));
    for (const Span &span : std::as_const(spans)) {
        const QString text = s.mid(span.begin, span.end - span.begin);
        for (auto it = call.globalMatch(text); it.hasNext();) {
            const auto m = it.next();
            if (!m.captured(1).isEmpty() && m.captured(1) != id) continue;   // another object's open()
            const qsizetype at = span.begin + m.capturedStart();
            const qsizetype lineStart = s.lastIndexOf(QLatin1Char('\n'), at) + 1;
            const QString before = s.mid(lineStart, at - lineStart);
            if (before.contains(QStringLiteral("//"))) continue;            // a comment
            if (before.contains(QStringLiteral("callLater("))) continue;    // already deferred
            found.append(QStringLiteral("%1:%2: %3").arg(path).arg(s.left(at).count(QLatin1Char('\n')) + 1)
                             .arg(s.mid(lineStart, s.indexOf(QLatin1Char('\n'), at) - lineStart).trimmed()));
        }
    }
    return found;
}

} // namespace

class TestDialogReopenLint : public QObject {
    Q_OBJECT

private slots:
    void detectsTheDefect()
    {
        // The scanner itself: a bare reopen is caught, the deferred one,
        // another object's open() and a nested handler are not.
        QTemporaryDir dir;
        QFile probe(dir.filePath(QStringLiteral("ProbeDialog.qml")));
        QVERIFY(probe.open(QIODevice::WriteOnly));
        probe.write("Tk.Dialog {\n    id: dialog\n    function save() { if (bad) open(); return 1 }\n"
                    "    onAccepted: { save(); Qt.callLater(dialog.open); fileDialog.open() }\n"
                    "    onRejected: dialog.open()\n"
                    "    FileDialog {\n        onRejected: dialog.open()\n    }\n}\n");
        probe.close();
        const QStringList found = offences(probe.fileName());
        QCOMPARE(found.size(), 2);
        QVERIFY(found.at(0).contains(QStringLiteral(":5:")) || found.at(1).contains(QStringLiteral(":5:")));
        QVERIFY(found.at(0).contains(QStringLiteral(":3:")) || found.at(1).contains(QStringLiteral(":3:")));
    }

    void noDialogReopensInsideItsOwnHandler()
    {
        QStringList found;
        int scanned = 0;
        for (const char *tree : {"apps", "libs"}) {
            QDirIterator it(QStringLiteral(QQO_SOURCE_DIR "/") + QLatin1String(tree), {QStringLiteral("*.qml")},
                            QDir::Files, QDirIterator::Subdirectories);
            while (it.hasNext()) {
                found += offences(it.next());
                ++scanned;
            }
        }
        QVERIFY(scanned > 100);
        QVERIFY2(found.isEmpty(), qPrintable(QStringLiteral("Use Qt.callLater(<rootId>.open) (D-113):\n")
                                             + found.join(QLatin1Char('\n'))));
    }
};

QTEST_GUILESS_MAIN(TestDialogReopenLint)

#include "tst_dialog_reopen_lint.moc"
