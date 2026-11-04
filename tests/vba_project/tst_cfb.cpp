// SPDX-License-Identifier: GPL-3.0-or-later
// M114 (D-131): the MS-CFB writer (cfb_writer.h). Every file it writes is
// read back by CfbReader (tree, names, class ids, bytes) and by python's
// olefile, an independent reader; a file big enough for DIFAT sectors;
// readTree → write → read keeps everything; invalid names are refused.

#include "cfb_reader.h"
#include "cfb_writer.h"
#include "vba_test_support.h"

#include <QRandomGenerator>

using namespace QindaOffice::Cfb;

namespace {

QByteArray pattern(qsizetype size, quint32 seed)
{
    QByteArray bytes(size, '\0');
    QRandomGenerator random(seed);
    for (char &c : bytes) c = char(random.bounded(256));
    return bytes;
}

// Every stream of the tree as "path<TAB>size<TAB>sha1", sorted.
QStringList listing(const CfbNode &node, const QString &prefix = {})
{
    QStringList rows;
    for (const CfbNode &child : node.children) {
        const QString path = prefix.isEmpty() ? child.name : prefix + QLatin1Char('/') + child.name;
        if (child.storage) {
            rows += listing(child, path);
        } else {
            rows.append(VbaTest::listingRow(path, child.data));
        }
    }
    rows.sort();
    return rows;
}

CfbNode sampleTree()
{
    CfbNode root = CfbNode::folder(QStringLiteral("Root Entry"));
    root.children = {
        CfbNode::stream(QStringLiteral("PROJECT"), QByteArrayLiteral("ID=\"{1}\"\r\n")),
        CfbNode::stream(QStringLiteral("empty"), QByteArray()),
        CfbNode::stream(QStringLiteral("Big"), pattern(9000, 7)),
        CfbNode::stream(QStringLiteral("Edge4096"), pattern(4096, 8)),
        CfbNode::stream(QStringLiteral("Edge4095"), pattern(4095, 9)),
        CfbNode::folder(QStringLiteral("VBA"),
                        {CfbNode::stream(QStringLiteral("dir"), pattern(700, 1)),
                         CfbNode::stream(QStringLiteral("Module1"), pattern(65, 2)),
                         CfbNode::stream(QStringLiteral("ThisWorkbook"), pattern(5000, 3))}),
        CfbNode::folder(QStringLiteral("UserForm1"), {CfbNode::stream(QStringLiteral("\x01" "CompObj"), pattern(97, 4)),
                                                      CfbNode::stream(QStringLiteral("f"), pattern(300, 5)),
                                                      CfbNode::stream(QStringLiteral("o"), pattern(10, 6))}),
    };
    root.children[6].clsid = QByteArray::fromHex("F0692AC6DC16CE119E9800AA00574A4F");
    root.children[6].stateBits = 0x10;
    // Enough entries for several directory sectors.
    CfbNode many = CfbNode::folder(QStringLiteral("Many"));
    for (int i = 0; i < 40; ++i) many.children.append(CfbNode::stream(QStringLiteral("s%1").arg(i), pattern(i * 17, quint32(100 + i))));
    root.children.append(many);
    return root;
}

void compareTrees(const CfbReader &reader, int storage, const CfbNode &node)
{
    QCOMPARE(reader.children(storage).size(), node.children.size());
    for (const CfbNode &child : node.children) {
        const int id = reader.child(storage, child.name);
        QVERIFY2(id >= 0, qPrintable(child.name));
        const CfbReader::Entry *entry = reader.entry(id);
        QCOMPARE(entry->name, child.name);
        if (child.storage) {
            QCOMPARE(entry->type, CfbReader::Entry::Storage);
            QCOMPARE(entry->clsid, child.clsid.isEmpty() ? QByteArray(16, '\0') : child.clsid);
            QCOMPARE(entry->stateBits, child.stateBits);
            compareTrees(reader, id, child);
        } else {
            QByteArray data;
            QString error;
            QVERIFY2(reader.read(id, &data, &error), qPrintable(error));
            QCOMPARE(data, child.data);
        }
    }
}

} // namespace

