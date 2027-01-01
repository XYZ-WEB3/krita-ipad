/*
 * SPDX-FileCopyrightText: 2027 The Krita iPadOS Port Contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "KisIOSTouchBrushDynamics.h"

#include <KisCurveOptionData.h>
#include <KisSizeOptionData.h>
#include <KisStandardOptionData.h>
#include <kis_properties_configuration.h>

#include <QString>

#include <algorithm>
#include <cmath>

namespace KisIOSTouchBrushDynamics
{
namespace
{
constexpr qreal MinimumSmoothing = 3.0;
constexpr qreal MaximumSmoothing = 200.0;

KisCurveOptionData optionFor(Link link)
{
    switch (link) {
    case Link::PressureToSize:
    case Link::TiltToSize:
        return KisSizeOptionData();
    case Link::PressureToOpacity:
        return KisOpacityOptionData();
    case Link::RollToRotation:
        return KisRotationOptionData();
    }
    return KisSizeOptionData();
}

KisSensorData &sensorFor(KisCurveOptionData &option, Link link)
{
    KisKritaSensorData &sensors = option.sensorStruct();
    switch (link) {
    case Link::PressureToSize:
    case Link::PressureToOpacity:
        return sensors.sensorPressure;
    case Link::TiltToSize:
        return sensors.sensorTiltElevation;
    case Link::RollToRotation:
        return sensors.sensorRotation;
    }
    return sensors.sensorPressure;
}
}

bool isSupported(const QString &paintOpId, const KisPropertiesConfiguration *settings, Link link)
{
    if (!settings) {
        return false;
    }
    // Older presets of these engines lack the options that they never used.
    if (paintOpId == QLatin1String("paintbrush") || paintOpId == QLatin1String("colorsmudge")) {
        return true;
    }
    return settings->hasProperty(QStringLiteral("Pressure") + optionFor(link).id.id());
}

bool isActive(const KisPropertiesConfiguration *settings, Link link)
{
    if (!settings) {
        return false;
    }
    KisCurveOptionData option = optionFor(link);
    option.read(settings);
    return option.isChecked && option.useCurve && sensorFor(option, link).isActive;
}

void setActive(KisPropertiesConfiguration *settings, Link link, bool active)
{
    if (!settings || isActive(settings, link) == active) {
        return;
    }

    KisCurveOptionData option = optionFor(link);
    option.read(settings);

    const auto sensorIsActive = [](const KisSensorData *sensor) {
        return sensor->isActive;
    };

    if (active) {
        if (!option.isChecked || !option.useCurve) {
            // The sensors of a disabled option have no effect now and must not
            // come back together with the requested one.
            for (KisSensorData *sensor : option.sensors()) {
                sensor->isActive = false;
            }
        }
        sensorFor(option, link).isActive = true;
        option.isChecked = true;
        option.useCurve = true;
    } else {
        sensorFor(option, link).isActive = false;
        const std::vector<KisSensorData *> sensors = option.sensors();
        if (std::none_of(sensors.begin(), sensors.end(), sensorIsActive)) {
            // An option always stores a sensor. The last one stays in place
            // and the whole option is disabled.
            sensorFor(option, link).isActive = true;
            option.useCurve = false;
            option.isChecked = !option.isCheckable;
        }
    }
    option.write(settings);
}

qreal sizeToPosition(qreal size, qreal maximumSize)
{
    const qreal maximum = qMax(MinimumSize * 2, maximumSize);
    return std::log(qBound(MinimumSize, size, maximum) / MinimumSize) / std::log(maximum / MinimumSize);
}

qreal positionToSize(qreal position, qreal maximumSize)
{
    const qreal maximum = qMax(MinimumSize * 2, maximumSize);
    return MinimumSize * std::pow(maximum / MinimumSize, qBound(0.0, position, 1.0));
}

qreal smoothingToPosition(qreal distance)
{
    return std::log(qBound(MinimumSmoothing, distance, MaximumSmoothing) / MinimumSmoothing)
        / std::log(MaximumSmoothing / MinimumSmoothing);
}

int positionToSmoothing(qreal position)
{
    return qRound(MinimumSmoothing * std::pow(MaximumSmoothing / MinimumSmoothing, qBound(0.0, position, 1.0)));
}
}
