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
    void turnSwapsTheSides();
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
    QVERIFY(find<QLabel>(dialog, "information")->text().size() > 2 * small.size());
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