class CfbTest : public QObject {
    Q_OBJECT
private slots:
    void writeAndReadBack()
    {
        const CfbNode tree = sampleTree();
        QByteArray file;
        QString error;
        QVERIFY2(writeCompoundFile(tree, &file, &error), qPrintable(error));
        QCOMPARE(file.size() % 512, 0);
        CfbReader reader;
        QVERIFY2(reader.open(file, &error), qPrintable(error));
        QCOMPARE(reader.majorVersion(), 3);
        compareTrees(reader, reader.root(), tree);
        // Siblings are kept in MS-CFB order: in-order walk is sorted.
        const QList<int> kids = reader.children(reader.root());
        for (qsizetype i = 1; i < kids.size(); ++i) {
            const QString a = reader.entry(kids[i - 1])->name;
            const QString b = reader.entry(kids[i])->name;
            QVERIFY(a.size() < b.size() || (a.size() == b.size() && CfbReader::upperName(a) < CfbReader::upperName(b)));
        }
    }

    void olefileReadsWhatWeWrite()
    {
        const CfbNode tree = sampleTree();
        QByteArray file;
        QString error;
        QVERIFY2(writeCompoundFile(tree, &file, &error), qPrintable(error));
        QString why;
        const QStringList theirs = VbaTest::olefileListing(file, &why);
        if (theirs.isEmpty() && VbaTest::olefileMissing(why)) QSKIP("python3 with olefile is not installed");
        QVERIFY2(!theirs.isEmpty(), qPrintable(why));
        QCOMPARE(theirs, listing(tree));
    }

    void difatSizedFile()
    {
        // 8 MiB needs 129 FAT sectors: 109 in the header, the rest in DIFAT.
        CfbNode root = CfbNode::folder(QStringLiteral("Root Entry"));
        root.children = {CfbNode::stream(QStringLiteral("huge"), pattern(8 * 1024 * 1024, 42)),
                         CfbNode::stream(QStringLiteral("small"), QByteArrayLiteral("tiny"))};
        QByteArray file;
        QString error;
        QVERIFY2(writeCompoundFile(root, &file, &error), qPrintable(error));
        QVERIFY(quint32(quint8(file.at(0x48))) > 0); // DIFAT sectors used
        CfbReader reader;
        QVERIFY2(reader.open(file, &error), qPrintable(error));
        compareTrees(reader, reader.root(), root);
        QString why;
        const QStringList theirs = VbaTest::olefileListing(file, &why);
        if (theirs.isEmpty() && VbaTest::olefileMissing(why)) QSKIP("python3 with olefile is not installed");
        QCOMPARE(theirs, listing(root));
    }

    void readTreeRoundTrip()
    {
        const CfbNode tree = sampleTree();
        QByteArray file;
        QString error;
        QVERIFY(writeCompoundFile(tree, &file, &error));
        CfbReader reader;
        QVERIFY(reader.open(file, &error));
        CfbNode copy;
        QVERIFY2(readTree(reader, &copy, &error), qPrintable(error));
        QCOMPARE(listing(copy), listing(tree));
        QCOMPARE(copy.child(QStringLiteral("userform1"))->clsid, tree.child(QStringLiteral("UserForm1"))->clsid);
        QByteArray again;
        QByteArray twice;
        QVERIFY(writeCompoundFile(copy, &again, &error));
        QVERIFY(writeCompoundFile(copy, &twice, &error));
        QCOMPARE(again, twice); // deterministic
        // Edits through the node API.
        CfbNode *vba = copy.child(QStringLiteral("VBA"));
        QVERIFY(vba->removeChild(QStringLiteral("module1")));
        QVERIFY(!vba->removeChild(QStringLiteral("Module1")));
        vba->putChild(CfbNode::stream(QStringLiteral("dir"), QByteArrayLiteral("new")));
        QCOMPARE(vba->child(QStringLiteral("DIR"))->data, QByteArrayLiteral("new"));
    }

    void refusals()
    {
        QByteArray file;
        QString error;
        for (const QString &bad : {QString(), QStringLiteral("a/b"), QStringLiteral("a!b"), QString(32, QLatin1Char('x'))}) {
            CfbNode root = CfbNode::folder(QStringLiteral("Root Entry"), {CfbNode::stream(bad, QByteArrayLiteral("x"))});
            QVERIFY(!writeCompoundFile(root, &file, &error));
            QVERIFY(!error.isEmpty());
        }
        CfbNode twins = CfbNode::folder(QStringLiteral("Root Entry"),
                                        {CfbNode::stream(QStringLiteral("Same"), {}), CfbNode::stream(QStringLiteral("SAME"), {})});
        QVERIFY(!writeCompoundFile(twins, &file, &error));
        QVERIFY(error.contains(QLatin1String("Two entries")));
    }
};

QTEST_GUILESS_MAIN(CfbTest)
#include "tst_cfb.moc"
