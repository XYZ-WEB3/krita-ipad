/*
 * SPDX-FileCopyrightText: 2027 The Krita iPadOS Port Contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "KisIOSTouchColorPanel.h"

#include <KisUniqueColorSet.h>
#include <KoColorDisplayRendererInterface.h>
#include <application/ui/workspace/KisViewManager.h>
#include <canvas/kis_canvas_resource_provider.h>
#include <kis_canvas2.h>

#include <QLabel>
#include <QScopedValueRollback>
#include <QVBoxLayout>

#include <klocalizedstring.h>

using namespace KisIOSTouch;

KisIOSTouchColorState::KisIOSTouchColorState(KisViewManager *viewManager, QObject *parent)
    : QObject(parent)
    , m_viewManager(viewManager)
{
    KisCanvasResourceProvider *provider = viewManager->canvasResourceProvider();
    connect(provider, &KisCanvasResourceProvider::sigFGColorChanged, this, [this](const KoColor &color) {
        readColor(color);
    });
    readColor(provider->fgColor());
}

const KoColorDisplayRendererInterface *KisIOSTouchColorState::renderer() const
{
    return m_viewManager && m_viewManager->canvasBase() ? m_viewManager->canvasBase()->displayRendererInterface()
                                                        : KoDumbColorDisplayRenderer::instance();
}

Hsv KisIOSTouchColorState::color() const
{
    return m_color;
}

void KisIOSTouchColorState::setColor(const Hsv &color)
{
    if (!m_viewManager) {
        return;
    }
    m_color = color;
    m_appliedColor = renderer()->approximateFromRenderedQColor(color.toColor());
    {
        QScopedValueRollback<bool> applying(m_applying, true);
        m_viewManager->canvasResourceProvider()->setFGColor(m_appliedColor);
    }
    Q_EMIT changed();
}

void KisIOSTouchColorState::readColor(const KoColor &color)
{
    // The color that was just chosen here comes back rounded.
    if (m_applying || color == m_appliedColor) {
        return;
    }
    m_appliedColor = color;

    float hue = -1;
    float saturation = 0;
    float value = 0;
    renderer()->toQColor(color).getHsvF(&hue, &saturation, &value);
    if (hue >= 0) {
        m_color.hue = hue;
    }
    if (value > 0) {
        m_color.saturation = saturation;
    }
    m_color.value = value;
    Q_EMIT changed();
}

KisIOSTouchColorPanel::KisIOSTouchColorPanel(KisViewManager *viewManager, KisIOSTouchColorState *state, QWidget *parent)
    : QWidget(parent)
    , m_viewManager(viewManager)
    , m_state(state)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    m_wheel = new ColorWheel(i18n("Foreground Color"), this);
    layout->addWidget(m_wheel, 1);
    connect(m_wheel, &ColorWheel::colorPicked, m_state, &KisIOSTouchColorState::setColor);

    layout->addWidget(createCaption(i18n("Recent colors"), this));
    m_history = new SwatchGrid(i18n("Recent colors"), this);
    layout->addWidget(m_history);
    connect(m_history, &SwatchGrid::activated, this, [this](int index) {
        const QList<KoColor> colors = m_viewManager->canvasResourceProvider()->colorHistoryColors();
        if (index < colors.size()) {
            m_viewManager->canvasResourceProvider()->setFGColor(colors.at(index));
        }
    });

    const auto addSlider = [this, layout](const QString &name, qreal Hsv::*part) {
        auto *slider = new TrackSlider(Qt::Horizontal, name, this);
        layout->addWidget(slider);
        connect(slider, &TrackSlider::positionChanged, this, [this, part](qreal position) {
            Hsv color = m_state->color();
            color.*part = position;
            m_state->setColor(color);
        });
        return slider;
    };
    m_hue = addSlider(i18nc("Part of a color", "Hue"), &Hsv::hue);
    m_saturation = addSlider(i18nc("Part of a color", "Saturation"), &Hsv::saturation);
    m_value = addSlider(i18nc("Part of a color", "Brightness"), &Hsv::value);

    auto *selector = new WideButton(i18n("Palettes and Color Code"), this);
    layout->addWidget(selector);
    connect(selector, &QAbstractButton::clicked, this, &KisIOSTouchColorPanel::selectorRequested);

    connect(m_state, &KisIOSTouchColorState::changed, this, &KisIOSTouchColorPanel::sync);
    if (const KisUniqueColorSet *history = viewManager->canvasResourceProvider()->colorHistoryModel()) {
        connect(history, &KisUniqueColorSet::sigReset, this, &KisIOSTouchColorPanel::syncHistory);
        connect(history, &KisUniqueColorSet::sigColorAdded, this, &KisIOSTouchColorPanel::syncHistory);
        connect(history, &KisUniqueColorSet::sigColorMoved, this, &KisIOSTouchColorPanel::syncHistory);
        connect(history, &KisUniqueColorSet::sigColorRemoved, this, &KisIOSTouchColorPanel::syncHistory);
    }
}

void KisIOSTouchColorPanel::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    sync();
    syncHistory();
}

void KisIOSTouchColorPanel::sync()
{
    if (!isVisible()) {
        return;
    }
    const Hsv color = m_state->color();
    m_wheel->setColor(color);
    m_hue->setPosition(color.hue);
    m_hue->setValueText(QStringLiteral("%1°").arg(qRound(color.hue * 360.0)));
    m_saturation->setPosition(color.saturation);
    m_saturation->setValueText(i18nc("Brush opacity percentage", "%1%", qRound(color.saturation * 100.0)));
    m_value->setPosition(color.value);
    m_value->setValueText(i18nc("Brush opacity percentage", "%1%", qRound(color.value * 100.0)));
}

void KisIOSTouchColorPanel::syncHistory()
{
    if (!isVisible() || !m_viewManager) {
        return;
    }
    QList<QColor> colors;
    const QList<KoColor> history = m_viewManager->canvasResourceProvider()->colorHistoryColors();
    for (const KoColor &color : history) {
        colors.append(m_state->renderer()->toQColor(color));
    }
    m_history->setColors(colors);
}
