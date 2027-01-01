/*
 * SPDX-FileCopyrightText: 2027 The Krita iPadOS Port Contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef KIS_IOS_TOUCH_BRUSH_DYNAMICS_H
#define KIS_IOS_TOUCH_BRUSH_DYNAMICS_H

#include <QtGlobal>

class KisPropertiesConfiguration;
class QString;

/**
 * The parts of a brush preset that the brush panel shows as plain switches.
 * The sensors, curves and values that the panel does not show stay as they are.
 */
namespace KisIOSTouchBrushDynamics
{
enum class Link {
    PressureToSize,
    PressureToOpacity,
    TiltToSize,
    /// The barrel roll of the Apple Pencil Pro arrives as the rotation sensor.
    RollToRotation,
};

/// Whether the brush engine and its settings have this option.
bool isSupported(const QString &paintOpId, const KisPropertiesConfiguration *settings, Link link);
bool isActive(const KisPropertiesConfiguration *settings, Link link);
void setActive(KisPropertiesConfiguration *settings, Link link, bool active);

/// Smallest brush size of the slider, in pixels.
constexpr qreal MinimumSize = 0.5;

/// A logarithmic scale: each part of the track multiplies the size equally.
qreal sizeToPosition(qreal size, qreal maximumSize);
qreal positionToSize(qreal position, qreal maximumSize);

/// The distance of the weighted smoothing, in pixels. Position 0 is off.
qreal smoothingToPosition(qreal distance);
int positionToSmoothing(qreal position);
}

#endif // KIS_IOS_TOUCH_BRUSH_DYNAMICS_H
