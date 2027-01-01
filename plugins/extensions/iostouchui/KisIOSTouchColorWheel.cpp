/*
 * SPDX-FileCopyrightText: 2027 The Krita iPadOS Port Contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "KisIOSTouchColorWheel.h"

#include <QConicalGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QtMath>

#include <array>
#include <cmath>

namespace KisIOSTouch
{
namespace
{
constexpr qreal RingShare = 0.8;
constexpr qreal TriangleGap = 5.0;
constexpr int MenuExtent = 324;
constexpr int MenuItemExtent = 58;
constexpr int MenuWheelExtent = 168;
constexpr qreal MenuItemDistance = 122.0;

/// The shares of the three corners at a point. They add up to one.
std::array<qreal, 3> cornerShares(const QPolygonF &corners, const QPointF &point)
{
    const QPointF a = corners.at(0);
    const QPointF b = corners.at(1);
    const QPointF c = corners.at(2);
    const qreal area = (b.y() - c.y()) * (a.x() - c.x()) + (c.x() - b.x()) * (a.y() - c.y());
    if (qFuzzyIsNull(area)) {
        return {0.0, 0.0, 1.0};
    }
    const qreal first = ((b.y() - c.y()) * (point.x() - c.x()) + (c.x() - b.x()) * (point.y() - c.y())) / area;
    const qreal second = ((c.y() - a.y()) * (point.x() - c.x()) + (a.x() - c.x()) * (point.y() - c.y())) / area;
    return {first, second, 1.0 - first - second};
}

/// The place inside of the triangle that is nearest to a point.
QPointF nearestInside(const QPolygonF &corners, const QPointF &point)
{
    const std::array<qreal, 3> shares = cornerShares(corners, point);
    if (shares[0] >= 0 && shares[1] >= 0 && shares[2] >= 0) {
        return point;
    }

    QPointF nearest = corners.at(0);
    qreal nearestDistance = -1;
    for (int i = 0; i < 3; ++i) {
        const QPointF from = corners.at(i);
        const QPointF edge = corners.at((i + 1) % 3) - from;
        const qreal length = QPointF::dotProduct(edge, edge);
        const qreal place = length > 0 ? qBound(0.0, QPointF::dotProduct(point - from, edge) / length, 1.0) : 0.0;
        const QPointF candidate = from + edge * place;
        const QPointF offset = point - candidate;
        const qreal distance = QPointF::dotProduct(offset, offset);
        if (nearestDistance < 0 || distance < nearestDistance) {
            nearestDistance = distance;
            nearest = candidate;
        }
    }
    return nearest;
}

void drawMarker(QPainter *painter, const QPointF &center, qreal radius, const QColor &color)
{
    painter->setPen(QPen(QColor(0, 0, 0, 90), 1));
    painter->setBrush(Qt::white);
    painter->drawEllipse(center, radius, radius);
    painter->setPen(Qt::NoPen);
    painter->setBrush(color);
    painter->drawEllipse(center, radius - 2.5, radius - 2.5);
}
}

QColor Hsv::toColor() const
{
    return QColor::fromHsvF(float(qBound(0.0, hue, 1.0)),
                            float(qBound(0.0, saturation, 1.0)),
                            float(qBound(0.0, value, 1.0)));
}

ColorWheel::ColorWheel(const QString &name, QWidget *parent)
    : QWidget(parent)
{
    setAccessibleName(name);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

Hsv ColorWheel::color() const
{
    return m_color;
}

void ColorWheel::setColor(const Hsv &color)
{
    m_color = color;
    update();
}

QSize ColorWheel::sizeHint() const
{
    return QSize(240, 240);
}

QSize ColorWheel::minimumSizeHint() const
{
    return QSize(130, 130);
}

qreal ColorWheel::outerRadius() const
{
    return qMax(10.0, qMin(width(), height()) / 2.0 - 1.0);
}

qreal ColorWheel::innerRadius() const
{
    return outerRadius() * RingShare;
}

QPolygonF ColorWheel::triangle() const
{
    const QPointF center = QRectF(rect()).center();
    const qreal radius = innerRadius() - TriangleGap;
    QPolygonF corners;
    for (int i = 0; i < 3; ++i) {
        const qreal angle = 2 * M_PI * (m_color.hue + i / 3.0);
        corners.append(center + radius * QPointF(std::cos(angle), std::sin(angle)));
    }
    return corners;
}

void ColorWheel::updateTriangleImage()
{
    const qreal ratio = devicePixelRatioF();
    const QSize pixels = (QSizeF(size()) * ratio).toSize();
    if (pixels == m_imageSize && qFuzzyCompare(1.0 + m_imageHue, 1.0 + m_color.hue)) {
        return;
    }
    m_imageSize = pixels;
    m_imageHue = m_color.hue;
    m_triangleImage = QImage(pixels, QImage::Format_RGB32);
    m_triangleImage.fill(Qt::black);

    const QPolygonF corners = triangle();
    const QColor pure = Hsv {m_color.hue, 1.0, 1.0}.toColor();
    const QRectF bounds = corners.boundingRect().adjusted(-2, -2, 2, 2);
    const int top = qBound(0, int(bounds.top() * ratio), pixels.height());
    const int bottom = qBound(0, qCeil(bounds.bottom() * ratio), pixels.height());
    const int left = qBound(0, int(bounds.left() * ratio), pixels.width());
    const int right = qBound(0, qCeil(bounds.right() * ratio), pixels.width());

    // The shares are linear, so a step to the right adds the same amount.
    const std::array<qreal, 3> origin = cornerShares(corners, QPointF());
    const std::array<qreal, 3> next = cornerShares(corners, QPointF(1.0 / ratio, 0));
    const qreal pureStep = next[0] - origin[0];
    const qreal whiteStep = next[1] - origin[1];
    for (int y = top; y < bottom; ++y) {
        auto *line = reinterpret_cast<QRgb *>(m_triangleImage.scanLine(y));
        const std::array<qreal, 3> first = cornerShares(corners, QPointF((left + 0.5) / ratio, (y + 0.5) / ratio));
        qreal pureShare = first[0];
        qreal whiteShare = first[1];
        for (int x = left; x < right; ++x) {
            const qreal p = qBound(0.0, pureShare, 1.0);
            const qreal w = qBound(0.0, whiteShare, 1.0) * 255.0;
            line[x] = qRgb(qMin(255, qRound(pure.red() * p + w)),
                           qMin(255, qRound(pure.green() * p + w)),
                           qMin(255, qRound(pure.blue() * p + w)));
            pureShare += pureStep;
            whiteShare += whiteStep;
        }
    }
}

void ColorWheel::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QPointF center = QRectF(rect()).center();

    // The gradient turns against the clock, the hue turns with it.
    QConicalGradient gradient(center, 0);
    for (int i = 0; i <= 12; ++i) {
        gradient.setColorAt(i / 12.0, QColor::fromHsv((360 - i * 30) % 360, 255, 255));
    }
    QPainterPath ring;
    ring.addEllipse(center, outerRadius(), outerRadius());
    QPainterPath hole;
    hole.addEllipse(center, innerRadius(), innerRadius());
    painter.fillPath(ring.subtracted(hole), gradient);

    updateTriangleImage();
    const QPolygonF corners = triangle();
    QPainterPath area;
    area.addPolygon(corners);
    area.closeSubpath();
    QBrush brush(m_triangleImage);
    const qreal ratio = devicePixelRatioF();
    brush.setTransform(QTransform::fromScale(1.0 / ratio, 1.0 / ratio));
    painter.fillPath(area, brush);

    const qreal angle = 2 * M_PI * m_color.hue;
    const qreal middle = (outerRadius() + innerRadius()) / 2;
    drawMarker(&painter,
               center + middle * QPointF(std::cos(angle), std::sin(angle)),
               (outerRadius() - innerRadius()) / 2,
               Hsv {m_color.hue, 1.0, 1.0}.toColor());

    const qreal pureShare = m_color.saturation * m_color.value;
    const qreal whiteShare = m_color.value * (1.0 - m_color.saturation);
    drawMarker(&painter,
               corners.at(0) * pureShare + corners.at(1) * whiteShare
                   + corners.at(2) * (1.0 - pureShare - whiteShare),
               9,
               m_color.toColor());
}

void ColorWheel::pick(const QPointF &point)
{
    if (m_part == Part::Ring) {
        const QPointF offset = point - QRectF(rect()).center();
        qreal hue = std::atan2(offset.y(), offset.x()) / (2 * M_PI);
        if (hue < 0) {
            hue += 1.0;
        }
        m_color.hue = hue;
    } else if (m_part == Part::Triangle) {
        const QPolygonF corners = triangle();
        const std::array<qreal, 3> shares = cornerShares(corners, nearestInside(corners, point));
        m_color.value = qBound(0.0, shares[0] + shares[1], 1.0);
        // Black keeps the saturation, so that the way back is the same.
        if (m_color.value > 0.001) {
            m_color.saturation = qBound(0.0, shares[0] / m_color.value, 1.0);
        }
    } else {
        return;
    }
    update();
    Q_EMIT colorPicked(m_color);
}

void ColorWheel::mousePressEvent(QMouseEvent *event)
{
    const QPointF offset = event->position() - QRectF(rect()).center();
    const qreal distance = std::hypot(offset.x(), offset.y());
    if (event->button() != Qt::LeftButton || distance > outerRadius() + 6) {
        event->ignore();
        return;
    }
    event->accept();
    m_part = distance >= innerRadius() - TriangleGap / 2 ? Part::Ring : Part::Triangle;
    pick(event->position());
}

void ColorWheel::mouseMoveEvent(QMouseEvent *event)
{
    event->accept();
    pick(event->position());
}

void ColorWheel::mouseReleaseEvent(QMouseEvent *event)
{
    event->accept();
    m_part = Part::None;
}

void ColorWheel::hideEvent(QHideEvent *event)
{
    m_part = Part::None;
    QWidget::hideEvent(event);
}

SwatchGrid::SwatchGrid(const QString &name, QWidget *parent)
    : QWidget(parent)
{
    setAccessibleName(name);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void SwatchGrid::setColors(const QList<QColor> &colors)
{
    m_colors = colors.mid(0, Columns * Rows);
    update();
}

QSize SwatchGrid::sizeHint() const
{
    return QSize(Columns * TouchTarget, Rows * TouchTarget);
}

QSize SwatchGrid::minimumSizeHint() const
{
    return QSize(Columns * 30, Rows * TouchTarget);
}

QRectF SwatchGrid::cell(int index) const
{
    const qreal cellWidth = qreal(width()) / Columns;
    const qreal cellHeight = qreal(height()) / Rows;
    return QRectF((index % Columns) * cellWidth, (index / Columns) * cellHeight, cellWidth, cellHeight);
}

int SwatchGrid::indexAt(const QPointF &point) const
{
    for (int i = 0; i < m_colors.size(); ++i) {
        if (cell(i).contains(point)) {
            return i;
        }
    }
    return -1;
}

void SwatchGrid::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    for (int i = 0; i < Columns * Rows; ++i) {
        const bool filled = i < m_colors.size();
        const qreal inset = i == m_pressed ? 5.5 : 3.5;
        painter.setPen(QPen(Colors::separator(), 1));
        painter.setBrush(filled ? m_colors.at(i) : Colors::group());
        painter.drawRoundedRect(cell(i).adjusted(inset, inset, -inset, -inset), 9, 9);
    }
}

void SwatchGrid::mousePressEvent(QMouseEvent *event)
{
    event->accept();
    m_pressed = indexAt(event->position());
    update();
}

void SwatchGrid::mouseReleaseEvent(QMouseEvent *event)
{
    event->accept();
    const int pressed = m_pressed;
    m_pressed = -1;
    update();
    if (pressed >= 0 && indexAt(event->position()) == pressed) {
        Q_EMIT activated(pressed);
    }
}

RadialMenu::RadialMenu(const QString &wheelName, QWidget *parent)
    : QWidget(parent)
    , m_wheel(new ColorWheel(wheelName, this))
{
    // The corners of the widget belong to the canvas.
    setAttribute(Qt::WA_NoSystemBackground);
    resize(sizeHint());
}

void RadialMenu::setItems(const QList<Item> &items)
{
    m_items = items;
    m_pressed = -1;
    update();
}

ColorWheel *RadialMenu::wheel() const
{
    return m_wheel;
}

QSize RadialMenu::sizeHint() const
{
    return QSize(MenuExtent, MenuExtent);
}

QPointF RadialMenu::itemCenter(int index) const
{
    const qreal angle = -M_PI / 2 + 2 * M_PI * index / qMax<qsizetype>(1, m_items.size());
    return QRectF(rect()).center() + MenuItemDistance * QPointF(std::cos(angle), std::sin(angle));
}

int RadialMenu::itemAt(const QPointF &point) const
{
    for (int i = 0; i < m_items.size(); ++i) {
        const QPointF offset = point - itemCenter(i);
        if (std::hypot(offset.x(), offset.y()) <= MenuItemExtent / 2.0 + 3) {
            return i;
        }
    }
    return -1;
}

void RadialMenu::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    const int margin = (width() - MenuWheelExtent) / 2;
    m_wheel->setGeometry(margin, (height() - MenuWheelExtent) / 2, MenuWheelExtent, MenuWheelExtent);
    // The square corners of the wheel would cover the items.
    m_wheel->setMask(QRegion(m_wheel->rect(), QRegion::Ellipse));
    setMask(QRegion(rect(), QRegion::Ellipse));
}

void RadialMenu::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.setPen(QPen(Colors::separator(), 1));
    painter.setBrush(Colors::panel());
    painter.drawEllipse(QRectF(rect()).adjusted(2, 2, -2, -2));

    for (int i = 0; i < m_items.size(); ++i) {
        const Item &item = m_items.at(i);
        const QPointF center = itemCenter(i);
        const qreal radius = MenuItemExtent / 2.0 - (i == m_pressed ? 2 : 0);
        painter.setPen(Qt::NoPen);
        if (item.checked) {
            painter.setBrush(Colors::tint());
            painter.drawEllipse(center, radius + 3, radius + 3);
        }

        if (item.picture.isNull()) {
            constexpr int Extent = 26;
            painter.setBrush(item.checked ? Colors::text() : i == m_pressed ? Colors::strongFill() : Colors::fill());
            painter.drawEllipse(center, radius, radius);
            painter.drawPixmap(center - QPointF(Extent, Extent) / 2,
                               glyphPixmap(item.glyph,
                                           item.checked ? Colors::inverseText() : Colors::text(),
                                           Extent,
                                           devicePixelRatioF()));
            continue;
        }

        QPainterPath clip;
        clip.addEllipse(center, radius, radius);
        painter.save();
        painter.setClipPath(clip);
        painter.fillPath(clip, Qt::white);
        const QSizeF extent =
            QSizeF(item.picture.size()).scaled(QSizeF(2 * radius, 2 * radius), Qt::KeepAspectRatioByExpanding);
        painter.drawImage(QRectF(center - QPointF(extent.width(), extent.height()) / 2, extent), item.picture);
        painter.restore();
    }
}

void RadialMenu::mousePressEvent(QMouseEvent *event)
{
    event->accept();
    m_pressed = itemAt(event->position());
    update();
}

void RadialMenu::mouseReleaseEvent(QMouseEvent *event)
{
    event->accept();
    const int pressed = m_pressed;
    m_pressed = -1;
    update();
    if (pressed >= 0 && itemAt(event->position()) == pressed) {
        Q_EMIT activated(pressed);
    }
}

void RadialMenu::hideEvent(QHideEvent *event)
{
    m_pressed = -1;
    QWidget::hideEvent(event);
}
}
