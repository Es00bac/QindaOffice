// SPDX-License-Identifier: GPL-3.0-or-later
// M114 (D-131): VBA projects. [MS-OVBA] compression against the
// specification's worked examples (3.2.1, 3.2.2) and a hand-worked one,
// round trips over chunk edges and incompressible data, refusals; the
// 2.4.3 data encryption; a project made from module sources, read back by
// readProject and listed by olefile; an Excel-shaped project (performance
// caches, __SRP_ streams, PROJECTCOMPATVERSION, a REFERENCECONTROL, a
// UserForm designer, PROJECTlk, [Workspace]) read, edited and written back
// as MS-OVBA tells a writer to; locked projects; refusals.

#include "cfb_reader.h"
#include "cfb_writer.h"
#include "ovba_compression.h"
#include "ovba_crypt.h"
#include "vba_dir.h"
#include "vba_project.h"
#include "vba_test_support.h"

#include <QRandomGenerator>

using namespace QindaOffice::Vba;
using QindaOffice::Cfb::CfbNode;
using QindaOffice::Cfb::CfbReader;

namespace {

QByteArray hex(const char *text)
{
    return QByteArray::fromHex(QByteArray(text).replace(' ', ""));
}

QByteArray decompressed(const QByteArray &container)
{
    QByteArray out;
    QString error;
    if (!ovbaDecompress(container, &out, &error)) qWarning() << error;
    return out;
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

void rec(QByteArray *out, quint16 id, const QByteArray &data)
{
    add16(out, id);
    add32(out, quint32(data.size()));
    out->append(data);
}

QByteArray u16le(const QString &s)
{
    QByteArray b;
    for (const QChar c : s) add16(&b, c.unicode());
    return b;
}

QByteArray le32(quint32 v)
{
    QByteArray b;
    add32(&b, v);
    return b;
}

// An Excel-shaped dir stream: PROJECTCOMPATVERSION, a REFERENCECONTROL
// (twiddled + extended parts), a doc string on Module1 and a performance
// cache in front of every module's source (textOffset).
QByteArray excelDir(const QList<std::tuple<QString, bool, quint32>> &modules, QByteArray *headOut)
{
    QByteArray d;
    rec(&d, 0x0001, le32(3));
    rec(&d, 0x004A, le32(0x00000002));
    rec(&d, 0x0002, le32(0x409));
    rec(&d, 0x0014, le32(0x409));
    QByteArray cp;
    add16(&cp, 1252);
    rec(&d, 0x0003, cp);
    rec(&d, 0x0004, "VBAProject");
    rec(&d, 0x0005, "");
    rec(&d, 0x0040, {});
    rec(&d, 0x0006, {});
    rec(&d, 0x003D, {});
    rec(&d, 0x0007, le32(0));
    rec(&d, 0x0008, le32(0));
    add16(&d, 0x0009);
    add32(&d, 4);
    add32(&d, 0x5A1B2C3D);
    add16(&d, 0x0011);
    rec(&d, 0x000C, {});
    rec(&d, 0x003C, {});
    rec(&d, 0x0016, "MSForms");
    rec(&d, 0x003E, u16le(QStringLiteral("MSForms")));
    QByteArray twiddled;
    const QByteArray libid = "*\\G{0D452EE1-E08F-101A-852E-02608C4D0BB4}#2.0#0#C:\\Windows\\system32\\FM20.DLL#Microsoft Forms 2.0 Object Library";
    add32(&twiddled, quint32(libid.size()));
    twiddled += libid;
    add32(&twiddled, 0);
    add16(&twiddled, 0);
    rec(&d, 0x002F, twiddled);
    QByteArray extended;
    add32(&extended, quint32(libid.size()));
    extended += libid;
    add32(&extended, 0);
    add16(&extended, 0);
    extended += QByteArray(16, '\x11');
    add32(&extended, 7);
    rec(&d, 0x0030, extended);
    *headOut = d;
    QByteArray count;
    add16(&count, quint16(modules.size()));
    rec(&d, 0x000F, count);
    QByteArray cookie;
    add16(&cookie, 0xFFFF);
    rec(&d, 0x0013, cookie);
    for (const auto &[name, procedural, offset] : modules) {
        rec(&d, 0x0019, name.toLatin1());
        rec(&d, 0x0047, u16le(name));
        rec(&d, 0x001A, name.toLatin1());
        rec(&d, 0x0032, u16le(name));
        const QByteArray doc = name == QLatin1String("Module1") ? QByteArray("Handy macros") : QByteArray();
        rec(&d, 0x001C, doc);
        rec(&d, 0x0048, u16le(QString::fromLatin1(doc)));
        rec(&d, 0x0031, le32(offset));
        rec(&d, 0x001E, le32(0));
        rec(&d, 0x002C, cookie);
        rec(&d, procedural ? 0x0021 : 0x0022, {});
        rec(&d, 0x002B, {});
    }
    rec(&d, 0x0010, {});
    return d;
}

// The source as Windows-1252 bytes with CRLF line ends (the test strings
// hold Latin-1 characters and the euro sign only).
QByteArray crlf(const QString &text)
{
    QString t = text;
    t.replace(QLatin1Char('\n'), QStringLiteral("\r\n"));
    QByteArray bytes;
    for (const QChar c : std::as_const(t)) bytes.append(c.unicode() == 0x20AC ? '\x80' : char(c.unicode()));
    return bytes;
}

const QString kThisWorkbook = QStringLiteral(
    "Attribute VB_Name = \"ThisWorkbook\"\nAttribute VB_Base = \"0{00020819-0000-0000-C000-000000000046}\"\n"
    "Attribute VB_GlobalNameSpace = False\nAttribute VB_Creatable = False\nAttribute VB_PredeclaredId = True\n"
    "Attribute VB_Exposed = True\nAttribute VB_TemplateDerived = False\nAttribute VB_Customizable = True\n"
    "Private Sub Workbook_Open()\n    Debug.Print \"open\"\nEnd Sub\n");
const QString kModule1 = QStringLiteral("Attribute VB_Name = \"Module1\"\nSub Hello()\n    MsgBox \"Caf\u00e9 \u20ac\"\nEnd Sub\n");
const QString kForm = QStringLiteral("VERSION 5.00\nBegin {C62A69F0-16DC-11CE-9E98-00AA00574A4F} UserForm1\n"
                                     "   Caption = \"UserForm1\"\nEnd\nAttribute VB_Name = \"UserForm1\"\n");
const QString kOld = QStringLiteral("Attribute VB_Name = \"Old\"\nSub Gone()\nEnd Sub\n");

QString projectText(bool lockedState)
{
    const QByteArray id = "{9E394C0B-697E-4AEE-9FA6-446F51FB30C3}";
    const quint32 state = lockedState ? 1 : 0;
    QByteArray cmg(4, '\0');
    cmg[0] = char(state);
    return QStringLiteral("ID=\"%1\"\r\nDocument=ThisWorkbook/&H00000000\r\nPackage={AC9F2F90-E877-11CE-9F68-00AA00574A4F}\r\n"
                          "Module=Module1\r\nBaseClass=UserForm1\r\nModule=Old\r\nName=\"VBAProject\"\r\nHelpContextID=\"0\"\r\n"
                          "VersionCompatible32=\"393222000\"\r\nCMG=\"%2\"\r\nDPB=\"%3\"\r\nGC=\"%4\"\r\n\r\n"
                          "[Host Extender Info]\r\n&H00000001={3832D640-CF90-11CF-8E43-00A0C911005A};VBE;&H00000000\r\n\r\n"
                          "[Workspace]\r\nThisWorkbook=0, 0, 0, 0, C\r\nModule1=26, 26, 1062, 609, \r\nOld=52, 52, 1088, 635, Z\r\n")
        .arg(QString::fromLatin1(id), QString::fromLatin1(ovbaEncrypt(0x08, id, cmg)),
             QString::fromLatin1(ovbaEncrypt(0x4C, id, QByteArray(1, '\0'))),
             QString::fromLatin1(ovbaEncrypt(0x93, id, QByteArray(1, '\xFF'))));
}

// The Excel-shaped source project and its dir head.
QByteArray excelProject(bool locked, QByteArray *head, CfbNode *treeOut = nullptr)
{
    const QList<std::tuple<QString, bool, quint32>> modules = {
        {QStringLiteral("ThisWorkbook"), false, 64}, {QStringLiteral("Module1"), true, 100},
        {QStringLiteral("UserForm1"), false, 32}, {QStringLiteral("Old"), true, 0}};
    const QByteArray dir = excelDir(modules, head);
    const auto stream = [](const QString &code, int cache) {
        return QByteArray(cache, '\x5A') + ovbaCompress(crlf(code));
    };
    CfbNode form = CfbNode::folder(QStringLiteral("UserForm1"), {CfbNode::stream(QStringLiteral("\x01" "CompObj"), "compobj"),
                                                                 CfbNode::stream(QStringLiteral("f"), "form-f"),
                                                                 CfbNode::stream(QStringLiteral("o"), "form-o")});
    form.clsid = hex("F0692AC6DC16CE119E9800AA00574A4F");
    CfbNode root = CfbNode::folder(QStringLiteral("Root Entry"), {
        CfbNode::folder(QStringLiteral("VBA"), {
            CfbNode::stream(QStringLiteral("_VBA_PROJECT"), hex("CC61B500000301") + QByteArray(300, '\x01')),
            CfbNode::stream(QStringLiteral("dir"), ovbaCompress(dir)),
            CfbNode::stream(QStringLiteral("ThisWorkbook"), stream(kThisWorkbook, 64)),
            CfbNode::stream(QStringLiteral("Module1"), stream(kModule1, 100)),
            CfbNode::stream(QStringLiteral("UserForm1"), stream(kForm, 32)),
            CfbNode::stream(QStringLiteral("Old"), stream(kOld, 0)),
            CfbNode::stream(QStringLiteral("__SRP_0"), "srp0"),
            CfbNode::stream(QStringLiteral("__SRP_1"), "srp1")}),
        CfbNode::stream(QStringLiteral("PROJECT"), projectText(locked).toLatin1()),
        CfbNode::stream(QStringLiteral("PROJECTwm"), "ThisWorkbook\0"),
        CfbNode::stream(QStringLiteral("PROJECTlk"), "license-data"),
        form});
    if (treeOut) *treeOut = root;
    QByteArray bin;
    QString error;
    if (!QindaOffice::Cfb::writeCompoundFile(root, &bin, &error)) qWarning() << error;
    return bin;
}

CfbNode treeOf(const QByteArray &bin)
{
    CfbReader reader;
    CfbNode root;
    QString error;
    if (!reader.open(bin, &error) || !QindaOffice::Cfb::readTree(reader, &root, &error)) qWarning() << error;
    return root;
}

} // namespace

class VbaProjectTest : public QObject {
    Q_OBJECT
private slots:
    void compressionVectors_data()
    {
        QTest::addColumn<QByteArray>("plain");
        QTest::addColumn<QByteArray>("container");
        // MS-OVBA 3.2.1 No Compression Example.
        QTest::newRow("3.2.1") << QByteArray("abcdefghijklmnopqrstuv.")
                               << hex("01 19 B0 00 61 62 63 64 65 66 67 68 00 69 6A 6B 6C 6D 6E 6F 70 00 71 72 73 74 75 76 2E");
        // MS-OVBA 3.2.2 Normal Compression Example.
        QTest::newRow("3.2.2") << QByteArray("#aaabcdefaaaaghijaaaaaklaaamnopqaaaaaaaaaaaarstuvwxyzaaa")
                               << hex("01 2F B0 00 23 61 61 61 62 63 64 65 82 66 00 70 61 67 68 69 6A 01 38 08 61 6B 6C 00 30 6D "
                                      "6E 6F 70 06 71 02 70 04 10 72 73 74 75 76 10 77 78 79 7A 00 3C");
        // Hand-worked from 2.4.1.3.19: a literal, then one copy token of
        // offset 1, length 14 (bit count 4: (1-1) << 12 | (14-3) = 0x000B).
        QTest::newRow("run") << QByteArray(15, 'a') << hex("01 03 B0 02 61 0B 00");
    }
    void compressionVectors()
    {
        QFETCH(QByteArray, plain);
        QFETCH(QByteArray, container);
        QCOMPARE(ovbaCompress(plain), container);
        QCOMPARE(decompressed(container), plain);
    }

