/*
 * SPDX-FileCopyrightText: 2027 The Krita iPadOS Port Contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "../ui/orchestration/KisTouchDialogStyle.h"

#include <QDialogButtonBox>
#include <QMessageBox>
#include <QLabel>
#include <QPushButton>
#include <QStyleFactory>
#include <QTest>

class KisTouchDialogStyleTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void initTestCase();
    void answersAreLargeAndHaveNoIcons();
    void defaultAnswerHasTheAccentColor();
    void focusDoesNotMakeAnotherAnswerTheMainOne();
    void otherButtonsKeepTheirSize();
    void modalDialogIsACardAboveADimmedWindow();
    void windowsThatAreNotModalAreNotDimmed();
};

void KisTouchDialogStyleTest::initTestCase()
{
    qApp->setStyle(new KisTouchDialogStyle(QStyleFactory::create(QStringLiteral("fusion"))));
}

void KisTouchDialogStyleTest::answersAreLargeAndHaveNoIcons()
{
    QMessageBox box(QMessageBox::Warning,
                    QStringLiteral("Title"),
                    QStringLiteral("Text"),
                    QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
    box.show();
    QVERIFY(QTest::qWaitForWindowExposed(&box));

    QVERIFY(box.iconPixmap().isNull());
    const QList<QAbstractButton *> buttons = box.buttons();
    QCOMPARE(buttons.size(), 3);
    for (const QAbstractButton *button : buttons) {
        QVERIFY(button->height() >= 44);
        QVERIFY(button->icon().isNull());
    }
}

void KisTouchDialogStyleTest::defaultAnswerHasTheAccentColor()
{
    QMessageBox box(QMessageBox::Warning,
                    QStringLiteral("Title"),
                    QStringLiteral("Text"),
                    QMessageBox::Save | QMessageBox::Cancel);
    box.setDefaultButton(QMessageBox::Save);
    box.show();
    QVERIFY(QTest::qWaitForWindowExposed(&box));

    const auto fill = [&box](QMessageBox::StandardButton answer) {
        const QImage image = box.button(answer)->grab().toImage();
        return image.pixelColor(image.width() / 2, image.height() / 8);
    };
    QCOMPARE(fill(QMessageBox::Save), QColor(10, 132, 255));
    QVERIFY(fill(QMessageBox::Cancel) != QColor(10, 132, 255));
}

void KisTouchDialogStyleTest::focusDoesNotMakeAnotherAnswerTheMainOne()
{
    QMessageBox box(QMessageBox::Warning,
                    QStringLiteral("Title"),
                    QStringLiteral("Text"),
                    QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
    box.setDefaultButton(QMessageBox::Save);
    box.show();
    QVERIFY(QTest::qWaitForWindowExposed(&box));

    auto *save = qobject_cast<QPushButton *>(box.button(QMessageBox::Save));
    auto *discard = qobject_cast<QPushButton *>(box.button(QMessageBox::Discard));
    discard->setFocus();
    QVERIFY(save->isDefault());
    QVERIFY(!discard->isDefault());
    QVERIFY(save->x() > discard->x());
    QVERIFY(save->x() > box.button(QMessageBox::Cancel)->x());
}

void KisTouchDialogStyleTest::otherButtonsKeepTheirSize()
{
    QPushButton button(QStringLiteral("OK"));
    const QSize styled = button.sizeHint();
    QScopedPointer<QStyle> fusion(QStyleFactory::create(QStringLiteral("fusion")));
    button.setStyle(fusion.data());
    QCOMPARE(styled, button.sizeHint());
}

namespace
{
QWidget *backdrop(const QWidget &window)
{
    return window.findChild<QWidget *>(QStringLiteral("touch-dialog-backdrop"), Qt::FindDirectChildrenOnly);
}
}

void KisTouchDialogStyleTest::modalDialogIsACardAboveADimmedWindow()
{
    QWidget window;
    window.resize(600, 400);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    {
        QDialog dialog(&window);
        dialog.ensurePolished();
        dialog.resize(300, 200);
        dialog.setModal(true);
        dialog.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dialog));

        QVERIFY(backdrop(window));
        QVERIFY(backdrop(window)->isVisible());
        QCOMPARE(backdrop(window)->geometry(), window.geometry());

        QImage image(dialog.size(), QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        dialog.render(&image, QPoint(), QRegion(), QWidget::DrawChildren);
        QCOMPARE(image.pixelColor(1, 1).alpha(), 0);
        QCOMPARE(image.pixelColor(150, 100), dialog.palette().color(QPalette::Window));

        dialog.hide();
        QVERIFY(!backdrop(window));
        dialog.show();
        QVERIFY(backdrop(window));
    }
    // A dialog that is destroyed while it is open must not leave the window dimmed.
    QVERIFY(!backdrop(window));
}

void KisTouchDialogStyleTest::windowsThatAreNotModalAreNotDimmed()
{
    QWidget window;
    window.show();
    QDialog dialog(&window);
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    QVERIFY(!backdrop(window));
}

QTEST_MAIN(KisTouchDialogStyleTest)

#include "KisTouchDialogStyleTest.moc"
