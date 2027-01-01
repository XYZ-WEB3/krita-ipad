/*
 * SPDX-FileCopyrightText: 2027 The Krita iPadOS Port Contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef KIS_IOS_TOUCH_COLOR_PANEL_H
#define KIS_IOS_TOUCH_COLOR_PANEL_H

#include "KisIOSTouchColorWheel.h"

#include <KoColor.h>

#include <QPointer>
#include <QWidget>

class KisViewManager;
class KoColorDisplayRendererInterface;

/**
 * The painting color as hue, saturation and value. Gray and black have no hue
 * of their own, so the last hue is remembered for them.
 */
class KisIOSTouchColorState final : public QObject
{
    Q_OBJECT
public:
    explicit KisIOSTouchColorState(KisViewManager *viewManager, QObject *parent = nullptr);

    KisIOSTouch::Hsv color() const;
    void setColor(const KisIOSTouch::Hsv &color);
    const KoColorDisplayRendererInterface *renderer() const;

Q_SIGNALS:
    void changed();

private:
    void readColor(const KoColor &color);

    QPointer<KisViewManager> m_viewManager;
    KisIOSTouch::Hsv m_color;
    KoColor m_appliedColor;
    bool m_applying {false};
};

/// The color wheel, the last used colors and exact values.
class KisIOSTouchColorPanel final : public QWidget
{
    Q_OBJECT
public:
    KisIOSTouchColorPanel(KisViewManager *viewManager, KisIOSTouchColorState *state, QWidget *parent = nullptr);

Q_SIGNALS:
    /// The color selector of Krita with palettes and hexadecimal values.
    void selectorRequested();

protected:
    void showEvent(QShowEvent *event) override;

private:
    void sync();
    void syncHistory();

    QPointer<KisViewManager> m_viewManager;
    KisIOSTouchColorState *m_state;
    KisIOSTouch::ColorWheel *m_wheel;
    KisIOSTouch::SwatchGrid *m_history;
    KisIOSTouch::TrackSlider *m_hue;
    KisIOSTouch::TrackSlider *m_saturation;
    KisIOSTouch::TrackSlider *m_value;
};

#endif // KIS_IOS_TOUCH_COLOR_PANEL_H
