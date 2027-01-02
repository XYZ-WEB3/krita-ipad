/*
 * SPDX-FileCopyrightText: 2027 The Krita iPadOS Port Contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "KisIOSTouchControls.h"
#include "KisIOSTouchToolOptions.h"

#include <KisOptionButtonStrip.h>
#include <KisOptionCollectionWidget.h>
#include <KoGroupButton.h>
#include <kis_slider_spin_box.h>

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalSpy>
#include <QSpinBox>
#include <QTest>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>

using namespace KisIOSTouch;

class KisIOSTouchToolOptionsTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void sliderWorksOnTheOptionOfTheTool();
    void sliderWithoutUsualRangeShowsTheWholeRange();
    void switchClicksTheCheckBox();
    void dialogButtonsDoNotScroll();
    void stripChoosesAButton();
    void optionHiddenByTheToolStaysHidden();
    void secondaryOptionsWaitForATap();
    void listFilledLaterIsShown();
    void numberIsCommittedAfterAStep();
    void unknownControlLeavesTheCompleteOptions();
    void controlsOutliveTheTool();
};

namespace
{
template<typename T>
T *shown(const QWidget &options)
{
    const QList<T *> found = options.findChildren<T *>();
    for (T *widget : found) {
        if (widget->isVisibleTo(&options)) {
            return widget;
        }
    }
    return nullptr;
}
}

void KisIOSTouchToolOptionsTest::sliderWorksOnTheOptionOfTheTool()
{
    KisOptionCollectionWidget tool;
    auto *grow = new KisSliderSpinBox;
    grow->setPrefix(QStringLiteral("Grow: "));
    grow->setSuffix(QStringLiteral(" px"));
    grow->setRange(-400, 400);
    grow->setSoftRange(-40, 40);
    tool.appendWidget(QStringLiteral("grow"), grow);

    KisIOSTouchToolOptions options;
    options.setOptionWidgets({&tool});
    auto *slider = shown<TrackSlider>(options);
    QVERIFY(slider);
    QCOMPARE(slider->accessibleName(), QStringLiteral("Grow"));
    QCOMPARE(slider->position(), 0.5);

    QSignalSpy changes(grow, &QSpinBox::valueChanged);
    Q_EMIT slider->positionChanged(1.0);
    QCOMPARE(grow->value(), 40);
    QCOMPARE(changes.size(), 1);

    grow->setValue(-40);
    QCOMPARE(slider->position(), 0.0);
    // A value outside of the usual range stays as it is.
    grow->setValue(300);
    QCOMPARE(slider->position(), 1.0);
    QCOMPARE(grow->value(), 300);
    QVERIFY(options.isComplete());
}

void KisIOSTouchToolOptionsTest::sliderWithoutUsualRangeShowsTheWholeRange()
{
    KisOptionCollectionWidget tool;
    auto *threshold = new KisSliderSpinBox;
    threshold->setPrefix(QStringLiteral("Threshold: "));
    threshold->setRange(0, 100);
    threshold->setValue(25);
    tool.appendWidget(QStringLiteral("threshold"), threshold);
    auto *scale = new KisDoubleSliderSpinBox;
    scale->setPrefix(QStringLiteral("Scale: "));
    scale->setRange(0.0, 10000.0, 2);
    scale->setExponentRatio(2.0);
    scale->setValue(2500.0);
    tool.appendWidget(QStringLiteral("scale"), scale);

    KisIOSTouchToolOptions options;
    options.setOptionWidgets({&tool});
    const QList<TrackSlider *> sliders = options.findChildren<TrackSlider *>();
    QCOMPARE(sliders.size(), 2);
    QCOMPARE(sliders.at(0)->position(), 0.25);
    Q_EMIT sliders.at(0)->positionChanged(0.5);
    QCOMPARE(threshold->value(), 50);
    QCOMPARE(sliders.at(1)->position(), 0.5);
    Q_EMIT sliders.at(1)->positionChanged(0.1);
    QCOMPARE(scale->value(), 100.0);
}

void KisIOSTouchToolOptionsTest::dialogButtonsDoNotScroll()
{
    QWidget tool;
    auto *layout = new QVBoxLayout(&tool);
    layout->addWidget(new QCheckBox(QStringLiteral("Smooth")));
    auto *box = new QDialogButtonBox(QDialogButtonBox::Apply | QDialogButtonBox::Reset);
    layout->addWidget(box);
    QPushButton *apply = box->button(QDialogButtonBox::Apply);
    apply->setText(QStringLiteral("Done"));
    KisIOSTouchToolOptions options;
    options.setOptionWidgets({&tool});

    const QList<WideButton *> buttons = options.findChildren<WideButton *>();
    const auto done = std::find_if(buttons.cbegin(), buttons.cend(), [](const WideButton *button) {
        return button->accessibleName() == QStringLiteral("Done") || button->text() == QStringLiteral("Done");
    });
    QVERIFY(done != buttons.cend());
    QVERIFY((*done)->isVisibleTo(&options));
    QVERIFY(!options.findChild<QScrollArea *>()->isAncestorOf(*done));
    QSignalSpy clicks(apply, &QAbstractButton::clicked);
    (*done)->click();
    QCOMPARE(clicks.size(), 1);
}

void KisIOSTouchToolOptionsTest::switchClicksTheCheckBox()
{
    KisOptionCollectionWidget tool;
    auto *box = new QCheckBox(QStringLiteral("&Smooth"));
    tool.appendWidget(QStringLiteral("box"), box);
    KisIOSTouchToolOptions options;
    options.setOptionWidgets({&tool});
    auto *control = shown<Switch>(options);
    QVERIFY(control);
    QCOMPARE(control->accessibleName(), QStringLiteral("Smooth"));

    QSignalSpy clicks(box, &QAbstractButton::clicked);
    control->click();
    QVERIFY(box->isChecked());
    QCOMPARE(clicks.size(), 1);

    box->setChecked(false);
    QVERIFY(!control->isChecked());
    // The change of the tool is not repeated as a click.
    QCOMPARE(clicks.size(), 1);
}

void KisIOSTouchToolOptionsTest::stripChoosesAButton()
{
    KisOptionCollectionWidget tool;
    auto *strip = new KisOptionButtonStrip;
    strip->addButton(QStringLiteral("One"))->setChecked(true);
    strip->addButton(QStringLiteral("Two"));
    auto *section = new KisOptionCollectionWidgetWithHeader(QStringLiteral("Mode"));
    section->setPrimaryWidget(strip);
    tool.appendWidget(QStringLiteral("section"), section);

    KisIOSTouchToolOptions options;
    options.setOptionWidgets({&tool});
    auto *control = shown<OptionStrip>(options);
    QVERIFY(control);
    QCOMPARE(control->accessibleDescription(), QStringLiteral("One"));

    QSignalSpy toggles(strip, qOverload<int, bool>(&KisOptionButtonStrip::buttonToggled));
    Q_EMIT control->activated(1);
    QCOMPARE(strip->checkedButtonIndex(), 1);
    QCOMPARE(control->accessibleDescription(), QStringLiteral("Two"));
    const qsizetype count = toggles.size();
    Q_EMIT control->activated(1);
    QCOMPARE(toggles.size(), count);
}

void KisIOSTouchToolOptionsTest::optionHiddenByTheToolStaysHidden()
{
    KisOptionCollectionWidget tool;
    auto *section = new KisOptionCollectionWidgetWithHeader(QStringLiteral("Source"));
    auto *box = new QCheckBox(QStringLiteral("Pattern"));
    section->appendWidget(QStringLiteral("box"), box);
    tool.appendWidget(QStringLiteral("section"), section);
    section->setWidgetVisible(QStringLiteral("box"), false);

    KisIOSTouchToolOptions options;
    options.setOptionWidgets({&tool});
    QVERIFY(!shown<Switch>(options));
    QVERIFY(!shown<QLabel>(options));

    section->setWidgetVisible(QStringLiteral("box"), true);
    QTRY_VERIFY(shown<Switch>(options));
    section->setWidgetVisible(QStringLiteral("box"), false);
    QTRY_VERIFY(!shown<Switch>(options));
}

void KisIOSTouchToolOptionsTest::secondaryOptionsWaitForATap()
{
    KisOptionCollectionWidget tool;
    auto *slider = new KisSliderSpinBox;
    slider->setPrefix(QStringLiteral("Threshold: "));
    tool.appendWidget(QStringLiteral("slider"), slider);
    auto *box = new QCheckBox(QStringLiteral("Smooth"));
    box->setProperty("secondaryOption", true);
    tool.appendWidget(QStringLiteral("box"), box);

    KisIOSTouchToolOptions options;
    options.setOptionWidgets({&tool});
    QVERIFY(shown<TrackSlider>(options));
    QVERIFY(!shown<Switch>(options));
    WideButton *more = shown<WideButton>(options);
    QVERIFY(more);
    const QString text = more->text();
    more->click();
    QVERIFY(shown<Switch>(options));
    QVERIFY(more->text() != text);
    more->click();
    QVERIFY(!shown<Switch>(options));
}

void KisIOSTouchToolOptionsTest::listFilledLaterIsShown()
{
    QWidget tool;
    auto *layout = new QFormLayout(&tool);
    auto *list = new QComboBox;
    layout->addRow(QStringLiteral("Source:"), list);
    KisIOSTouchToolOptions options;
    options.setOptionWidgets({&tool});
    QVERIFY(!shown<ChoiceRow>(options));

    list->addItems({QStringLiteral("All"), QStringLiteral("Current")});
    QTRY_VERIFY(shown<ChoiceRow>(options));
    auto *row = shown<ChoiceRow>(options);
    QCOMPARE(row->accessibleName(), QStringLiteral("Source"));
    QSignalSpy activations(list, &QComboBox::activated);
    Q_EMIT row->activated(1);
    QCOMPARE(list->currentIndex(), 1);
    QCOMPARE(activations.size(), 1);
}

void KisIOSTouchToolOptionsTest::numberIsCommittedAfterAStep()
{
    QWidget tool;
    auto *layout = new QFormLayout(&tool);
    auto *number = new QSpinBox;
    number->setRange(0, 10);
    number->setToolTip(QStringLiteral("Horizontal position"));
    layout->addRow(QStringLiteral("x:"), number);
    KisIOSTouchToolOptions options;
    options.setOptionWidgets({&tool});
    auto *row = shown<StepperRow>(options);
    QVERIFY(row);
    QCOMPARE(row->accessibleName(), QStringLiteral("Horizontal position"));

    QSignalSpy commits(number, &QAbstractSpinBox::editingFinished);
    Q_EMIT row->stepped(1);
    QCOMPARE(number->value(), 1);
    QCOMPARE(commits.size(), 1);
    Q_EMIT row->edited(QStringLiteral("99"));
    QCOMPARE(number->value(), 10);
    Q_EMIT row->edited(QStringLiteral("nothing"));
    QCOMPARE(number->value(), 10);
}

void KisIOSTouchToolOptionsTest::unknownControlLeavesTheCompleteOptions()
{
    QWidget tool;
    auto *layout = new QVBoxLayout(&tool);
    layout->addWidget(new QTreeWidget);
    KisIOSTouchToolOptions options;
    options.setOptionWidgets({&tool});
    QVERIFY(!options.isComplete());
    WideButton *button = shown<WideButton>(options);
    QVERIFY(button);
    QSignalSpy requests(&options, &KisIOSTouchToolOptions::completeOptionsRequested);
    button->click();
    QCOMPARE(requests.size(), 1);
}

void KisIOSTouchToolOptionsTest::controlsOutliveTheTool()
{
    auto *tool = new KisOptionCollectionWidget;
    auto *slider = new KisSliderSpinBox;
    slider->setPrefix(QStringLiteral("Threshold: "));
    tool->appendWidget(QStringLiteral("slider"), slider);
    auto *strip = new KisOptionButtonStrip;
    strip->addButton(QStringLiteral("One"))->setChecked(true);
    strip->addButton(QStringLiteral("Two"));
    tool->appendWidget(QStringLiteral("strip"), strip);
    KisIOSTouchToolOptions options;
    options.setOptionWidgets({tool});
    auto *control = shown<TrackSlider>(options);
    auto *choice = shown<OptionStrip>(options);
    QVERIFY(control && choice);

    // Closing the picture deletes its tools while the panel is open.
    delete tool;
    Q_EMIT control->positionChanged(1.0);
    Q_EMIT choice->activated(1);
    options.setOptionWidgets({});
    QVERIFY(!shown<TrackSlider>(options));
}

QTEST_MAIN(KisIOSTouchToolOptionsTest)

#include "KisIOSTouchToolOptionsTest.moc"
