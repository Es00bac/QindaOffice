// SPDX-License-Identifier: GPL-3.0-or-later
#include "books_app_test_support.h"
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QProcessEnvironment>

using namespace BooksAppTest;
namespace {
QString s(const char *text) { return QString::fromLatin1(text); }
struct ClientResult { int code = -1; QJsonObject value; QByteArray output; };

struct NativeSession {
    // AF_UNIX paths have a small platform limit; keep the isolated runtime
    // path short even when QtTest's executable name is descriptive.
    QTemporaryDir dir{QDir::tempPath() + QStringLiteral("/qb-native-XXXXXX")};
    QProcess application;
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    QString error, socket;
    explicit NativeSession(const char *grant) {
        {
            BooksDocument document;
            BooksService books(&document);
            const auto created = books.createCompany(url(dir, s("company.qbooks")), {{s("name"), s("Transport Books")}}, s("general"));
            if (!ok(created)) { error = created[s("error")].toString(); return; }
        }
        for (const auto *name : {"CONFIG", "STATE", "CACHE", "DATA"}) {
            const auto key = s("XDG_") + s(name) + s("_HOME");
            environment.insert(key, dir.filePath(s(name).toLower()));
        }
        const auto runtime = dir.filePath(s("run"));
        QDir().mkpath(runtime);
        QFile::setPermissions(runtime, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        environment.insert(s("XDG_RUNTIME_DIR"), runtime);
        environment.insert(s("DBUS_SESSION_BUS_ADDRESS"), s("unix:path=/nonexistent-qindabooks-test-bus"));
        environment.insert(s("QT_QPA_PLATFORM"), s("offscreen"));
        environment.insert(s("QT_QUICK_BACKEND"), s("software"));
        environment.insert(s("QQO_BOOKS_SECRET_BACKEND"), s("memory"));
        application.setProcessEnvironment(environment);
        application.start(QStringLiteral(QQO_BOOKS_BINARY), {s(grant), dir.filePath(s("company.qbooks"))});
        if (!application.waitForStarted()) error = application.errorString();
        const auto endpoints = runtime + s("/qindatk-agent");
        const bool ready = QTest::qWaitFor([&] { return application.state() == QProcess::NotRunning ||
            !QDir(endpoints).entryList({s("*.sock")}, QDir::System | QDir::Files).isEmpty(); }, 10000);
        if (!ready || QDir(endpoints).entryList({s("*.sock")}, QDir::System | QDir::Files).isEmpty()) {
            error = s("Application did not create its endpoint: ") + QString::fromUtf8(application.readAllStandardError());
            return;
        }
        socket = endpoints + QLatin1Char('/') + QDir(endpoints).entryList({s("*.sock")}, QDir::System | QDir::Files).first();
    }
    ~NativeSession() {
        application.terminate();
        if (!application.waitForFinished(5000)) { application.kill(); application.waitForFinished(); }
    }
    ClientResult cli(const QStringList &arguments, const QByteArray &input = {}) const {
        QProcess process;
        process.setProcessEnvironment(environment);
        process.start(QStringLiteral(QQO_AGENT_CLI), QStringList{s("--socket"), socket} + arguments);
        if (!process.waitForStarted()) return {-1, {}, process.errorString().toUtf8()};
        process.write(input);
        process.closeWriteChannel();
        if (!process.waitForFinished(10000)) { process.kill(); process.waitForFinished(); return {-1, {}, {}}; }
        const auto output = process.readAllStandardOutput();
        return {process.exitCode(), QJsonDocument::fromJson(output).object(), output};
    }
};
} // namespace

class QindaBooksAgentTransportTest : public QObject {
    Q_OBJECT
private slots:
    void readLaunchWorksThroughCliAndMcpWithoutModelOrDesktop() {
        NativeSession session("--agent-read");
        QVERIFY2(session.error.isEmpty(), qPrintable(session.error));
        ClientResult docs;
        QTRY_VERIFY((docs = session.cli({s("documents")})).value[s("documents")].toArray().size() == 1);
        const auto id = docs.value[s("documents")].toArray()[0].toObject()[s("document_id")].toString();
        const auto inspect = session.cli({s("inspect"), id});
        QCOMPARE(inspect.code, 0);
        QCOMPARE(inspect.value[s("type")].toString(), s("books"));
        QCOMPARE(inspect.value[s("access")].toString(), s("read"));
        const auto revision = inspect.value[s("revision")].toString();
        QJsonObject call{{s("document_id"), id}, {s("action"), s("books.accounts")}, {s("arguments"), QJsonObject{}},
            {s("if_revision"), revision}, {s("request_id"), s("mcp-read")}};
        QByteArray input = QByteArrayLiteral("{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\"}\n");
        input += QJsonDocument(QJsonObject{{s("jsonrpc"), s("2.0")}, {s("id"), 2}, {s("method"), s("tools/call")},
            {s("params"), QJsonObject{{s("name"), s("qinda_invoke")}, {s("arguments"), call}}}}).toJson(QJsonDocument::Compact) + '\n';
        const auto mcp = session.cli({s("mcp")}, input);
        QCOMPARE(mcp.code, 0);
        const auto responses = mcp.output.trimmed().split('\n');
        QCOMPARE(responses.size(), 2);
        const auto result = QJsonDocument::fromJson(responses[1]).object()[s("result")].toObject()[s("structuredContent")].toObject();
        QCOMPARE(result[s("status")].toString(), s("completed"));
        QVERIFY(result[s("read_only")].toBool());
        QVERIFY(!result[s("result")].toArray().isEmpty());
        const auto denied = session.cli({s("invoke"), id, s("books.saveParty"), s("--args-file"), s("-"),
            s("--if-revision"), revision, s("--request-id"), s("denied")}, QByteArrayLiteral("{\"map\":{\"name\":\"Do not post\"}}"));
        QCOMPARE(denied.code, 1);
        QCOMPARE(denied.value[s("status")].toString(), s("read_only"));
    }