    void compressionRoundTrips()
    {
        QString source;
        for (int i = 0; source.size() < 20000; ++i) {
            source += QStringLiteral("Sub Macro%1()\r\n    Range(\"A%1\").Value = %1 * 2\r\nEnd Sub\r\n").arg(i);
        }
        QList<QByteArray> inputs = {QByteArray(), QByteArray("x"), source.toLatin1().left(4095), source.toLatin1().left(4096),
                                    source.toLatin1().left(4097), source.toLatin1(), QByteArray(5000, '\0')};
        QByteArray noise(9000, '\0');
        QRandomGenerator random(3);
        for (char &c : noise) c = char(random.bounded(256));
        inputs.append(noise);
        for (const QByteArray &input : std::as_const(inputs)) {
            const QByteArray packed = ovbaCompress(input);
            QCOMPARE(decompressed(packed), input);
        }
        // Noise does not shrink: raw chunks (header 0x3FFF).
        const QByteArray packed = ovbaCompress(noise);
        QCOMPARE(quint8(packed.at(1)), quint8(0xFF));
        QCOMPARE(quint8(packed.at(2)), quint8(0x3F));
        QVERIFY(ovbaCompress(source.toLatin1()).size() < source.size() / 2);
    }

    void decompressionRefusals()
    {
        QByteArray out;
        QString error;
        QVERIFY(!ovbaDecompress(hex("02 03 B0 02 61 0B 00"), &out, &error)); // signature
        QVERIFY(!ovbaDecompress(hex("01 03 A0 02 61 0B 00"), &out, &error)); // chunk signature bits
        QVERIFY(!ovbaDecompress(hex("01 03 B0 01 0B 00"), &out, &error));    // copy before the chunk
        QVERIFY(error.contains(QLatin1String("before")));
        QVERIFY(!ovbaDecompress(hex("01 03 B0 02 61 0B"), &out, &error));    // truncated token
        QVERIFY(!ovbaDecompress(QByteArray(), &out, &error));
    }

