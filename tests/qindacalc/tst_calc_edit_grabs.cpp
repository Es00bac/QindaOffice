// SPDX-License-Identifier: GPL-3.0-or-later
// M106 (D-123): the gallery of everyday editing — the Paste gallery, Paste Special,
// AutoFill Options (button and menu), the Series dialog, Go To Special, Find All and
// grouped sheets, at 1280 and 520 px in the dark and the light chrome. Each screen is
// asserted to be on screen; QQO_GRAB_DIR saves the pixels for the reviewer.

#include "calc_edit_support.h"

#include "qindacalc/src/calc_editing.h"

#include <QClipboard>
#include <QGuiApplication>

using namespace CalcTest;
using namespace CalcTest::M78;
using namespace CalcTest::M106Edit;
namespace App = QindaOffice::Apps::QindaCalc;

namespace {

bool applyPreset(Scene &scene, const char *preset)
{
    QObject *theme = scene.engine.singletonInstance<QObject *>(QStringLiteral("QindaTK"), QStringLiteral("Theme"));
    bool applied = false;
    if (theme == nullptr
        || !QMetaObject::invokeMethod(theme, "applyPreset", Q_RETURN_ARG(bool, applied), Q_ARG(QString, QString::fromLatin1(preset)))) {
        return false;
    }
    QTest::qWait(250);
    return applied;
}

QString tag(const QSize &size, const char *preset)
{
    return QStringLiteral("%1-%2").arg(QLatin1String(preset) == QLatin1String("sloom-light") ? QStringLiteral("light") : QStringLiteral("dark"))
        .arg(size.width());
}

// Something to look at in the grid behind every screen.
void fillSheet(Scene &scene)
{
    const char *heads[] = {"Region", "Q1", "Q2", "Q3"};
    for (int c = 0; c < 4; ++c) {
        type(scene, 0, c, QString::fromLatin1(heads[c]));
    }
    const char *regions[] = {"North", "South", "East", "West", "Total"};
    for (int r = 0; r < 5; ++r) {
        type(scene, r + 1, 0, QString::fromLatin1(regions[r]));
        for (int c = 1; c < 4; ++c) {
            const QString col(QChar(char('A' + c)));
            type(scene, r + 1, c, r < 4 ? QString::number((r + 2) * (c + 3) * 7) : QStringLiteral("=SUM(%1%2:%1%3)").arg(col).arg(2).arg(5));
        }
    }
    scene.doc->undoStack()->clear();
}

QPoint centreOf(QQuickItem *item)
{
    return item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint();
}

// A menu entry of a popup: popups are QObject children of the window, not of its content item.
// `prefix` is menuItem_ for a menu built from the tree (MenuFromNode) and ribbonMenuItem_ for a
// ribbon dropdown.
bool menuEntryShown(Scene &scene, const char *prefix, const char *id)
{
    QObject *entry = scene.window->findChild<QObject *>(QString::fromLatin1(prefix) + QString::fromLatin1(id));
    return entry != nullptr && entry->property("visible").toBool();
}

void closeMenu(Scene &scene)
{
    QTest::keyClick(scene.window, Qt::Key_Escape);
    QTest::qWait(150);
}

} // namespace

class CalcEditGrabsTest final : public QObject {
    Q_OBJECT

private slots:
    void theScreensOfEverydayEditing_data()
    {
        QTest::addColumn<QSize>("size");
        QTest::addColumn<QString>("preset");
        QTest::newRow("dark 1280") << QSize(1280, 800) << QStringLiteral("sloom-dark");
        QTest::newRow("light 1280") << QSize(1280, 800) << QStringLiteral("sloom-light");
        QTest::newRow("dark 520") << QSize(520, 800) << QStringLiteral("sloom-dark");
        QTest::newRow("light 520") << QSize(520, 800) << QStringLiteral("sloom-light");
    }

    void theScreensOfEverydayEditing()
    {
        QFETCH(QSize, size);
        QFETCH(QString, preset);
        const QByteArray presetName = preset.toLatin1();
        const QString suffix = tag(size, presetName.constData());
        Scene scene(size);
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        QVERIFY(applyPreset(scene, presetName.constData()));
        fillSheet(scene);

        // ---- the Paste gallery (the chevron of Home ▸ Clipboard ▸ Paste) ----
        select(scene, 0, 0, 2, 1);
        trigger(scene, ActionId::kEditCopy);
        select(scene, 8, 0, 8, 0);
        QQuickItem *paste = scene.item(QStringLiteral("ribbonAction_editPasteAction"));
        QVERIFY(paste != nullptr);
        QQuickItem *chevron = findItem(paste, QStringLiteral("ribbonButtonMenuArea"));
        QVERIFY(chevron != nullptr);
        QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, centreOf(chevron));
        QTRY_VERIFY(menuEntryShown(scene, "ribbonMenuItem_", "calcPasteChoice_values"));
        QVERIFY(menuEntryShown(scene, "ribbonMenuItem_", "calcPasteChoice_transpose"));
        grab(scene, QStringLiteral("M106-paste-gallery-%1").arg(suffix));
        closeMenu(scene);

