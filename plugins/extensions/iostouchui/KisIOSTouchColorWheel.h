/*
 * SPDX-FileCopyrightText: 2027 The Krita iPadOS Port Contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef KIS_IOS_TOUCH_COLOR_WHEEL_H
#define KIS_IOS_TOUCH_COLOR_WHEEL_H

#include "KisIOSTouchControls.h"

#include <QImage>
#include <QList>
#include <QPolygonF>
#include <QWidget>

/**
 * Color controls and the quick menu of the touch interface. They depend on Qt
 * only and know nothing of the color management of the application.
 */
namespace KisIOSTouch
{
/// All parts are between 0 and 1.
struct Hsv {
    qreal hue {0.0};
    qreal saturation {0.0};
    qreal value {0.0};

    QColor toColor() const;
};

/// A hue ring around a triangle with the saturation and the value.
class ColorWheel final : public QWidget
{
    Q_OBJECT
public:
    explicit ColorWheel(const QString &name, QWidget *parent = nullptr);

    Hsv color() const;
    /// Changes the color without emitting a signal.
    void setColor(const Hsv &color);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

Q_SIGNALS:
    void colorPicked(const KisIOSTouch::Hsv &color);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    enum class Part { None, Ring, Triangle };

    qreal outerRadius() const;
    qreal innerRadius() const;
    /// The corners of the pure hue, white and black.
    QPolygonF triangle() const;
    void pick(const QPointF &point);
    void updateTriangleImage();

    Hsv m_color;
    Part m_part {Part::None};
    QImage m_triangleImage;
    qreal m_imageHue {-1.0};
    QSize m_imageSize;
};

/// Two rows of color squares.
class SwatchGrid final : public QWidget
{
    Q_OBJECT
public:
    static constexpr int Columns = 7;
    static constexpr int Rows = 2;

    explicit SwatchGrid(const QString &name, QWidget *parent = nullptr);
    void setColors(const QList<QColor> &colors);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

Q_SIGNALS:
    void activated(int index);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    QRectF cell(int index) const;
    int indexAt(const QPointF &point) const;

    QList<QColor> m_colors;
    int m_pressed {-1};
};

/// A round menu around the tip of the pen, with a color wheel in its center.
class RadialMenu final : public QWidget
{
    Q_OBJECT
public:
    struct Item {
        QString name;
        /// A picture replaces the glyph.
        QImage picture;
        Glyph glyph {Glyph::None};
        bool checked {false};
    };

    RadialMenu(const QString &wheelName, QWidget *parent = nullptr);

    void setItems(const QList<Item> &items);
    ColorWheel *wheel() const;
    /// The center of an item, for the layout and for tests.
    QPointF itemCenter(int index) const;

    QSize sizeHint() const override;

Q_SIGNALS:
    void activated(int index);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    int itemAt(const QPointF &point) const;

    QList<Item> m_items;
    ColorWheel *m_wheel;
    int m_pressed {-1};
};
}

#endif // KIS_IOS_TOUCH_COLOR_WHEEL_H
