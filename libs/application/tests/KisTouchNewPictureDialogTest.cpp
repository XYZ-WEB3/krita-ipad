/*
 * SPDX-FileCopyrightText: 2027 The Krita iPadOS Port Contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "../ui/workspace/KisTouchNewPictureDialog.h"

#include <QAbstractButton>
#include <QLabel>
#include <QLineEdit>
#include <QTest>

class KisTouchNewPictureDialogTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void offersTheLastPicture();
    void cardSetsSizeAndResolution();
    void typedSizeLeavesTheCards();
    void typedSizeLeavesTheResolutionOfAVideo();
    void turnSwapsTheSides();
    void turnedCardStaysChosen();
    void dialogFollowsItsWindow();
    void wrongSizeCannotBeCreated();
    void hugeSizeShowsAWarning();
    void allSettingsCloseTheDialog();

private:
    static constexpr qint64 MemoryLimit = 1024LL * 1024 * 1024;

    template<typename T = QAbstractButton>
    static T *find(const KisTouchNewPictureDialog &dialog, const char *name)
    {
        return dialog.findChild<T *>(QLatin1String("new-picture-") + QLatin1String(name));
    }
};

void KisTouchNewPictureDialogTest::offersTheLastPicture()
{
    KisTouchNewPictureDialog dialog({QSize(2480, 3508), 300, true}, QSize(2360, 1640), MemoryLimit);
    QCOMPARE(dialog.picture().size, QSize(2480, 3508));
    QVERIFY(dialog.picture().transparent);
    QVERIFY(find(dialog, "size-a4")->isChecked());
    QVERIFY(!find(dialog, "size-square")->isChecked());
    // KDE adds shortcut marks to the texts of buttons, which the cards would show.
    QVERIFY(find(dialog, "size-a4")->text().isEmpty());
    QVERIFY(!find(dialog, "size-a4")->accessibleName().isEmpty());
}

void KisTouchNewPictureDialogTest::cardSetsSizeAndResolution()
{
    KisTouchNewPictureDialog dialog({QSize(100, 200), 300, false}, QSize(2360, 1640), MemoryLimit);
    find(dialog, "size-screen")->click();
    QCOMPARE(dialog.picture().size, QSize(2360, 1640));
    QCOMPARE(dialog.picture().pixelsPerInch, 264.0);

    // A second tap keeps the choice.
    find(dialog, "size-screen")->click();
    QVERIFY(find(dialog, "size-screen")->isChecked());
    QVERIFY(!dialog.picture().transparent);
}

void KisTouchNewPictureDialogTest::typedSizeLeavesTheCards()
{
    KisTouchNewPictureDialog dialog({QSize(2048, 2048), 300, false}, QSize(2360, 1640), MemoryLimit);
    find<QLineEdit>(dialog, "width")->setText(QStringLiteral("1000"));
    QCOMPARE(dialog.picture().size, QSize(1000, 2048));
    QVERIFY(!find(dialog, "size-square")->isChecked());
}

void KisTouchNewPictureDialogTest::typedSizeLeavesTheResolutionOfAVideo()
{
    KisTouchNewPictureDialog dialog({QSize(1000, 1000), 300, false}, QSize(2360, 1640), MemoryLimit);
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    find(dialog, "size-hd")->click();
    QCOMPARE(dialog.picture().pixelsPerInch, 72.0);
    auto *width = find<QLineEdit>(dialog, "width");
    width->selectAll();
    QTest::keyClicks(width, QStringLiteral("2480"));
    QCOMPARE(dialog.picture().size, QSize(2480, 1080));
    QCOMPARE(dialog.picture().pixelsPerInch, 300.0);
}

void KisTouchNewPictureDialogTest::turnedCardStaysChosen()
{
    KisTouchNewPictureDialog dialog({QSize(2480, 3508), 300, false}, QSize(2360, 1640), MemoryLimit);
    find(dialog, "turn")->click();
    QCOMPARE(dialog.picture().size, QSize(3508, 2480));
    QVERIFY(find(dialog, "size-a4")->isChecked());
}

void KisTouchNewPictureDialogTest::dialogFollowsItsWindow()
{
    QWidget window;
    window.resize(1180, 820);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    // So large that the information has its longest text.
    KisTouchNewPictureDialog dialog({QSize(11811, 11811), 300, false}, QSize(2360, 1640), MemoryLimit, &window);
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    for (const QSize &size : {QSize(1180, 820), QSize(820, 1180), QSize(590, 820), QSize(393, 820), QSize(1180, 820)}) {
        window.resize(size);
        QTRY_COMPARE(window.size(), size);
        QTRY_VERIFY2(dialog.width() <= size.width() - 32 && dialog.height() <= size.height() - 32,
                     qPrintable(QStringLiteral("%1 x %2").arg(dialog.width()).arg(dialog.height())));
        QVERIFY(dialog.rect().contains(find(dialog, "create")->geometry().translated(find(dialog, "create")->parentWidget()->pos())));
        QVERIFY(dialog.rect().contains(find(dialog, "turn")->geometry()));
        for (const char *name : {"turn", "all-settings", "transparent"}) {
            QVERIFY2(find(dialog, name)->width() >= find(dialog, name)->sizeHint().width(), name);
        }
        const auto *information = find<QLabel>(dialog, "information");
        QVERIFY2(information->height() >= information->heightForWidth(information->width()),
                 qPrintable(QStringLiteral("%1 of %2 at %3").arg(information->height()).arg(information->heightForWidth(information->width())).arg(size.width())));
        for (const QLabel *label : dialog.findChildren<QLabel *>()) {
            QVERIFY2(!label->isVisible() || label->wordWrap() || label->width() >= label->sizeHint().width(), qPrintable(label->text()));
        }
    }
    QCOMPARE(dialog.width(), 760);
}

void KisTouchNewPictureDialogTest::turnSwapsTheSides()
{
    KisTouchNewPictureDialog dialog({QSize(1920, 1080), 72, false}, QSize(2360, 1640), MemoryLimit);
    find(dialog, "turn")->click();
    QCOMPARE(dialog.picture().size, QSize(1080, 1920));
    QVERIFY(find(dialog, "size-story")->isChecked());
}

void KisTouchNewPictureDialogTest::wrongSizeCannotBeCreated()
{
    KisTouchNewPictureDialog dialog({QSize(1920, 1080), 72, false}, QSize(2360, 1640), MemoryLimit);
    find<QLineEdit>(dialog, "width")->clear();
    QVERIFY(!find(dialog, "create")->isEnabled());
    find<QLineEdit>(dialog, "width")->setText(QStringLiteral("99999"));
    QVERIFY(!find(dialog, "create")->isEnabled());
    find<QLineEdit>(dialog, "width")->setText(QStringLiteral("800"));
    QVERIFY(find(dialog, "create")->isEnabled());
}

void KisTouchNewPictureDialogTest::hugeSizeShowsAWarning()
{
    KisTouchNewPictureDialog dialog({QSize(1920, 1080), 72, false}, QSize(2360, 1640), MemoryLimit);
    const QString small = find<QLabel>(dialog, "information")->text();
    find<QLineEdit>(dialog, "width")->setText(QStringLiteral("11811"));
    find<QLineEdit>(dialog, "height")->setText(QStringLiteral("11811"));
    QVERIFY(find<QLabel>(dialog, "information")->text().size() > small.size() + 40);
    QVERIFY(find(dialog, "create")->isEnabled());
}

void KisTouchNewPictureDialogTest::allSettingsCloseTheDialog()
{
    KisTouchNewPictureDialog dialog({QSize(1920, 1080), 72, false}, QSize(2360, 1640), MemoryLimit);
    dialog.show();
    QVERIFY(!dialog.allSettingsRequested());
    find(dialog, "all-settings")->click();
    QVERIFY(dialog.allSettingsRequested());
    QCOMPARE(dialog.result(), int(QDialog::Rejected));
    QVERIFY(!dialog.isVisible());
}

QTEST_MAIN(KisTouchNewPictureDialogTest)

#include "KisTouchNewPictureDialogTest.moc"