    void encryption()
    {
        const QByteArray id = "{9E394C0B-697E-4AEE-9FA6-446F51FB30C3}";
        for (const quint8 seed : {quint8(0x00), quint8(0x02), quint8(0x06), quint8(0xFF), quint8(0x4C)}) {
            for (const QByteArray &data : {QByteArray(1, '\0'), QByteArray(4, '\0'), QByteArray(29, '\x7E'), QByteArray(1, '\xFF')}) {
                const QByteArray text = ovbaEncrypt(seed, id, data);
                QCOMPARE(text, text.toUpper());
                // Seed, version, key, (seed & 6) / 2 ignored bytes, length, data.
                QCOMPARE(text.size(), 2 * (3 + (seed & 6) / 2 + 4 + data.size()));
                QCOMPARE(ovbaDecrypt(text), std::optional<QByteArray>(data));
                QCOMPARE(ovbaDecrypt('"' + text + '"'), std::optional<QByteArray>(data));
            }
        }
        QVERIFY(!ovbaDecrypt("ZZ").has_value());
        QVERIFY(!ovbaDecrypt("0102").has_value());
        QVERIFY(!ovbaDecrypt(ovbaEncrypt(0x10, id, "abc").left(10)).has_value());
    }

    void newProjectRoundTrip();
    void excelShapedProject();
    void lockedProject();
    void refusals();
};

void VbaProjectTest::newProjectRoundTrip()
{
    Project project;
    project.modules = {
        Module{QStringLiteral("ThisWorkbook"), {}, ModuleKind::Document, kThisWorkbook, {}, 0, false, false},
        Module{QStringLiteral("Sheet1"), {}, ModuleKind::Document,
               QStringLiteral("Attribute VB_Name = \"Sheet1\"\nAttribute VB_Base = \"0{00020820-0000-0000-C000-000000000046}\"\n"), {}, 0, false, false},
        Module{QStringLiteral("Module1"), {}, ModuleKind::Standard, kModule1, {}, 0, false, false},
        Module{QStringLiteral("Class1"), {}, ModuleKind::Class,
               QStringLiteral("VERSION 1.0 CLASS\nBEGIN\n  MultiUse = -1  'True\nEND\nAttribute VB_Name = \"Class1\"\n"
                              "Public Value As Long\n"), {}, 0, false, false}};
    QByteArray bin;
    QString error;
    QVERIFY2(writeProject(project, {}, &bin, &error), qPrintable(error));
    Project back;
    bool writable = false;
    QVERIFY2(readProject(bin, &back, &error, &writable), qPrintable(error));
    QVERIFY(writable);
    QVERIFY(!back.locked);
    QCOMPARE(back.name, QStringLiteral("VBAProject"));
    QCOMPARE(back.codePage, quint16(1252));
    QCOMPARE(back.modules.size(), 4);
    for (qsizetype i = 0; i < project.modules.size(); ++i) {
        QCOMPARE(back.modules[i].name, project.modules[i].name);
        QCOMPARE(back.modules[i].kind, project.modules[i].kind);
        QCOMPARE(back.modules[i].code, project.modules[i].code);
        QCOMPARE(back.modules[i].streamName, project.modules[i].name);
    }
    // The streams MS-OVBA asks a writer for.
    const CfbNode tree = treeOf(bin);
    const CfbNode *vba = tree.child(QStringLiteral("VBA"));
    QVERIFY(vba);
    QCOMPARE(vba->child(QStringLiteral("_VBA_PROJECT"))->data, hex("CC 61 FF FF 00 00 00"));
    QCOMPARE(decompressed(vba->child(QStringLiteral("Module1"))->data), crlf(kModule1));
    QCOMPARE(decompressed(vba->child(QStringLiteral("Module1"))->data).count('\x80'), 1); // € in cp1252
    Detail::DirInfo dir;
    QVERIFY2(Detail::parseDir(decompressed(vba->child(QStringLiteral("dir"))->data), &dir, &error), qPrintable(error));
    QCOMPARE(dir.codePage, quint16(1252));
    QCOMPARE(dir.projectName, QByteArray("VBAProject"));
    QCOMPARE(dir.modules.size(), 4);
    QCOMPARE(dir.modules[2].procedural, true);
    QCOMPARE(dir.modules[3].procedural, false);
    QCOMPARE(dir.modules[2].textOffset, 0u);
    QVERIFY(dir.head.contains("stdole"));
    const QString text = QString::fromLatin1(tree.child(QStringLiteral("PROJECT"))->data);
    QVERIFY(text.startsWith(QLatin1String("ID=\"{")));
    for (const char *line : {"Document=ThisWorkbook/&H00000000", "Document=Sheet1/&H00000000", "Module=Module1", "Class=Class1",
                             "Name=\"VBAProject\"", "[Host Extender Info]"}) {
        QVERIFY2(text.contains(QLatin1String(line)), line);
    }
    const Detail::ProjectText parsed = Detail::parseProjectText(text);
    QVERIFY(!parsed.locked);
    QCOMPARE(parsed.kinds.value(QStringLiteral("CLASS1")), QStringLiteral("Class"));
    QCOMPARE(tree.child(QStringLiteral("PROJECTwm"))->data.left(14), QByteArray("ThisWorkbook\0T", 14));
    // An independent reader sees the same streams.
    QString why;
    const QStringList theirs = VbaTest::olefileListing(bin, &why);
    if (theirs.isEmpty() && VbaTest::olefileMissing(why)) QSKIP("python3 with olefile is not installed");
    QVERIFY2(theirs.contains(VbaTest::listingRow(QStringLiteral("VBA/_VBA_PROJECT"), hex("CC61FFFF000000"))), qPrintable(theirs.join('\n')));
    QVERIFY(theirs.contains(VbaTest::listingRow(QStringLiteral("PROJECT"), tree.child(QStringLiteral("PROJECT"))->data)));
    QCOMPARE(theirs.size(), 8); // four modules, dir, _VBA_PROJECT, PROJECT, PROJECTwm
}

void VbaProjectTest::excelShapedProject()
{
    QByteArray head;
    CfbNode sourceTree;
    const QByteArray source = excelProject(false, &head, &sourceTree);
    Project project;
    QString error;
    QVERIFY2(readProject(source, &project, &error), qPrintable(error));
    QCOMPARE(project.modules.size(), 4);
    QCOMPARE(project.modules[0].kind, ModuleKind::Document);
    QCOMPARE(project.modules[0].code, kThisWorkbook);
    QCOMPARE(project.modules[1].kind, ModuleKind::Standard);
    QCOMPARE(project.modules[1].code, kModule1); // the cache in front is skipped
    QCOMPARE(project.modules[1].docString, QStringLiteral("Handy macros"));
    QCOMPARE(project.modules[2].kind, ModuleKind::Form);
    QCOMPARE(project.modules[2].code, kForm);
    QVERIFY(!project.locked);

    // Edit: change Module1, drop Old, add Module2 and Class1.
    project.modules[1].code += QStringLiteral("Sub Added()\nEnd Sub\n");
    project.modules.removeAt(3);
    project.modules.append(Module{QStringLiteral("Module2"), {}, ModuleKind::Standard, QStringLiteral("Attribute VB_Name = \"Module2\"\n"), {}, 0, false, false});
    project.modules.append(Module{QStringLiteral("Class1"), {}, ModuleKind::Class, QStringLiteral("Attribute VB_Name = \"Class1\"\n"), {}, 0, false, false});
    QByteArray bin;
    QVERIFY2(writeProject(project, source, &bin, &error), qPrintable(error));
    Project back;
    QVERIFY2(readProject(bin, &back, &error), qPrintable(error));
    QCOMPARE(back.modules.size(), 5);
    for (qsizetype i = 0; i < project.modules.size(); ++i) {
        QCOMPARE(back.modules[i].name, project.modules[i].name);
        QCOMPARE(back.modules[i].kind, project.modules[i].kind);
        QCOMPARE(back.modules[i].code, project.modules[i].code);
    }
    QCOMPARE(back.modules[1].docString, QStringLiteral("Handy macros"));

    const CfbNode tree = treeOf(bin);
    const CfbNode *vba = tree.child(QStringLiteral("VBA"));
    QCOMPARE(vba->child(QStringLiteral("_VBA_PROJECT"))->data, hex("CC 61 FF FF 00 00 00"));
    QVERIFY(!vba->child(QStringLiteral("__SRP_0")));
    QVERIFY(!vba->child(QStringLiteral("__SRP_1")));
    QVERIFY(!vba->child(QStringLiteral("Old")));
    QVERIFY(vba->child(QStringLiteral("Module2")));
    // Kept as read: the designer storage (class id too), PROJECTlk.
    const CfbNode *form = tree.child(QStringLiteral("UserForm1"));
    QVERIFY(form && form->storage);
    QCOMPARE(form->clsid, sourceTree.child(QStringLiteral("UserForm1"))->clsid);
    QCOMPARE(form->child(QStringLiteral("f"))->data, QByteArray("form-f"));
    QCOMPARE(tree.child(QStringLiteral("PROJECTlk"))->data, QByteArray("license-data"));
    // The dir: project information and references byte for byte, every
    // module's source at offset 0.
    Detail::DirInfo dir;
    QVERIFY(Detail::parseDir(decompressed(vba->child(QStringLiteral("dir"))->data), &dir, &error));
    QCOMPARE(dir.head, head);
    for (const Detail::DirModule &m : std::as_const(dir.modules)) QCOMPARE(m.textOffset, 0u);
    QCOMPARE(decompressed(vba->child(QStringLiteral("Module1"))->data), crlf(project.modules[1].code));
    // PROJECT: module lines in module order after ID, the rest kept.
    const QString text = QString::fromLatin1(tree.child(QStringLiteral("PROJECT"))->data);
    const QString original = projectText(false);
    QVERIFY(text.contains(QLatin1String("ID=\"{9E394C0B-697E-4AEE-9FA6-446F51FB30C3}\"\r\nDocument=ThisWorkbook/&H00000000\r\n"
                                        "Module=Module1\r\nBaseClass=UserForm1\r\nModule=Module2\r\nClass=Class1\r\n"
                                        "Package={AC9F2F90-E877-11CE-9F68-00AA00574A4F}")));
    QVERIFY(!text.contains(QLatin1String("Module=Old")));
    QVERIFY(!text.contains(QLatin1String("Old=52")));
    QVERIFY(text.contains(QLatin1String("Module1=26, 26, 1062, 609, ")));
    for (const QString &key : {QStringLiteral("CMG="), QStringLiteral("DPB="), QStringLiteral("GC=")}) {
        const QString line = original.mid(original.indexOf(key)).section(QStringLiteral("\r\n"), 0, 0);
        QVERIFY2(text.contains(line), qPrintable(line));
    }
    QString why;
    const QStringList theirs = VbaTest::olefileListing(bin, &why);
    if (theirs.isEmpty() && VbaTest::olefileMissing(why)) QSKIP("python3 with olefile is not installed");
    QVERIFY(theirs.contains(VbaTest::listingRow(QStringLiteral("UserForm1/f"), "form-f")));
    QVERIFY(theirs.contains(VbaTest::listingRow(QStringLiteral("PROJECTlk"), "license-data")));
}

void VbaProjectTest::lockedProject()
{
    QByteArray head;
    Project project;
    QString error;
    QVERIFY2(readProject(excelProject(true, &head), &project, &error), qPrintable(error));
    QVERIFY(project.locked);
    QCOMPARE(project.modules.size(), 4);
}

void VbaProjectTest::refusals()
{
    QByteArray bin;
    QString error;
    Project bad;
    bad.modules = {Module{QStringLiteral("1st"), {}, ModuleKind::Standard, {}, {}, 0, false, false}};
    QVERIFY(!writeProject(bad, {}, &bin, &error));
    bad.modules = {Module{QStringLiteral("A"), {}, ModuleKind::Standard, {}, {}, 0, false, false},
                   Module{QStringLiteral("a"), {}, ModuleKind::Standard, {}, {}, 0, false, false}};
    QVERIFY(!writeProject(bad, {}, &bin, &error));
    QVERIFY(error.contains(QLatin1String("Two modules")));
    bad.modules = {Module{QStringLiteral("A"), {}, ModuleKind::Standard, QStringLiteral("' \u4E2D"), {}, 0, false, false}};
    QVERIFY(!writeProject(bad, {}, &bin, &error));
    QVERIFY(error.contains(QLatin1String("1252")));
    Project project;
    QVERIFY(!readProject(QByteArray("not a compound file"), &project, &error));
    CfbNode empty = CfbNode::folder(QStringLiteral("Root Entry"), {CfbNode::stream(QStringLiteral("x"), "y")});
    QVERIFY(QindaOffice::Cfb::writeCompoundFile(empty, &bin, &error));
    QVERIFY(!readProject(bin, &project, &error));
    QVERIFY(error.contains(QLatin1String("not a VBA project")));
    QVERIFY(isModuleName(QStringLiteral("Module_1")));
    QVERIFY(!isModuleName(QStringLiteral("_x")));
    QVERIFY(!isModuleName(QString(32, QLatin1Char('a'))));
}

QTEST_GUILESS_MAIN(VbaProjectTest)
#include "tst_vba_project.moc"
