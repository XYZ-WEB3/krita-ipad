/*
 * SPDX-FileCopyrightText: 2027 The Krita iPadOS Port Contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "KisIOSTouchColorWheel.h"
#include "KisIOSTouchCommandList.h"
#include "KisIOSTouchControls.h"

#include <QAction>
#include <QApplication>
#include <QImage>
#include <QLineEdit>
#include <QListView>
#include <QMenu>
#include <QSignalSpy>
#include <QTest>

using namespace KisIOSTouch;

class KisIOSTouchControlsTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void sliderFollowsTheDistanceOfTheDrag();
    void sliderStopsAtItsEnds();
    void rowSliderLeavesVerticalDragsToThePanel();
    void hiddenSliderEndsItsDrag();
    void buttonsAreLargeEnoughForAFinger();
    void everyGlyphDraws();
    void segmentsReportOnlyChanges();
    void chosenChipStaysChosen();
    void chipBarShowsThePanelBelow();
    void commandsAreFoundByNameAndPath();
    void menusOpenOneLevelAtATime();
    void disabledCommandsDoNotRun();
    void largeBrushKeepsItsRoundPreview();
    void captionKeepsTheTrackAbove();
    void wheelPicksHueAndShade();
    void blackKeepsTheHue();
    void swatchReportsItsColor();
    void quickMenuReportsTheTouchedItem();
    void choiceRowReportsOnlyChanges();
};

namespace
{
void drag(QWidget *widget, const QPoint &from, const QPoint &to)
{
    QTest::mousePress(widget, Qt::LeftButton, {}, from);
    const int steps = 10;
    for (int i = 1; i <= steps; ++i) {
        QTest::mouseMove(widget, from + (to - from) * i / steps);
    }
    QTest::mouseRelease(widget, Qt::LeftButton, {}, to);
}

int rowOf(const QListView *view, const QString &text)
{
    for (int row = 0; row < view->model()->rowCount(); ++row) {
        if (view->model()->index(row, 0).data().toString() == text) {
            return row;
        }
    }
    return -1;
}

void tapRow(QListView *view, int row)
{
    const QModelIndex index = view->model()->index(row, 0);
    QTest::mouseClick(view->viewport(), Qt::LeftButton, {}, view->visualRect(index).center());
}
}

void KisIOSTouchControlsTest::sliderFollowsTheDistanceOfTheDrag()
{
    TrackSlider slider(Qt::Vertical, QStringLiteral("Size"));
    slider.resize(44, 200);
    slider.setPosition(0.5);
    slider.show();
    QVERIFY(QTest::qWaitForWindowExposed(&slider));

    // A tap far from the current value does not change it.
    QTest::mouseClick(&slider, Qt::LeftButton, {}, QPoint(20, 5));
    QCOMPARE(slider.position(), 0.5);

    drag(&slider, QPoint(20, 150), QPoint(20, 110));
    QVERIFY(qAbs(slider.position() - 0.7) < 0.001);
}

void KisIOSTouchControlsTest::sliderStopsAtItsEnds()
{
    TrackSlider slider(Qt::Vertical, QStringLiteral("Size"));
    slider.resize(44, 200);
    slider.setPosition(0.9);
    slider.show();
    QVERIFY(QTest::qWaitForWindowExposed(&slider));

    drag(&slider, QPoint(20, 190), QPoint(20, 10));
    QCOMPARE(slider.position(), 1.0);

    slider.setPosition(qQNaN());
    QCOMPARE(slider.position(), 0.0);
}

void KisIOSTouchControlsTest::rowSliderLeavesVerticalDragsToThePanel()
{
    TrackSlider slider(Qt::Horizontal, QStringLiteral("Flow"));
    slider.resize(300, 42);
    slider.setPosition(0.5);
    slider.show();
    QVERIFY(QTest::qWaitForWindowExposed(&slider));

    QSignalSpy changes(&slider, &TrackSlider::positionChanged);
    drag(&slider, QPoint(100, 2), QPoint(102, 40));
    QCOMPARE(changes.count(), 0);

    drag(&slider, QPoint(100, 20), QPoint(200, 20));
    QVERIFY(changes.count() > 0);
    QVERIFY(slider.position() > 0.75);
}

void KisIOSTouchControlsTest::hiddenSliderEndsItsDrag()
{
    TrackSlider slider(Qt::Vertical, QStringLiteral("Size"));
    slider.resize(44, 200);
    slider.show();
    QVERIFY(QTest::qWaitForWindowExposed(&slider));

    QSignalSpy finished(&slider, &TrackSlider::dragFinished);
    QTest::mousePress(&slider, Qt::LeftButton, {}, QPoint(20, 100));
    QVERIFY(slider.isDragging());
    slider.hide();
    QVERIFY(!slider.isDragging());
    QCOMPARE(finished.count(), 1);
}

void KisIOSTouchControlsTest::buttonsAreLargeEnoughForAFinger()
{
    const IconButton icon(Glyph::Brush, QStringLiteral("Brush"));
    IconButton text(Glyph::Back, QStringLiteral("Gallery"));
    text.setLabel(QStringLiteral("A"));
    const Switch toggle(QStringLiteral("Size"));
    for (const QWidget *control : {static_cast<const QWidget *>(&icon),
                                   static_cast<const QWidget *>(&text),
                                   static_cast<const QWidget *>(&toggle)}) {
        QVERIFY(control->sizeHint().width() >= 44);
        QVERIFY(control->sizeHint().height() >= 44);
        QVERIFY(!control->accessibleName().isEmpty());
    }

    text.setLabel(QString(200, QLatin1Char('m')));
    text.setMaximumLabelWidth(100);
    QVERIFY(text.sizeHint().width() < 160);
}

void KisIOSTouchControlsTest::everyGlyphDraws()
{
    for (int i = int(Glyph::None) + 1; i <= int(Glyph::Expand); ++i) {
        const QImage image = glyphPixmap(Glyph(i), Qt::white, 24, 2.0).toImage();
        QCOMPARE(image.size(), QSize(48, 48));
        int painted = 0;
        for (int y = 0; y < image.height(); ++y) {
            for (int x = 0; x < image.width(); ++x) {
                painted += qAlpha(image.pixel(x, y)) > 128;
            }
        }
        QVERIFY2(painted > 20, qPrintable(QStringLiteral("glyph %1").arg(i)));
    }
}

void KisIOSTouchControlsTest::segmentsReportOnlyChanges()
{
    SegmentedControl control({QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("C")});
    control.resize(300, 44);
    control.show();
    QVERIFY(QTest::qWaitForWindowExposed(&control));

    QSignalSpy activated(&control, &SegmentedControl::activated);
    QTest::mouseClick(&control, Qt::LeftButton, {}, QPoint(20, 20));
    QCOMPARE(activated.count(), 0);
    QTest::mouseClick(&control, Qt::LeftButton, {}, QPoint(280, 20));
    QCOMPARE(activated.count(), 1);
    QCOMPARE(control.currentIndex(), 2);

    control.setCurrentIndex(-1);
    QCOMPARE(control.currentIndex(), -1);
    QCOMPARE(activated.count(), 1);
}

void KisIOSTouchControlsTest::chosenChipStaysChosen()
{
    ChipBar bar;
    bar.setChips({QStringLiteral("One"), QStringLiteral("Two")});
    bar.setCurrentIndex(0);
    bar.resize(300, 44);
    bar.show();
    QVERIFY(QTest::qWaitForWindowExposed(&bar));

    QSignalSpy activated(&bar, &ChipBar::activated);
    const QList<QAbstractButton *> chips = bar.widget()->findChildren<QAbstractButton *>();
    QCOMPARE(chips.size(), 2);
    QTest::mouseClick(chips.at(0), Qt::LeftButton);
    QVERIFY(chips.at(0)->isChecked());
    QCOMPARE(activated.count(), 0);

    QTest::mouseClick(chips.at(1), Qt::LeftButton);
    QVERIFY(chips.at(1)->isChecked());
    QVERIFY(!chips.at(0)->isChecked());
    QCOMPARE(activated.count(), 1);
}

void KisIOSTouchControlsTest::chipBarShowsThePanelBelow()
{
    Surface panel(Qt::black, 0);
    panel.resize(300, 60);
    auto *bar = new ChipBar(&panel);
    bar->setChips({QStringLiteral("One"), QStringLiteral("Two")});
    bar->setGeometry(0, 0, 300, 44);
    panel.show();
    QVERIFY(QTest::qWaitForWindowExposed(&panel));
    // The line above the pills belongs to the bar, but it draws nothing there.
    QCOMPARE(panel.grab().toImage().pixelColor(30, 2), QColor(Qt::black));
}

void KisIOSTouchControlsTest::commandsAreFoundByNameAndPath()
{
    QMenu file(QStringLiteral("&File"));
    QAction *save = file.addAction(QStringLiteral("&Save"));
    file.addSeparator();
    QMenu *exportMenu = file.addMenu(QStringLiteral("Export"));
    exportMenu->addAction(QStringLiteral("Black && White"));

    KisIOSTouchCommandList list(QStringLiteral("Search"), QStringLiteral("Nothing"));
    list.resize(300, 500);
    list.setMenus({file.menuAction()});
    list.show();
    QVERIFY(QTest::qWaitForWindowExposed(&list));
    QCOMPARE(list.view()->model()->rowCount(), 1);

    auto *search = list.findChild<QLineEdit *>();
    search->setText(QStringLiteral("export"));
    QVERIFY(rowOf(list.view(), QStringLiteral("Black & White")) >= 0);
    QCOMPARE(rowOf(list.view(), QStringLiteral("Save")), -1);
    search->setText(QStringLiteral("zzz"));
    QCOMPARE(list.view()->model()->rowCount(), 1);

    search->clear();
    QSignalSpy triggered(save, &QAction::triggered);
    QSignalSpy chosen(&list, &KisIOSTouchCommandList::commandChosen);
    tapRow(list.view(), rowOf(list.view(), QStringLiteral("File")));
    tapRow(list.view(), rowOf(list.view(), QStringLiteral("Save")));
    QCOMPARE(chosen.count(), 1);
    // The command runs after the tap, when the panel is already closed.
    QCOMPARE(triggered.count(), 0);
    QTRY_COMPARE(triggered.count(), 1);
}

void KisIOSTouchControlsTest::menusOpenOneLevelAtATime()
{
    QMenu file(QStringLiteral("&File"));
    file.addAction(QStringLiteral("&Save"));
    file.addMenu(QStringLiteral("Export"))->addAction(QStringLiteral("PNG"));
    QMenu view(QStringLiteral("&View"));
    view.addAction(QStringLiteral("Grid"));

    KisIOSTouchCommandList list(QStringLiteral("Search"), QStringLiteral("Nothing"));
    list.resize(300, 500);
    list.setMenus({file.menuAction(), view.menuAction()});
    list.show();
    QVERIFY(QTest::qWaitForWindowExposed(&list));

    // The list starts with the menus only.
    QCOMPARE(list.view()->model()->rowCount(), 2);
    tapRow(list.view(), rowOf(list.view(), QStringLiteral("File")));
    QVERIFY(rowOf(list.view(), QStringLiteral("Save")) > 0);
    QCOMPARE(rowOf(list.view(), QStringLiteral("PNG")), -1);
    QCOMPARE(rowOf(list.view(), QStringLiteral("Grid")), -1);

    tapRow(list.view(), rowOf(list.view(), QStringLiteral("Export")));
    QVERIFY(rowOf(list.view(), QStringLiteral("PNG")) > 0);

    // The first row goes back, one level each time.
    tapRow(list.view(), 0);
    QVERIFY(rowOf(list.view(), QStringLiteral("Save")) > 0);
    tapRow(list.view(), 0);
    QCOMPARE(list.view()->model()->rowCount(), 2);
}

void KisIOSTouchControlsTest::disabledCommandsDoNotRun()
{
    QMenu edit(QStringLiteral("Edit"));
    QAction *undo = edit.addAction(QStringLiteral("Undo"));
    undo->setEnabled(false);

    KisIOSTouchCommandList list(QStringLiteral("Search"), QStringLiteral("Nothing"));
    list.resize(300, 300);
    list.setMenus({edit.menuAction()});
    list.show();
    QVERIFY(QTest::qWaitForWindowExposed(&list));

    QSignalSpy chosen(&list, &KisIOSTouchCommandList::commandChosen);
    tapRow(list.view(), rowOf(list.view(), QStringLiteral("Edit")));
    tapRow(list.view(), rowOf(list.view(), QStringLiteral("Undo")));
    QCOMPARE(chosen.count(), 0);
}

void KisIOSTouchControlsTest::largeBrushKeepsItsRoundPreview()
{
    ValueBubble bubble;
    bubble.resize(bubble.sizeHint());
    bubble.setBrush(900, 1.0, QStringLiteral("900 px"));
    const QImage picture = bubble.grab().toImage().scaled(bubble.size());

    // The paper spans from 12 px at the sides and the top to 44 px above the bottom.
    const QPoint center(bubble.width() / 2, 12 + (bubble.height() - 56) / 2);
    QVERIFY(picture.pixelColor(center).lightness() < 40);
    QVERIFY(picture.pixelColor(center.x(), 14).lightness() > 230);
    QVERIFY(picture.pixelColor(22, 22).lightness() > 230);
}

void KisIOSTouchControlsTest::captionKeepsTheTrackAbove()
{
    TrackSlider slider(Qt::Vertical, QStringLiteral("Brush Size"));
    slider.setCaption(QStringLiteral("Size"));
    slider.resize(54, 232);
    slider.setPosition(0.5);
    slider.show();
    QVERIFY(QTest::qWaitForWindowExposed(&slider));

    // The track is 200 px high, so 50 px are a quarter of it.
    drag(&slider, QPoint(27, 150), QPoint(27, 100));
    QVERIFY(qAbs(slider.position() - 0.75) < 0.01);
}

void KisIOSTouchControlsTest::wheelPicksHueAndShade()
{
    ColorWheel wheel(QStringLiteral("Color"));
    wheel.resize(240, 240);
    wheel.setColor({0.0, 1.0, 1.0});
    wheel.show();
    QVERIFY(QTest::qWaitForWindowExposed(&wheel));
    QSignalSpy picked(&wheel, &ColorWheel::colorPicked);

    // The lowest point of the ring is a quarter of the way around it.
    QTest::mouseClick(&wheel, Qt::LeftButton, {}, QPoint(120, 232));
    QVERIFY(picked.count() > 0);
    QVERIFY(qAbs(wheel.color().hue - 0.25) < 0.01);
    QCOMPARE(wheel.color().saturation, 1.0);

    // The center has the same share of the hue, white and black.
    QTest::mouseClick(&wheel, Qt::LeftButton, {}, QPoint(120, 120));
    QVERIFY(qAbs(wheel.color().value - 2.0 / 3.0) < 0.02);
    QVERIFY(qAbs(wheel.color().saturation - 0.5) < 0.02);

    // The picture shows the color that a touch of the same place chooses.
    wheel.setColor({0.25, 1.0, 1.0});
    const QColor shown = wheel.grab().toImage().scaled(wheel.size()).pixelColor(120, 120);
    const QColor chosen = Hsv {0.25, 0.5, 2.0 / 3.0}.toColor();
    QVERIFY(qAbs(shown.red() - chosen.red()) < 8);
    QVERIFY(qAbs(shown.green() - chosen.green()) < 8);
    QVERIFY(qAbs(shown.blue() - chosen.blue()) < 8);
}

void KisIOSTouchControlsTest::blackKeepsTheHue()
{
    ColorWheel wheel(QStringLiteral("Color"));
    wheel.resize(240, 240);
    wheel.setColor({0.0, 0.8, 0.9});
    wheel.show();
    QVERIFY(QTest::qWaitForWindowExposed(&wheel));

    // The black corner of the triangle is up and to the left for a red hue.
    QTest::mousePress(&wheel, Qt::LeftButton, {}, QPoint(120, 120));
    QTest::mouseMove(&wheel, QPoint(40, 10));
    QTest::mouseRelease(&wheel, Qt::LeftButton, {}, QPoint(40, 10));
    QVERIFY(wheel.color().value < 0.02);
    QCOMPARE(wheel.color().hue, 0.0);
}

void KisIOSTouchControlsTest::swatchReportsItsColor()
{
    SwatchGrid grid(QStringLiteral("Recent"));
    grid.resize(308, 88);
    grid.setColors({Qt::red, Qt::green});
    grid.show();
    QVERIFY(QTest::qWaitForWindowExposed(&grid));

    QSignalSpy activated(&grid, &SwatchGrid::activated);
    QTest::mouseClick(&grid, Qt::LeftButton, {}, QPoint(66, 22));
    QCOMPARE(activated.count(), 1);
    QCOMPARE(activated.constFirst().constFirst().toInt(), 1);
    // An empty place has no color.
    QTest::mouseClick(&grid, Qt::LeftButton, {}, QPoint(200, 22));
    QCOMPARE(activated.count(), 1);
}

void KisIOSTouchControlsTest::quickMenuReportsTheTouchedItem()
{
    RadialMenu menu(QStringLiteral("Color"));
    menu.setItems({{QStringLiteral("Undo"), QImage(), Glyph::Undo, false},
                   {QStringLiteral("Eraser"), QImage(), Glyph::Eraser, true},
                   {QStringLiteral("Brush"), QImage(), Glyph::Brush, false},
                   {QStringLiteral("Eyedropper"), QImage(), Glyph::Sampler, false}});
    menu.show();
    QVERIFY(QTest::qWaitForWindowExposed(&menu));

    QSignalSpy activated(&menu, &RadialMenu::activated);
    for (int i = 0; i < 4; ++i) {
        const QPoint point = menu.itemCenter(i).toPoint();
        QVERIFY(!menu.wheel()->geometry().contains(point));
        QTest::mouseClick(&menu, Qt::LeftButton, {}, point);
        QCOMPARE(activated.count(), i + 1);
        QCOMPARE(activated.constLast().constFirst().toInt(), i);
    }
}

void KisIOSTouchControlsTest::choiceRowReportsOnlyChanges()
{
    ChoiceRow row(QStringLiteral("Squeeze"), {QStringLiteral("Undo"), QStringLiteral("Eraser")});
    row.resize(300, row.sizeHint().height());
    row.show();
    QVERIFY(QTest::qWaitForWindowExposed(&row));
    QSignalSpy activated(&row, &ChoiceRow::activated);

    for (const int option : {0, 1}) {
        QTest::mouseClick(&row, Qt::LeftButton);
        auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        QVERIFY(menu);
        QCOMPARE(menu->actions().size(), 2);
        QVERIFY(menu->actions().at(0)->isChecked());
        menu->actions().at(option)->trigger();
        menu->close();
        QCOMPARE(row.currentIndex(), option);
        QCOMPARE(activated.count(), option);
    }
}

QTEST_MAIN(KisIOSTouchControlsTest)

#include "KisIOSTouchControlsTest.moc"
