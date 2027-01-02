/*
 * SPDX-FileCopyrightText: 2027 The Krita iPadOS Port Contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "KisIOSTouchControls.h"

#include <QApplication>
#include <QBoxLayout>
#include <QFocusEvent>
#include <QFontMetricsF>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPixmapCache>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QSvgRenderer>

#include <algorithm>
#include <cmath>
#include <utility>

namespace KisIOSTouch
{
namespace
{
constexpr int GlyphExtent = 24;
constexpr int SliderThickness = 42;
constexpr int VerticalTrackWidth = 40;
constexpr int VerticalSliderWidth = 54;
constexpr int CaptionHeight = 32;
constexpr int SwitchWidth = 51;
constexpr int SwitchHeight = 31;
/// The finger moves at least this far before a slider follows it, so that a
/// panel can be scrolled from a slider.
constexpr qreal DragThreshold = 4.0;
constexpr qreal KeyboardStep = 0.05;

const char *glyphPath(Glyph glyph)
{
    switch (glyph) {
    case Glyph::None:
        return "";
    case Glyph::Back:
        return "M15 5l-7 7 7 7";
    case Glyph::More:
        return "M5 12h.01M12 12h.01M19 12h.01";
    case Glyph::Hide:
        return "M4 9V4h5M20 9V4h-5M4 15v5h5M20 15v5h-5";
    case Glyph::Show:
        return "M9 4v5H4M15 4v5h5M9 20v-5H4M15 20v-5h5";
    case Glyph::Brush:
        return "M20 4c-5 2-9 6-11 10l2 2c4-2 8-6 9-12zM8.5 14.5c-3 0-2.5 4-5 5 3 1.5 7.5 .5 7.5-2.5";
    case Glyph::Smudge:
        return "M9 21c-3-2-4-5-5-8 1.5-1 2.5 0 3.5 2V5.5a1.5 1.5 0 0 1 3 0V11l6 1.5c2 .5 2.5 2 2 4L17.5 21"
               "M15 4c1.5 0 1.5 2 3 2s1.5-2 3-2";
    case Glyph::Eraser:
        return "M8 20l-4.5-4.5a1.5 1.5 0 0 1 0-2L13 4a1.5 1.5 0 0 1 2 0l5 5a1.5 1.5 0 0 1 0 2L11 20zM8 9l7 7M11 20h9";
    case Glyph::Layers:
        return "M12 3l9 5-9 5-9-5zM3 12.5l9 5 9-5M3 16.5l9 5 9-5";
    case Glyph::Select:
        return "M5 9c0-3 3-5 7-5s7 2.5 7 5.5-3 5.5-7 5.5c-2 0-3.5-.5-4.5-1.2"
               "M8 14c-2 0-3 1-3 2.2S6 18 7 18s2 1 1 3";
    case Glyph::Transform:
        return "M12 3v18M3 12h18M9.5 5.5L12 3l2.5 2.5M9.5 18.5L12 21l2.5-2.5M5.5 9.5L3 12l2.5 2.5"
               "M18.5 9.5L21 12l-2.5 2.5";
    case Glyph::Fill:
        return "M11 4l8 8-7 7a2 2 0 0 1-3 0l-5-5a2 2 0 0 1 0-3zM5 12h13M21 16c1 1.5 1 3 0 3s-1-1.5 0-3";
    case Glyph::Shapes:
        return "M4 4h9v9H4zM16 9.5a5.5 5.5 0 1 1-6.5 6.5";
    case Glyph::Assistants:
        return "M3 16L16 3l5 5L8 21zM7 12l2 2M10 9l2.5 2.5M13 6l2 2";
    case Glyph::Text:
        return "M5 6V4h14v2M12 4v16M9 20h6";
    case Glyph::Sampler:
        return "M14 6l4 4M12.5 7.5l4 4L8 20H4v-4zM15 5l2-2 4 4-2 2z";
    case Glyph::Undo:
        return "M8 5L4 9l4 4M4 9h10a6 6 0 0 1 0 12h-3";
    case Glyph::Redo:
        return "M16 5l4 4-4 4M20 9H10a6 6 0 0 0 0 12h3";
    case Glyph::Pin:
        return "M9 3h6l-1 6 3 4H7l3-4zM12 13v8";
    case Glyph::Close:
        return "M6 6l12 12M18 6L6 18";
    case Glyph::Star:
    case Glyph::StarFilled:
        return "M12 3.5l2.6 5.4 5.9 .8-4.3 4.1 1 5.9-5.2-2.8-5.2 2.8 1-5.9L3.5 9.7l5.9-.8z";
    case Glyph::Size:
        return "M12 6a6 6 0 1 0 0 12 6 6 0 0 0 0-12z";
    case Glyph::Opacity:
        return "M12 3a9 9 0 1 0 0 18 9 9 0 0 0 0-18zM12 3v18";
    case Glyph::Forward:
        return "M9.5 6l6 6-6 6";
    case Glyph::Add:
        return "M12 5v14M5 12h14";
    case Glyph::Visible:
        return "M2.5 12s3.5-6.5 9.5-6.5S21.5 12 21.5 12 18 18.5 12 18.5 2.5 12 2.5 12zM12 9a3 3 0 1 0 0 6 3 3 0 0 0 0-6z";
    case Glyph::Hidden:
        return "M4 4l16 16M9.5 5.9A9 9 0 0 1 12 5.500c6 0 9.5 6.500 9.5 6.500a17 17 0 0 1-3 3.700"
               "M6 7.700A17 17 0 0 0 2.500 12S6 18.500 12 18.500a9 9 0 0 0 4-.900";
    case Glyph::Duplicate:
        return "M9 9h11v11H9zM5 15H4V4h11v1";
    case Glyph::MergeDown:
        return "M12 3v10M8 9.500l4 4 4-4M4 16v4h16v-4";
    case Glyph::MoveUp:
        return "M12 20V5M6 11l6-6 6 6";
    case Glyph::MoveDown:
        return "M12 4v15M6 13l6 6 6-6";
    case Glyph::Delete:
        return "M4 7h16M9 7V4h6v3M6 7l1 13h10l1-13M10 11v5M14 11v5";
    case Glyph::Expand:
        return "M6 9.5l6 6 6-6";
    }
    return "";
}

qreal glyphStroke(Glyph glyph)
{
    return glyph == Glyph::More ? 2.8 : 1.7;
}

/// The focus ring is for keyboards. A touch or an opened window hides it.
bool isKeyboardFocus(const QFocusEvent *event)
{
    return event->reason() == Qt::TabFocusReason || event->reason() == Qt::BacktabFocusReason;
}

/// A rounded row with a label and a switch.
class SwitchRow final : public QWidget
{
public:
    SwitchRow(const QString &name, QWidget *parent)
        : QWidget(parent)
    {
        auto *layout = new QHBoxLayout(this);
        layout->setContentsMargins(12, 0, 12, 0);
        layout->setSpacing(10);
        auto *label = new QLabel(name, this);
        label->setFont(KisIOSTouch::font(this, 15));
        label->setWordWrap(true);
        label->setStyleSheet(QStringLiteral("color: white; background: transparent;"));
        layout->addWidget(label, 1);
        control = new Switch(name, this);
        layout->addWidget(control);
        setMinimumHeight(RowHeight + 2);
    }

    Switch *control;
};

class Chip final : public QAbstractButton
{
public:
    Chip(const QString &text, QWidget *parent)
        : QAbstractButton(parent)
    {
        setText(text);
        setAccessibleName(text);
        setCheckable(true);
        setFocusPolicy(Qt::NoFocus);
    }

    QSize sizeHint() const override
    {
        const QFontMetricsF metrics(KisIOSTouch::font(this, 14, QFont::DemiBold));
        return QSize(qCeil(metrics.horizontalAdvance(text())) + 26, TouchTarget);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        // The pill is lower than its touch target.
        const QRectF pill = QRectF(rect()).adjusted(0, 5, 0, -5);
        painter.setBrush(isChecked() ? Colors::text() : isDown() ? Colors::strongFill() : Colors::fill());
        painter.drawRoundedRect(pill, pill.height() / 2, pill.height() / 2);
        painter.setPen(isChecked() ? Colors::inverseText() : Colors::text());
        painter.setFont(KisIOSTouch::font(this, 14, isChecked() ? QFont::DemiBold : QFont::Normal));
        painter.drawText(pill, Qt::AlignCenter, text());
    }
};
}

QPixmap glyphPixmap(Glyph glyph, const QColor &color, int extent, qreal devicePixelRatio)
{
    const int pixels = qCeil(extent * devicePixelRatio);
    if (glyph == Glyph::None || pixels <= 0) {
        return QPixmap();
    }

    const QString key = QStringLiteral("kis-ios-touch-%1-%2-%3")
                            .arg(int(glyph))
                            .arg(color.rgba(), 8, 16)
                            .arg(pixels);
    QPixmap pixmap;
    if (!QPixmapCache::find(key, &pixmap)) {
        const QString rgb = color.name(QColor::HexRgb);
        const QString svg =
            QStringLiteral("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'>"
                           "<path d='%1' fill='%2' stroke='%3' stroke-opacity='%4' stroke-width='%5' "
                           "stroke-linecap='round' stroke-linejoin='round'/></svg>")
                .arg(QLatin1String(glyphPath(glyph)),
                     glyph == Glyph::StarFilled ? rgb : QStringLiteral("none"),
                     rgb,
                     QString::number(color.alphaF(), 'f', 3),
                     QString::number(glyphStroke(glyph)));
        pixmap = QPixmap(pixels, pixels);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        QSvgRenderer renderer(svg.toUtf8());
        renderer.render(&painter, QRectF(0, 0, pixels, pixels));
        painter.end();
        QPixmapCache::insert(key, pixmap);
    }
    pixmap.setDevicePixelRatio(devicePixelRatio);
    return pixmap;
}

QFont font(const QWidget *widget, int pixelSize, QFont::Weight weight)
{
    QFont result = widget ? widget->font() : QFont();
    result.setPixelSize(pixelSize);
    result.setWeight(weight);
    return result;
}

Surface::Surface(const QColor &color, qreal radius, QWidget *parent)
    : QFrame(parent)
    , m_color(color)
    , m_radius(radius)
{
    setFrameShape(QFrame::NoFrame);
}

void Surface::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(Colors::separator(), 1));
    painter.setBrush(m_color);
    const QRectF area = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    const qreal radius = qMin(m_radius, qMin(area.width(), area.height()) / 2);
    painter.drawRoundedRect(area, radius, radius);
}

void Surface::mousePressEvent(QMouseEvent *event)
{
    // A touch between two controls must not reach the widgets below.
    event->accept();
}

void Surface::mouseReleaseEvent(QMouseEvent *event)
{
    event->accept();
}

Capsule::Capsule(Qt::Orientation orientation, QWidget *parent)
    : Surface(Colors::bar(), CapsuleHeight / 2.0, parent)
    , m_layout(new QBoxLayout(orientation == Qt::Horizontal ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom, this))
    , m_orientation(orientation)
{
    m_layout->setContentsMargins(CapsulePadding, CapsulePadding, CapsulePadding, CapsulePadding);
    m_layout->setSpacing(1);
}

void Capsule::addWidget(QWidget *widget, int stretch)
{
    Qt::Alignment alignment = Qt::AlignCenter;
    if (stretch > 0) {
        alignment = m_orientation == Qt::Horizontal ? Qt::AlignVCenter : Qt::AlignHCenter;
    }
    m_layout->addWidget(widget, stretch, alignment);
}

void Capsule::addSeparator()
{
    auto *line = new QFrame(this);
    line->setStyleSheet(QStringLiteral("background: rgba(255, 255, 255, 30); border: 0;"));
    if (m_orientation == Qt::Horizontal) {
        line->setFixedSize(1, 22);
    } else {
        line->setFixedSize(22, 1);
    }
    m_layout->addSpacing(3);
    m_layout->addWidget(line, 0, Qt::AlignCenter);
    m_layout->addSpacing(3);
}

IconButton::IconButton(Glyph glyph, const QString &name, QWidget *parent)
    : QToolButton(parent)
    , m_glyph(glyph)
{
    setAccessibleName(name);
    setToolTip(name);
    setFocusPolicy(Qt::NoFocus);
    setAutoRaise(true);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}

void IconButton::setGlyph(Glyph glyph)
{
    if (m_glyph != glyph) {
        m_glyph = glyph;
        update();
    }
}

void IconButton::setLabel(const QString &label)
{
    if (m_label != label) {
        m_label = label;
        updateGeometry();
        update();
    }
}

void IconButton::setCaption(const QString &caption, const QColor &color)
{
    m_caption = caption;
    m_captionColor = color;
    updateGeometry();
    update();
}

void IconButton::setMaximumLabelWidth(int width)
{
    if (m_maximumLabelWidth != width) {
        m_maximumLabelWidth = width;
        updateGeometry();
        update();
    }
}

void IconButton::setWell(const QColor &color)
{
    m_well = color;
    update();
}

void IconButton::setCheckedGlyphColor(const QColor &color)
{
    m_checkedGlyphColor = color;
    update();
}

int IconButton::labelWidth() const
{
    if (m_label.isEmpty()) {
        return 0;
    }
    const QFontMetricsF metrics(KisIOSTouch::font(this, 15, QFont::DemiBold));
    return qMin(m_maximumLabelWidth, qCeil(metrics.horizontalAdvance(m_label)) + 1);
}

QSize IconButton::sizeHint() const
{
    if (!m_caption.isEmpty()) {
        const QFontMetrics metrics(KisIOSTouch::font(this, 11));
        return QSize(qMax(TouchTarget, metrics.horizontalAdvance(m_caption) + 6), TouchTarget + 8);
    }
    if (m_label.isEmpty()) {
        return QSize(TouchTarget, TouchTarget);
    }
    const int glyphWidth = m_glyph == Glyph::None ? 14 : 8 + GlyphExtent + 3;
    return QSize(glyphWidth + labelWidth() + 14, TouchTarget);
}

QSize IconButton::minimumSizeHint() const
{
    return sizeHint();
}

void IconButton::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);

    const bool highlighted = isChecked() && !m_checkedGlyphColor;
    if (highlighted && !m_well) {
        painter.setBrush(isDown() ? QColor(220, 220, 224) : Colors::text());
        painter.drawRoundedRect(rect(), height() / 2.0, height() / 2.0);
    } else if (isDown() || highlighted) {
        const qreal radius = m_caption.isEmpty() ? height() / 2.0 : 12;
        painter.setBrush(Colors::strongFill());
        painter.drawRoundedRect(rect(), radius, radius);
    }

    if (m_well) {
        const QPointF center = QRectF(rect()).center();
        painter.setBrush(QColor(0, 0, 0, 110));
        painter.drawEllipse(center, 16.5, 16.5);
        painter.setBrush(Qt::white);
        painter.drawEllipse(center, 15.5, 15.5);
        painter.setBrush(*m_well);
        painter.drawEllipse(center, 13.5, 13.5);
        return;
    }

    QColor color = Colors::text();
    if (isChecked()) {
        color = m_checkedGlyphColor.value_or(Colors::inverseText());
    }
    if (!isEnabled()) {
        color.setAlphaF(0.32);
    }

    if (!m_caption.isEmpty()) {
        color = m_captionColor;
        color.setAlphaF(isEnabled() ? 1.0 : 0.32);
        painter.drawPixmap(QPointF((width() - GlyphExtent) / 2.0, 6),
                           glyphPixmap(m_glyph, color, GlyphExtent, devicePixelRatioF()));
        painter.setPen(color);
        painter.setFont(KisIOSTouch::font(this, 11));
        painter.drawText(rect().adjusted(0, 6 + GlyphExtent, 0, -3), Qt::AlignCenter, m_caption);
        return;
    }

    int textLeft = 14;
    if (m_glyph != Glyph::None) {
        const int left = m_label.isEmpty() ? (width() - GlyphExtent) / 2 : 8;
        painter.drawPixmap(QPointF(left, (height() - GlyphExtent) / 2.0),
                           glyphPixmap(m_glyph, color, GlyphExtent, devicePixelRatioF()));
        textLeft = left + GlyphExtent + 3;
    }
    if (!m_label.isEmpty()) {
        painter.setFont(KisIOSTouch::font(this, 15, QFont::DemiBold));
        painter.setPen(color);
        const QRectF area(textLeft, 0, labelWidth(), height());
        painter.drawText(area,
                         Qt::AlignVCenter | Qt::AlignLeft,
                         painter.fontMetrics().elidedText(m_label, Qt::ElideMiddle, labelWidth()));
    }
}

TrackSlider::TrackSlider(Qt::Orientation orientation, const QString &name, QWidget *parent)
    : QWidget(parent)
    , m_orientation(orientation)
{
    setAccessibleName(name);
    setFocusPolicy(Qt::TabFocus);
    if (orientation == Qt::Vertical) {
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    } else {
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }
}

qreal TrackSlider::position() const
{
    return m_position;
}

void TrackSlider::setPosition(qreal position)
{
    const qreal bounded = std::isfinite(position) ? qBound(0.0, position, 1.0) : 0.0;
    if (!qFuzzyCompare(1.0 + m_position, 1.0 + bounded)) {
        m_position = bounded;
        update();
    }
}

void TrackSlider::setOrigin(qreal origin)
{
    if (!qFuzzyCompare(1.0 + m_origin, 1.0 + origin)) {
        m_origin = origin;
        update();
    }
}

void TrackSlider::setGlyph(Glyph glyph)
{
    m_glyph = glyph;
    update();
}

void TrackSlider::setValueText(const QString &text)
{
    if (m_valueText != text) {
        m_valueText = text;
        setAccessibleDescription(text);
        update();
    }
}

void TrackSlider::setCaption(const QString &caption)
{
    m_caption = caption;
    updateGeometry();
    update();
}

QRectF TrackSlider::trackRect() const
{
    QRectF track(rect());
    if (m_orientation == Qt::Vertical) {
        const qreal inset = qMax(0.0, (track.width() - VerticalTrackWidth) / 2.0);
        track.adjust(inset, 0, -inset, m_caption.isEmpty() ? 0 : -CaptionHeight);
    }
    return track;
}

bool TrackSlider::isDragging() const
{
    return m_dragging;
}

QSize TrackSlider::sizeHint() const
{
    return m_orientation == Qt::Vertical ? QSize(m_caption.isEmpty() ? TouchTarget : VerticalSliderWidth, 200) : QSize(240, SliderThickness);
}

QSize TrackSlider::minimumSizeHint() const
{
    return m_orientation == Qt::Vertical ? QSize(m_caption.isEmpty() ? TouchTarget : VerticalSliderWidth, m_caption.isEmpty() ? 72 : 72 + CaptionHeight) : QSize(120, SliderThickness);
}

void TrackSlider::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    const bool vertical = m_orientation == Qt::Vertical;
    const QRectF track = trackRect();
    QPainterPath outline;
    outline.addRoundedRect(track, vertical ? 14 : 12, vertical ? 14 : 12);
    painter.fillPath(outline, Colors::fill());

    QRectF filled = track;
    if (vertical) {
        filled.setTop(track.bottom() - track.height() * m_position);
    } else {
        filled.setLeft(track.left() + track.width() * qMin(m_origin, m_position));
        filled.setRight(track.left() + track.width() * qMax(m_origin, m_position));
    }
    painter.save();
    painter.setClipPath(outline);
    painter.fillRect(filled, vertical ? QColor(242, 242, 247) : QColor(255, 255, 255, isEnabled() ? 51 : 20));
    if (!vertical) {
        // The grip shows that the row can be dragged.
        constexpr qreal GripWidth = 18;
        const qreal x = track.left() + 10 + (track.width() - 20 - GripWidth) * m_position;
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(255, 255, 255, isEnabled() ? 230 : 76));
        painter.drawRoundedRect(QRectF(x, track.bottom() - 7, GripWidth, 4), 2, 2);
    }
    painter.restore();

    if (vertical) {
        constexpr int Extent = 20;
        const QPointF origin(track.center().x() - Extent / 2.0, track.bottom() - 8 - Extent);
        const bool covered = filled.top() < origin.y() + Extent / 2.0;
        painter.drawPixmap(origin,
                           glyphPixmap(m_glyph,
                                       covered ? Colors::inverseText() : Colors::text(),
                                       Extent,
                                       devicePixelRatioF()));
        if (!m_caption.isEmpty()) {
            const QRectF caption(0, track.bottom(), width(), CaptionHeight);
            painter.setPen(Colors::text());
            painter.setFont(KisIOSTouch::font(this, 13, QFont::DemiBold));
            painter.drawText(caption.adjusted(0, 3, 0, -13), Qt::AlignCenter, m_valueText);
            painter.setPen(Colors::secondaryText());
            painter.setFont(KisIOSTouch::font(this, 11));
            painter.drawText(caption.adjusted(0, 17, 0, 0),
                             Qt::AlignCenter,
                             painter.fontMetrics().elidedText(m_caption, Qt::ElideRight, width()));
        }
    } else {
        QColor color = Colors::text();
        if (!isEnabled()) {
            color.setAlphaF(0.32);
        }
        const QRectF area = track.adjusted(13, 0, -13, 0);
        painter.setPen(color);
        painter.setFont(KisIOSTouch::font(this, 15, QFont::DemiBold));
        painter.drawText(area, Qt::AlignVCenter | Qt::AlignRight, m_valueText);
        const qreal valueWidth = QFontMetricsF(painter.font()).horizontalAdvance(m_valueText);
        painter.setFont(KisIOSTouch::font(this, 15));
        const QString name = painter.fontMetrics().elidedText(accessibleName(),
                                                              Qt::ElideRight,
                                                              qMax(0, int(area.width() - valueWidth - 10)));
        painter.drawText(area, Qt::AlignVCenter | Qt::AlignLeft, name);
    }

    if (m_keyboardFocus) {
        painter.setPen(QPen(Colors::tint(), 2));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(track.adjusted(1, 1, -1, -1), 12, 12);
    }
}

void TrackSlider::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) {
        event->ignore();
        return;
    }
    event->accept();
    m_pressed = true;
    m_dragging = false;
    m_pressPoint = event->position();
    m_pressPosition = m_position;
    if (m_orientation == Qt::Vertical) {
        // Nothing scrolls below a vertical slider, so its bubble opens at once.
        m_dragging = true;
        Q_EMIT dragStarted();
    }
}

void TrackSlider::mouseMoveEvent(QMouseEvent *event)
{
    if (!m_pressed) {
        event->ignore();
        return;
    }
    event->accept();

    const QPointF offset = event->position() - m_pressPoint;
    if (!m_dragging) {
        if (qAbs(offset.x()) < DragThreshold || qAbs(offset.x()) < qAbs(offset.y())) {
            return;
        }
        m_dragging = true;
        // The value starts to move from the current place of the finger.
        m_pressPoint = event->position();
        Q_EMIT dragStarted();
        return;
    }

    const qreal distance = m_orientation == Qt::Vertical ? -offset.y() : offset.x();
    const qreal length = m_orientation == Qt::Vertical ? trackRect().height() : width();
    if (length > 0) {
        changePosition(m_pressPosition + distance / length);
    }
}

void TrackSlider::mouseReleaseEvent(QMouseEvent *event)
{
    event->accept();
    finishDrag();
}

void TrackSlider::keyPressEvent(QKeyEvent *event)
{
    switch (event->key()) {
    case Qt::Key_Up:
    case Qt::Key_Right:
        changePosition(m_position + KeyboardStep);
        break;
    case Qt::Key_Down:
    case Qt::Key_Left:
        changePosition(m_position - KeyboardStep);
        break;
    default:
        QWidget::keyPressEvent(event);
    }
}

void TrackSlider::focusInEvent(QFocusEvent *event)
{
    m_keyboardFocus = isKeyboardFocus(event);
    QWidget::focusInEvent(event);
}

void TrackSlider::focusOutEvent(QFocusEvent *event)
{
    m_keyboardFocus = false;
    QWidget::focusOutEvent(event);
}

void TrackSlider::hideEvent(QHideEvent *event)
{
    finishDrag();
    QWidget::hideEvent(event);
}

void TrackSlider::changePosition(qreal position)
{
    const qreal previous = m_position;
    setPosition(position);
    if (!qFuzzyCompare(1.0 + previous, 1.0 + m_position)) {
        Q_EMIT positionChanged(m_position);
    }
}

void TrackSlider::finishDrag()
{
    const bool wasDragging = m_dragging;
    m_pressed = false;
    m_dragging = false;
    if (wasDragging) {
        Q_EMIT dragFinished();
    }
}

Switch::Switch(const QString &name, QWidget *parent)
    : QAbstractButton(parent)
{
    setAccessibleName(name);
    setCheckable(true);
    setFocusPolicy(Qt::TabFocus);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}

QSize Switch::sizeHint() const
{
    return QSize(SwitchWidth, TouchTarget);
}

void Switch::focusInEvent(QFocusEvent *event)
{
    m_keyboardFocus = isKeyboardFocus(event);
    QAbstractButton::focusInEvent(event);
}

void Switch::focusOutEvent(QFocusEvent *event)
{
    m_keyboardFocus = false;
    QAbstractButton::focusOutEvent(event);
}

void Switch::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    if (!isEnabled()) {
        painter.setOpacity(0.4);
    }
    const QRectF track(0, (height() - SwitchHeight) / 2.0, SwitchWidth, SwitchHeight);
    painter.setBrush(isChecked() ? Colors::positive() : Colors::strongFill());
    painter.drawRoundedRect(track, SwitchHeight / 2.0, SwitchHeight / 2.0);
    const qreal knob = SwitchHeight - 4;
    const qreal left = isChecked() ? track.right() - 2 - knob : track.left() + 2;
    painter.setBrush(Qt::white);
    painter.drawEllipse(QRectF(left, track.top() + 2, knob, knob));
    if (m_keyboardFocus) {
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(Colors::tint(), 2));
        painter.drawRoundedRect(track.adjusted(1, 1, -1, -1), SwitchHeight / 2.0, SwitchHeight / 2.0);
    }
}

SwitchGroup::SwitchGroup(QWidget *parent)
    : QWidget(parent)
    , m_layout(new QVBoxLayout(this))
{
    m_layout->setContentsMargins(0, 0, 0, 0);
    m_layout->setSpacing(0);
}

Switch *SwitchGroup::addSwitch(const QString &name)
{
    auto *row = new SwitchRow(name, this);
    m_rows.append(row);
    m_layout->addWidget(row);
    return row->control;
}

void SwitchGroup::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(Colors::group());
    painter.drawRoundedRect(rect(), 14, 14);

    bool first = true;
    for (const QWidget *row : std::as_const(m_rows)) {
        if (row->isHidden()) {
            continue;
        }
        if (!first) {
            painter.fillRect(QRectF(12, row->y(), width() - 24, 1), Colors::separator());
        }
        first = false;
    }
}

SegmentedControl::SegmentedControl(const QStringList &labels, QWidget *parent)
    : QWidget(parent)
    , m_labels(labels)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setAccessibleName(labels.value(0));
}

int SegmentedControl::currentIndex() const
{
    return m_current;
}

void SegmentedControl::setCurrentIndex(int index)
{
    const int bounded = index >= 0 && index < m_labels.size() ? index : -1;
    if (m_current != bounded) {
        m_current = bounded;
        setAccessibleName(m_labels.value(bounded));
        update();
    }
}

QSize SegmentedControl::sizeHint() const
{
    return QSize(240, TouchTarget);
}

QSize SegmentedControl::minimumSizeHint() const
{
    return QSize(120, TouchTarget);
}

QRectF SegmentedControl::segmentRect(int index) const
{
    const QRectF area = QRectF(rect()).adjusted(2, 4, -2, -4);
    const qreal extent = area.width() / qMax<qsizetype>(1, m_labels.size());
    return QRectF(area.left() + index * extent, area.top(), extent, area.height());
}

int SegmentedControl::segmentAt(const QPointF &point) const
{
    if (!QRectF(rect()).contains(point) || m_labels.isEmpty() || width() <= 0) {
        return -1;
    }
    return qBound(0, int(point.x() * m_labels.size() / width()), int(m_labels.size()) - 1);
}

void SegmentedControl::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(Colors::fill());
    painter.drawRoundedRect(QRectF(rect()).adjusted(0, 2, 0, -2), 10, 10);

    for (int i = 0; i < m_labels.size(); ++i) {
        const QRectF segment = segmentRect(i);
        if (i == m_current || i == m_pressed) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(i == m_current ? QColor(99, 99, 102) : Colors::fill());
            painter.drawRoundedRect(segment, 8, 8);
        }
        painter.setPen(Colors::text());
        painter.setFont(KisIOSTouch::font(this, 14, QFont::Medium));
        painter.drawText(segment.adjusted(4, 0, -4, 0),
                         Qt::AlignCenter,
                         painter.fontMetrics().elidedText(m_labels.at(i), Qt::ElideRight, int(segment.width()) - 8));
    }
}

void SegmentedControl::mousePressEvent(QMouseEvent *event)
{
    event->accept();
    m_pressed = segmentAt(event->position());
    update();
}

void SegmentedControl::mouseReleaseEvent(QMouseEvent *event)
{
    event->accept();
    const int pressed = m_pressed;
    m_pressed = -1;
    update();
    if (pressed >= 0 && segmentAt(event->position()) == pressed && pressed != m_current) {
        setCurrentIndex(pressed);
        Q_EMIT activated(pressed);
    }
}

ChipBar::ChipBar(QWidget *parent)
    : QScrollArea(parent)
    , m_content(new QWidget(this))
    , m_layout(new QHBoxLayout(m_content))
{
    prepareScrollArea(this);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_layout->setContentsMargins(0, 0, 0, 0);
    m_layout->setSpacing(6);
    m_layout->setSizeConstraint(QLayout::SetFixedSize);
    setWidget(m_content);
    // The scroll area turns this on for its content.
    m_content->setAutoFillBackground(false);
}

void ChipBar::setChips(const QStringList &labels)
{
    qDeleteAll(m_chips);
    m_chips.clear();
    m_current = -1;
    for (int i = 0; i < labels.size(); ++i) {
        auto *chip = new Chip(labels.at(i), m_content);
        connect(chip, &QAbstractButton::clicked, this, [this, i] {
            const bool changed = m_current != i;
            // The button toggles itself on a second tap, so it is set again.
            setCurrentIndex(i);
            if (changed) {
                Q_EMIT activated(i);
            }
        });
        m_chips.append(chip);
        m_layout->addWidget(chip);
        chip->show();
    }
    m_content->adjustSize();
}

int ChipBar::currentIndex() const
{
    return m_current;
}

void ChipBar::setCurrentIndex(int index)
{
    m_current = index >= 0 && index < m_chips.size() ? index : -1;
    for (int i = 0; i < m_chips.size(); ++i) {
        m_chips.at(i)->setChecked(i == m_current);
    }
    if (m_current >= 0) {
        ensureWidgetVisible(m_chips.at(m_current), 24, 0);
    }
}

QSize ChipBar::sizeHint() const
{
    return QSize(240, TouchTarget);
}

QSize ChipBar::minimumSizeHint() const
{
    return QSize(80, TouchTarget);
}

WideButton::WideButton(const QString &text, QWidget *parent)
    : QAbstractButton(parent)
{
    setText(text);
    setAccessibleName(text);
    setFocusPolicy(Qt::TabFocus);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

QSize WideButton::sizeHint() const
{
    return QSize(120, RowHeight + 2);
}

QSize WideButton::minimumSizeHint() const
{
    return QSize(60, RowHeight + 2);
}

void WideButton::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(isDown() ? Colors::strongFill() : Colors::fill());
    painter.drawRoundedRect(rect(), 14, 14);
    QColor color(64, 156, 255);
    if (!isEnabled()) {
        color = Colors::secondaryText();
        color.setAlphaF(0.35);
    }
    painter.setPen(color);
    painter.setFont(KisIOSTouch::font(this, 15, QFont::DemiBold));
    painter.drawText(rect().adjusted(10, 0, -10, 0),
                     Qt::AlignCenter,
                     painter.fontMetrics().elidedText(text(), Qt::ElideRight, width() - 20));
}

ChoiceRow::ChoiceRow(const QString &name, const QStringList &options, QWidget *parent)
    : QAbstractButton(parent)
    , m_options(options)
{
    setText(name);
    setAccessibleName(name);
    setAccessibleDescription(options.value(0));
    setFocusPolicy(Qt::TabFocus);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    connect(this, &QAbstractButton::clicked, this, &ChoiceRow::showOptions);
}

int ChoiceRow::currentIndex() const
{
    return m_current;
}

void ChoiceRow::setCurrentIndex(int index)
{
    m_current = qBound(0, index, qMax(0, int(m_options.size()) - 1));
    setAccessibleDescription(m_options.value(m_current));
    update();
}

QSize ChoiceRow::sizeHint() const
{
    return QSize(240, RowHeight + 14);
}

QSize ChoiceRow::minimumSizeHint() const
{
    return QSize(120, RowHeight + 14);
}

void ChoiceRow::showOptions()
{
    auto *menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    prepareMenu(menu);
    for (int i = 0; i < m_options.size(); ++i) {
        QAction *option = menu->addAction(m_options.at(i));
        option->setCheckable(true);
        option->setChecked(i == m_current);
        connect(option, &QAction::triggered, this, [this, i] {
            if (m_current != i) {
                setCurrentIndex(i);
                Q_EMIT activated(i);
            }
        });
    }
    menu->popup(mapToGlobal(QPoint(0, height() + 4)));
}

void ChoiceRow::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(isDown() ? Colors::strongFill() : Colors::group());
    painter.drawRoundedRect(rect(), 14, 14);
    painter.setOpacity(isEnabled() ? 1.0 : 0.4);

    constexpr int Extent = 20;
    const QRectF area = QRectF(rect()).adjusted(12, 0, -12 - Extent - 4, 0);
    painter.drawPixmap(QPointF(area.right() + 4, (height() - Extent) / 2.0),
                       glyphPixmap(Glyph::Expand, Colors::secondaryText(), Extent, devicePixelRatioF()));
    painter.setPen(Colors::secondaryText());
    painter.setFont(KisIOSTouch::font(this, 13));
    painter.drawText(area.adjusted(0, 8, 0, -height() / 2.0), Qt::AlignVCenter | Qt::AlignLeft, text());
    painter.setPen(Colors::text());
    painter.setFont(KisIOSTouch::font(this, 15, QFont::DemiBold));
    painter.drawText(area.adjusted(0, height() / 2.0 - 2, 0, -7),
                     Qt::AlignVCenter | Qt::AlignLeft,
                     painter.fontMetrics().elidedText(m_options.value(m_current), Qt::ElideRight, int(area.width())));
}

OptionStrip::OptionStrip(const QString &name, QWidget *parent)
    : QWidget(parent)
{
    setAccessibleName(name);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void OptionStrip::setOptions(const QList<Option> &options)
{
    m_options = options;
    m_visible.clear();
    QStringList checked;
    for (int i = 0; i < m_options.size(); ++i) {
        if (m_options.at(i).visible) {
            m_visible.append(i);
            if (m_options.at(i).checked) {
                checked.append(m_options.at(i).name);
            }
        }
    }
    setAccessibleDescription(checked.join(QStringLiteral(", ")));
    updateGeometry();
    update();
}

int OptionStrip::columns() const
{
    const int count = int(m_visible.size());
    return count <= 5 ? qMax(1, count) : (count % 3 == 0 ? 3 : 4);
}

int OptionStrip::rows() const
{
    return (int(m_visible.size()) + columns() - 1) / columns();
}

int OptionStrip::cellHeight() const
{
    const bool icons = std::any_of(m_options.cbegin(), m_options.cend(), [](const Option &option) {
        return !option.icon.isNull();
    });
    return icons ? 70 : TouchTarget;
}

QSize OptionStrip::sizeHint() const
{
    return QSize(240, rows() * cellHeight());
}

QSize OptionStrip::minimumSizeHint() const
{
    return QSize(120, rows() * cellHeight());
}

QRectF OptionStrip::cellRect(int position) const
{
    const qreal extent = qreal(width()) / columns();
    return QRectF(position % columns() * extent, position / columns() * cellHeight(), extent, cellHeight());
}

int OptionStrip::optionAt(const QPointF &point) const
{
    for (int i = 0; i < m_visible.size(); ++i) {
        if (cellRect(i).contains(point)) {
            return m_visible.at(i);
        }
    }
    return -1;
}

void OptionStrip::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(Colors::group());
    painter.drawRoundedRect(rect(), 14, 14);

    const int nameSize = columns() > 4 ? 11 : 12;
    for (int i = 0; i < m_visible.size(); ++i) {
        const Option &option = m_options.at(m_visible.at(i));
        const QRectF cell = cellRect(i).adjusted(3, 3, -3, -3);
        if (option.checked || m_visible.at(i) == m_pressed) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(option.checked ? Colors::tint() : Colors::strongFill());
            painter.drawRoundedRect(cell, 11, 11);
        }
        QColor color = Colors::text();
        color.setAlphaF(option.enabled && isEnabled() ? 1.0 : 0.35);

        QRectF nameArea = cell;
        if (!option.icon.isNull()) {
            constexpr int Extent = 24;
            // The icons of the application follow its theme. Here they are always light.
            QPixmap icon = option.icon.pixmap(QSize(Extent, Extent), devicePixelRatioF());
            QPainter tint(&icon);
            tint.setCompositionMode(QPainter::CompositionMode_SourceIn);
            tint.fillRect(QRect(0, 0, Extent, Extent), color);
            tint.end();
            painter.drawPixmap(QPointF(cell.center().x() - Extent / 2.0, cell.top() + 6), icon);
            nameArea.setTop(cell.top() + 6 + Extent + 2);
        }
        painter.setPen(color);
        // A long name is a little smaller, a name of several words takes two lines.
        int pixels = option.icon.isNull() ? 15 : nameSize;
        painter.setFont(KisIOSTouch::font(this, pixels, QFont::DemiBold));
        const auto longestWord = [&painter, &option] {
            qreal width = 0;
            const QStringList words = option.name.split(QLatin1Char(' '));
            for (const QString &word : words) {
                width = qMax(width, QFontMetricsF(painter.font()).horizontalAdvance(word));
            }
            return width;
        };
        while (pixels > 11 && longestWord() > nameArea.width()) {
            painter.setFont(KisIOSTouch::font(this, --pixels, QFont::DemiBold));
        }
        const QFontMetricsF metrics(painter.font());
        if (metrics.horizontalAdvance(option.name) > nameArea.width() && option.name.contains(QLatin1Char(' '))
            && nameArea.height() >= 2 * metrics.height() - 2) {
            painter.drawText(nameArea, Qt::AlignCenter | Qt::TextWordWrap, option.name);
        } else {
            painter.drawText(nameArea, Qt::AlignCenter, metrics.elidedText(option.name, Qt::ElideRight, nameArea.width()));
        }
    }
}

void OptionStrip::mousePressEvent(QMouseEvent *event)
{
    event->accept();
    m_pressed = optionAt(event->position());
    if (m_pressed >= 0 && !m_options.at(m_pressed).enabled) {
        m_pressed = -1;
    }
    update();
}

void OptionStrip::mouseReleaseEvent(QMouseEvent *event)
{
    event->accept();
    const int pressed = std::exchange(m_pressed, -1);
    update();
    if (pressed >= 0 && pressed < m_options.size() && pressed == optionAt(event->position())) {
        Q_EMIT activated(pressed);
    }
}

namespace
{
class StepButton final : public QAbstractButton
{
public:
    StepButton(const QString &name, bool increase, QWidget *parent)
        : QAbstractButton(parent)
        , m_increase(increase)
    {
        setAccessibleName(name);
        setFixedSize(TouchTarget + 4, TouchTarget);
        setAutoRepeat(true);
        setAutoRepeatDelay(400);
        setAutoRepeatInterval(60);
    }

protected:
    bool hitButton(const QPoint &) const override
    {
        return true;
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(isDown() ? Colors::strongFill() : Colors::fill());
        painter.drawRoundedRect(rect().adjusted(0, 4, 0, -4), 10, 10);
        QColor color = Colors::text();
        color.setAlphaF(isEnabled() ? 1.0 : 0.35);
        painter.setPen(QPen(color, 2, Qt::SolidLine, Qt::RoundCap));
        const QPointF center = QRectF(rect()).center();
        painter.drawLine(center - QPointF(7, 0), center + QPointF(7, 0));
        if (m_increase) {
            painter.drawLine(center - QPointF(0, 7), center + QPointF(0, 7));
        }
    }

private:
    bool m_increase;
};
}

StepperRow::StepperRow(const QString &name, QWidget *parent)
    : QWidget(parent)
    , m_edit(new QLineEdit(this))
{
    setAccessibleName(name);
    setFixedHeight(RowHeight + 4);
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(12, 0, 8, 0);
    layout->setSpacing(6);

    auto *label = new QLabel(name, this);
    label->setFont(KisIOSTouch::font(this, 15));
    label->setStyleSheet(QStringLiteral("color: white; background: transparent;"));
    label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    label->setWordWrap(true);
    layout->addWidget(label, 1);

    m_edit->setAccessibleName(name);
    m_edit->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_edit->setFixedSize(92, TouchTarget);
    m_edit->installEventFilter(this);
    m_edit->setFont(KisIOSTouch::font(this, 15, QFont::DemiBold));
    m_edit->setInputMethodHints(Qt::ImhFormattedNumbersOnly);
    m_edit->setStyleSheet(QStringLiteral(
        "QLineEdit { background: rgba(120, 120, 128, 61); color: white; border: 0; border-radius: 10px;"
        " margin: 4px 0; padding: 0 8px; selection-background-color: #0a84ff; }"));
    layout->addWidget(m_edit);
    connect(m_edit, &QLineEdit::editingFinished, this, [this] {
        if (m_edit->text() != m_text) {
            Q_EMIT edited(m_edit->text());
        }
        // The text of a refused number returns to the last one.
        m_edit->setText(m_text);
    });

    auto *less = new StepButton(QStringLiteral("−"), false, this);
    auto *more = new StepButton(QStringLiteral("+"), true, this);
    connect(less, &QAbstractButton::clicked, this, [this] { Q_EMIT stepped(-1); });
    connect(more, &QAbstractButton::clicked, this, [this] { Q_EMIT stepped(1); });
    layout->addWidget(less);
    layout->addWidget(more);
}

bool StepperRow::eventFilter(QObject *watched, QEvent *event)
{
    switch (event->type()) {
    case QEvent::FocusIn:
        if (watched == m_edit) {
            qApp->installEventFilter(this);
        }
        break;
    case QEvent::FocusOut:
    case QEvent::Hide:
        if (watched == m_edit) {
            qApp->removeEventFilter(this);
        }
        break;
    case QEvent::MouseButtonPress:
    case QEvent::TabletPress:
    case QEvent::TouchBegin:
        // A tap anywhere else commits the number, as nothing there takes the focus.
        if (watched != m_edit && watched->isWidgetType() && m_edit->hasFocus()) {
            m_edit->clearFocus();
        }
        break;
    default:
        break;
    }
    return QWidget::eventFilter(watched, event);
}

void StepperRow::setValueText(const QString &text)
{
    m_text = text;
    if (!m_edit->hasFocus() || !m_edit->isModified()) {
        m_edit->setText(text);
        // The whole number is visible, also a long one.
        const int width = QFontMetrics(m_edit->font()).horizontalAdvance(text) + 28;
        m_edit->setFixedWidth(qBound(92, width, 130));
    }
}

void StepperRow::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(Colors::group());
    painter.drawRoundedRect(rect(), 14, 14);
}

Panel::Panel(const QString &title, const QString &pinName, const QString &closeName, QWidget *parent)
    : Surface(Colors::panel(), PanelRadius, parent)
    , m_header(new QHBoxLayout)
    , m_contentLayout(new QVBoxLayout)
    , m_pinButton(new IconButton(Glyph::Pin, pinName, this))
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 4, 0, 0);
    layout->setSpacing(0);

    m_header->setContentsMargins(16, 0, 6, 0);
    m_header->setSpacing(0);
    auto *label = new QLabel(title, this);
    label->setFont(KisIOSTouch::font(this, 17, QFont::Bold));
    label->setStyleSheet(QStringLiteral("color: white; background: transparent;"));
    m_header->addWidget(label, 1);

    m_pinButton->setCheckable(true);
    m_pinButton->setCheckedGlyphColor(Colors::tint());
    connect(m_pinButton, &QAbstractButton::toggled, this, &Panel::pinnedChanged);
    m_header->addWidget(m_pinButton);

    auto *closeButton = new IconButton(Glyph::Close, closeName, this);
    connect(closeButton, &QAbstractButton::clicked, this, &Panel::closeRequested);
    m_header->addWidget(closeButton);
    layout->addLayout(m_header);

    m_contentLayout->setContentsMargins(12, 0, 12, 12);
    m_contentLayout->setSpacing(8);
    layout->addLayout(m_contentLayout, 1);
}

QVBoxLayout *Panel::contentLayout() const
{
    return m_contentLayout;
}

void Panel::addHeaderButton(IconButton *button)
{
    m_header->insertWidget(m_header->indexOf(m_pinButton), button);
}

bool Panel::isPinned() const
{
    return m_pinButton->isChecked();
}

void Panel::setPinned(bool pinned)
{
    m_pinButton->setChecked(pinned);
}

ValueBubble::ValueBubble(QWidget *parent)
    : Surface(Colors::panel(), 20, parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
}

void ValueBubble::setBrush(qreal diameter, qreal opacity, const QString &text)
{
    m_diameter = qMax(1.0, diameter);
    m_opacity = qBound(0.0, opacity, 1.0);
    m_text = text;
    update();
}

QSize ValueBubble::sizeHint() const
{
    return QSize(148, 168);
}

void ValueBubble::paintEvent(QPaintEvent *event)
{
    Surface::paintEvent(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    const QRectF paper(12, 12, width() - 24, height() - 56);
    QPainterPath clip;
    clip.addRoundedRect(paper, 12, 12);
    painter.fillPath(clip, Qt::white);
    painter.save();
    painter.setClipPath(clip);
    painter.setPen(Qt::NoPen);
    painter.setOpacity(m_opacity);
    painter.setBrush(QColor(17, 17, 17));
    // A brush larger than the paper keeps its round shape; the label has its size.
    const qreal diameter = qMin(m_diameter, qMin(paper.width(), paper.height()) - 8);
    painter.drawEllipse(paper.center(), diameter / 2, diameter / 2);
    painter.restore();

    painter.setPen(Colors::text());
    painter.setFont(KisIOSTouch::font(this, 15, QFont::DemiBold));
    painter.drawText(QRectF(8, height() - 44, width() - 16, 44), Qt::AlignCenter, m_text);
}

QLabel *createCaption(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setFont(font(parent, 13));
    label->setWordWrap(true);
    label->setContentsMargins(4, 4, 4, 0);
    label->setStyleSheet(QStringLiteral("color: rgba(235, 235, 245, 158); background: transparent;"));
    return label;
}

void prepareScrollArea(QAbstractScrollArea *area)
{
    area->setFrameShape(QFrame::NoFrame);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    area->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    area->setAutoFillBackground(false);
    area->viewport()->setAutoFillBackground(false);
    area->setStyleSheet(QStringLiteral("QAbstractScrollArea { background: transparent; border: 0; }"));
}

void prepareMenu(QMenu *menu)
{
    // The corners outside of the rounded border stay transparent.
    menu->setWindowFlag(Qt::FramelessWindowHint);
    menu->setWindowFlag(Qt::NoDropShadowWindowHint);
    menu->setAttribute(Qt::WA_TranslucentBackground);
    menu->setStyleSheet(QStringLiteral(
        "QMenu {"
        "  background-color: rgb(44, 44, 46);"
        "  color: white;"
        "  border: 1px solid rgba(255, 255, 255, 26);"
        "  border-radius: 14px;"
        "  padding: 6px;"
        "}"
        "QMenu::item { font-size: 16px; padding: 13px 22px; border-radius: 8px; }"
        "QMenu::item:selected { background-color: rgba(120, 120, 128, 102); }"
        "QMenu::item:disabled { color: rgba(235, 235, 245, 76); }"
        "QMenu::separator { height: 1px; background: rgba(255, 255, 255, 26); margin: 4px 12px; }"));
}
}