        // ---- Paste Special ----
        trigger(scene, ActionId::kCalcPasteSpecial);
        QVERIFY(dialogOpened(scene, "pasteSpecialDialog"));
        grab(scene, QStringLiteral("M106-paste-special-%1").arg(suffix));
        QVERIFY(answer(scene, "pasteSpecialDialog", false));

        // ---- AutoFill Options: the button, then its menu ----
        select(scene, 1, 1, 1, 1);
        scene.host.editing()->autoFillDragged({{1, 1}, {1, 1}}, {{1, 1}, {4, 1}}, true);
        QQuickItem *fillButton = scene.item(QStringLiteral("autoFillOptionsButton"));
        QVERIFY(fillButton != nullptr);
        QTRY_VERIFY(fillButton->isVisible());
        QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, centreOf(fillButton));
        QTRY_VERIFY(menuEntryShown(scene, "menuItem_", "calcFillOption_copy"));
        grab(scene, QStringLiteral("M106-autofill-options-%1").arg(suffix));
        closeMenu(scene);
        scene.doc->undoStack()->undo();

        // ---- the Series dialog ----
        select(scene, 1, 1, 5, 1);
        trigger(scene, ActionId::kCalcFillSeries);
        QVERIFY(dialogOpened(scene, "fillSeriesDialog"));
        grab(scene, QStringLiteral("M106-series-%1").arg(suffix));
        QVERIFY(answer(scene, "fillSeriesDialog", false));

        // ---- Go To (F5): the references typed and the names and previous ones to pick from ----
        scene.doc->defineName(QStringLiteral("Totals"), Calc::RangeRef{{}, Calc::CellRange{{5, 1}, {5, 3}}});
        QVERIFY(scene.host.editing()->goTo(QStringLiteral("B2:C3,E5")).isEmpty());
        select(scene, 0, 0, 0, 0);
        trigger(scene, ActionId::kCalcGoTo);
        QVERIFY(dialogOpened(scene, "goToDialog"));
        QVERIFY(setText(scene, "goToReference", QStringLiteral("Totals")));
        QTRY_VERIFY(scene.item(QStringLiteral("goToEntry_0")) != nullptr);
        grab(scene, QStringLiteral("M106-goto-%1").arg(suffix));
        QVERIFY(answer(scene, "goToDialog", true));
        QCOMPARE(scene.grid->areasText(), QStringLiteral("B6:D6"));

        // ---- Go To Special ----
        select(scene, 0, 0, 5, 3);
        trigger(scene, ActionId::kCalcGoToSpecial);
        QVERIFY(dialogOpened(scene, "goToSpecialDialog"));
        QObject *special = popup(scene, "goToSpecialDialog");
        special->setProperty("kind", 2); // Formulas: the Total row, with its type boxes shown
        grab(scene, QStringLiteral("M106-goto-special-%1").arg(suffix));
        QVERIFY(answer(scene, "goToSpecialDialog", true));
        QCOMPARE(scene.grid->selectionAreas().size(), 1);
        QCOMPARE(scene.grid->areasText(), QStringLiteral("B6:D6"));
        grab(scene, QStringLiteral("M106-goto-special-result-%1").arg(suffix));

        // ---- Find All ----
        select(scene, 0, 0, 0, 0);
        trigger(scene, ActionId::kEditFind);
        QVERIFY(dialogOpened(scene, "findReplaceDialog"));
        QObject *find = popup(scene, "findReplaceDialog");
        QVERIFY(setText(scene, "findWhat", QStringLiteral("o")));
        QVERIFY(QMetaObject::invokeMethod(find, "findAll"));
        QTRY_VERIFY(scene.item(QStringLiteral("findResult_0")) != nullptr && scene.item(QStringLiteral("findResult_0"))->isVisible());
        QVERIFY(find->property("results").toList().size() >= 3);
        grab(scene, QStringLiteral("M106-find-all-%1").arg(suffix));
        QVERIFY(answer(scene, "findReplaceDialog", false));

        // ---- grouped sheets: the tabs wear the group, the title says [Group] ----
        threeSheets(scene);
        scene.doc->setSheetGroup({0, 1});
        QTRY_VERIFY(scene.item(QStringLiteral("sheetGroupMark_1")) != nullptr && scene.item(QStringLiteral("sheetGroupMark_1"))->isVisible());
        QVERIFY(scene.host.title().contains(QStringLiteral("[Group]")));
        grab(scene, QStringLiteral("M106-grouped-sheets-%1").arg(suffix));
    }
};

CALC_TEST_MAIN(CalcEditGrabsTest)
#include "tst_calc_edit_grabs.moc"
