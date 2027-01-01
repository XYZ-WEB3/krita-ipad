/*
 * SPDX-FileCopyrightText: 2027 The Krita iPadOS Port Contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "KisIOSTouchBrushDynamics.h"

#include <KisSizeOptionData.h>
#include <KisStandardOptionData.h>
#include <kis_properties_configuration.h>

#include <QTest>

using namespace KisIOSTouchBrushDynamics;

class KisIOSTouchBrushDynamicsTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void linksSwitchOnAndOff_data();
    void linksSwitchOnAndOff();
    void otherSensorsStay();
    void disabledSensorsDoNotComeBack();
    void unknownEnginesNeedTheProperty();
    void sizeScaleIsReversible();
    void smoothingScaleIsReversible();
};

void KisIOSTouchBrushDynamicsTest::linksSwitchOnAndOff_data()
{
    QTest::addColumn<int>("link");
    QTest::newRow("pressure to size") << int(Link::PressureToSize);
    QTest::newRow("pressure to opacity") << int(Link::PressureToOpacity);
    QTest::newRow("tilt to size") << int(Link::TiltToSize);
    QTest::newRow("roll to rotation") << int(Link::RollToRotation);
}

void KisIOSTouchBrushDynamicsTest::linksSwitchOnAndOff()
{
    QFETCH(int, link);
    KisPropertiesConfiguration settings;
    for (int i = 0; i < 3; ++i) {
        setActive(&settings, Link(link), true);
        QVERIFY(isActive(&settings, Link(link)));
        setActive(&settings, Link(link), false);
        QVERIFY(!isActive(&settings, Link(link)));
    }
}

void KisIOSTouchBrushDynamicsTest::otherSensorsStay()
{
    KisPropertiesConfiguration settings;
    KisSizeOptionData option;
    option.isChecked = true;
    option.useCurve = true;
    option.strengthValue = 0.4;
    option.sensorStruct().sensorPressure.isActive = true;
    option.sensorStruct().sensorSpeed.isActive = true;
    option.write(&settings);

    setActive(&settings, Link::TiltToSize, true);
    setActive(&settings, Link::PressureToSize, false);

    KisSizeOptionData result;
    result.read(&settings);
    QVERIFY(result.isChecked);
    QVERIFY(result.useCurve);
    QVERIFY(!result.sensorStruct().sensorPressure.isActive);
    QVERIFY(result.sensorStruct().sensorSpeed.isActive);
    QVERIFY(result.sensorStruct().sensorTiltElevation.isActive);
    QCOMPARE(result.strengthValue, 0.4);
}

void KisIOSTouchBrushDynamicsTest::disabledSensorsDoNotComeBack()
{
    KisPropertiesConfiguration settings;
    KisSizeOptionData option;
    option.isChecked = false;
    option.sensorStruct().sensorPressure.isActive = true;
    option.write(&settings);

    setActive(&settings, Link::TiltToSize, true);
    QVERIFY(isActive(&settings, Link::TiltToSize));
    QVERIFY(!isActive(&settings, Link::PressureToSize));
}

void KisIOSTouchBrushDynamicsTest::unknownEnginesNeedTheProperty()
{
    KisPropertiesConfiguration settings;
    QVERIFY(!isSupported(QStringLiteral("mypaintbrush"), &settings, Link::PressureToSize));
    QVERIFY(isSupported(QStringLiteral("paintbrush"), &settings, Link::PressureToSize));
    QVERIFY(!isSupported(QStringLiteral("paintbrush"), nullptr, Link::PressureToSize));
    KisSizeOptionData().write(&settings);
    QVERIFY(isSupported(QStringLiteral("hairybrush"), &settings, Link::PressureToSize));
}

void KisIOSTouchBrushDynamicsTest::sizeScaleIsReversible()
{
    QCOMPARE(sizeToPosition(0.1, 1000.0), 0.0);
    QCOMPARE(sizeToPosition(5000.0, 1000.0), 1.0);
    for (const qreal size : {0.5, 1.0, 12.0, 300.0, 1000.0}) {
        QVERIFY(qAbs(positionToSize(sizeToPosition(size, 1000.0), 1000.0) - size) < size * 1e-6);
    }
}

void KisIOSTouchBrushDynamicsTest::smoothingScaleIsReversible()
{
    for (const int distance : {3, 10, 50, 200}) {
        QCOMPARE(positionToSmoothing(smoothingToPosition(distance)), distance);
    }
}

QTEST_GUILESS_MAIN(KisIOSTouchBrushDynamicsTest)

#include "KisIOSTouchBrushDynamicsTest.moc"
