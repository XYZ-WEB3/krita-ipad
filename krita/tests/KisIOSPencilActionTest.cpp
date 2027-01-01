/*
 * SPDX-FileCopyrightText: 2026 LibrePaint contributors
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "../KisIOSPencilAction.h"

#include <QTest>

class KisIOSPencilActionTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void followsThePreference_data();
    void followsThePreference();
    void squeezeActsOnce();
    void choiceReplacesThePreference();
};

void KisIOSPencilActionTest::followsThePreference_data()
{
    QTest::addColumn<int>("preference");
    QTest::addColumn<int>("action");

    const auto row = [](const char *name, KisIOSPencilPreference preference, KisIOSPencilAction action) {
        QTest::newRow(name) << int(preference) << int(action);
    };
    row("ignore", KisIOSPencilPreference::Ignore, KisIOSPencilAction::None);
    row("eraser", KisIOSPencilPreference::SwitchEraser, KisIOSPencilAction::SwitchEraser);
    row("previous", KisIOSPencilPreference::SwitchPrevious, KisIOSPencilAction::SwitchPrevious);
    row("color", KisIOSPencilPreference::ShowColorPalette, KisIOSPencilAction::TogglePopupPalette);
    row("ink", KisIOSPencilPreference::ShowInkAttributes, KisIOSPencilAction::ToggleBrushEditor);
    row("contextual", KisIOSPencilPreference::ShowContextualPalette, KisIOSPencilAction::TogglePopupPalette);
    row("shortcut", KisIOSPencilPreference::RunSystemShortcut, KisIOSPencilAction::None);
    row("unknown", KisIOSPencilPreference::Unknown, KisIOSPencilAction::None);
}

void KisIOSPencilActionTest::followsThePreference()
{
    QFETCH(int, preference);
    QFETCH(int, action);

    const auto value = static_cast<KisIOSPencilPreference>(preference);
    QCOMPARE(int(kisIOSPencilTapAction(value)), action);
    QCOMPARE(int(kisIOSPencilSqueezeAction(value, KisIOSPencilPhase::Ended)), action);
}

void KisIOSPencilActionTest::squeezeActsOnce()
{
    for (const KisIOSPencilPhase phase : {KisIOSPencilPhase::Began,
                                          KisIOSPencilPhase::Changed,
                                          KisIOSPencilPhase::Cancelled}) {
        QCOMPARE(int(kisIOSPencilSqueezeAction(KisIOSPencilPreference::SwitchEraser, phase)),
                 int(KisIOSPencilAction::None));
    }
}

void KisIOSPencilActionTest::choiceReplacesThePreference()
{
    // A gesture without a choice follows the settings of iPadOS.
    QVERIFY(!kisIOSPencilChosenAction(""));
    QVERIFY(!kisIOSPencilChosenAction("system"));

    const auto chosen = [](const char *name) {
        const std::optional<KisIOSPencilAction> action = kisIOSPencilChosenAction(name);
        return action ? int(*action) : -1;
    };
    QCOMPARE(chosen("nothing"), int(KisIOSPencilAction::None));
    QCOMPARE(chosen("quick-menu"), int(KisIOSPencilAction::TogglePopupPalette));
    QCOMPARE(chosen("eraser"), int(KisIOSPencilAction::SwitchEraser));
    QCOMPARE(chosen("previous-brush"), int(KisIOSPencilAction::SwitchPrevious));
    QCOMPARE(chosen("undo"), int(KisIOSPencilAction::Undo));
    QCOMPARE(chosen("eyedropper"), int(KisIOSPencilAction::ToggleEyedropper));
}

QTEST_GUILESS_MAIN(KisIOSPencilActionTest)

#include "KisIOSPencilActionTest.moc"