    void editLaunchCommitsAndRetriesThroughTheInstalledClient() {
        NativeSession session("--agent-edit");
        QVERIFY2(session.error.isEmpty(), qPrintable(session.error));
        ClientResult docs;
        QTRY_VERIFY((docs = session.cli({s("documents")})).value[s("documents")].toArray().size() == 1);
        const auto id = docs.value[s("documents")].toArray()[0].toObject()[s("document_id")].toString();
        const auto state = session.cli({s("inspect"), id}).value;
        QCOMPARE(state[s("access")].toString(), s("edit"));
        const QStringList args{s("invoke"), id, s("books.saveParty"), s("--args-file"), s("-"),
            s("--if-revision"), state[s("revision")].toString(), s("--request-id"), s("create-one")};
        const auto input = QByteArrayLiteral("{\"map\":{\"kind\":\"customer\",\"name\":\"CLI customer\"}}");
        const auto first = session.cli(args, input);
        QVERIFY2(first.code == 0, first.output.constData());
        const auto second = session.cli(args, input);
        QCOMPARE(second.code, 0);
        QVERIFY(second.value[s("replayed")].toBool());
        QCOMPARE(first.value[s("result")], second.value[s("result")]);
        const auto inspect = session.cli({s("inspect"), id}).value;
        const auto read = session.cli({s("invoke"), id, s("books.parties"), s("--args"), s("{\"kind\":\"customer\"}"),
            s("--if-revision"), inspect[s("revision")].toString(), s("--request-id"), s("read-after-write")});
        QCOMPARE(read.code, 0);
        QCOMPARE(read.value[s("result")].toArray().size(), 1);
        QCOMPARE(read.value[s("result")].toArray()[0].toObject()[s("name")].toString(), s("CLI customer"));
    }
};
BOOKS_APP_TEST_MAIN(QindaBooksAgentTransportTest)
#include "tst_qindabooks_agent_transport.moc"
