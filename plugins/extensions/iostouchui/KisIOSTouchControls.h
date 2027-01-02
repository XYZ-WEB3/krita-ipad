/*
 * SPDX-FileCopyrightText: 2027 The Krita iPadOS Port Contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef KIS_IOS_TOUCH_CONTROLS_H
#define KIS_IOS_TOUCH_CONTROLS_H

#include <QAbstractButton>
#include <QColor>
#include <QFrame>
#include <QIcon>
#include <QPixmap>
#include <QPointer>
#include <QScrollArea>
#include <QStringList>
#include <QToolButton>

#include <functional>
#include <optional>

class QBoxLayout;
class QHBoxLayout;
class QLabel;
class QLineEdit;
class QMenu;
class QVBoxLayout;

/**
 * Controls of the drawing interface for touch screens. They follow the sizes,
 * colors and behavior of the iPadOS controls, and depend on Qt only.
 */
namespace KisIOSTouch
{
/// The smallest touch target that the platform guidelines allow.
constexpr int TouchTarget = 44;
constexpr int CapsulePadding = 3;
constexpr int CapsuleHeight = TouchTarget + 2 * CapsulePadding;
constexpr int PanelRadius = 22;
constexpr int RowHeight = 44;

namespace Colors
{
inline QColor bar() { return QColor(37, 37, 40, 240); }
inline QColor panel() { return QColor(32, 32, 35, 248); }
inline QColor fill() { return QColor(120, 120, 128, 61); }
inline QColor strongFill() { return QColor(120, 120, 128, 102); }
inline QColor group() { return QColor(120, 120, 128, 41); }
inline QColor separator() { return QColor(255, 255, 255, 26); }
inline QColor text() { return QColor(255, 255, 255); }
inline QColor secondaryText() { return QColor(235, 235, 245, 158); }
inline QColor inverseText() { return QColor(28, 28, 30); }
inline QColor tint() { return QColor(10, 132, 255); }
inline QColor positive() { return QColor(48, 209, 88); }
inline QColor favorite() { return QColor(255, 214, 10); }
}

enum class Glyph {
    None,
    Back,
    More,
    Hide,
    Show,
    Brush,
    Smudge,
    Eraser,
    Layers,
    Select,
    Transform,
    Fill,
    Shapes,
    Assistants,
    Text,
    Sampler,
    Undo,
    Redo,
    Pin,
    Close,
    Star,
    StarFilled,
    Size,
    Opacity,
    Forward,
    Add,
    Visible,
    Hidden,
    Duplicate,
    MergeDown,
    MoveUp,
    MoveDown,
    Delete,
    Expand,
};

QPixmap glyphPixmap(Glyph glyph, const QColor &color, int extent, qreal devicePixelRatio);

/// The regular font of the application with a size in points of the platform.
QFont font(const QWidget *widget, int pixelSize, QFont::Weight weight = QFont::Normal);

/// A floating rounded background for bars and panels.
class Surface : public QFrame
{
    Q_OBJECT
public:
    Surface(const QColor &color, qreal radius, QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    QColor m_color;
    qreal m_radius;
};

/// A floating bar with a row or a column of buttons.
class Capsule final : public Surface
{
    Q_OBJECT
public:
    explicit Capsule(Qt::Orientation orientation, QWidget *parent = nullptr);

    /// A widget with a stretch takes the free space along the bar.
    void addWidget(QWidget *widget, int stretch = 0);
    void addSeparator();

private:
    QBoxLayout *m_layout;
    Qt::Orientation m_orientation;
};

/// A round button. A checked button is white with a dark glyph.
class IconButton final : public QToolButton
{
    Q_OBJECT
public:
    explicit IconButton(Glyph glyph, const QString &name, QWidget *parent = nullptr);

    void setGlyph(Glyph glyph);
    /// Shows a text after the glyph.
    void setLabel(const QString &label);
    /// Shows a small text below the glyph, in the color of the glyph.
    void setCaption(const QString &caption, const QColor &color = Qt::white);
    /// Limits the width of the label. Longer labels are elided.
    void setMaximumLabelWidth(int width);
    /// Shows a color well in place of the glyph.
    void setWell(const QColor &color);
    /// Draws the glyph of the checked state in this color, without a background.
    void setCheckedGlyphColor(const QColor &color);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    int labelWidth() const;

    Glyph m_glyph;
    QString m_label;
    QString m_caption;
    QColor m_captionColor;
    int m_maximumLabelWidth {QWIDGETSIZE_MAX};
    std::optional<QColor> m_well;
    std::optional<QColor> m_checkedGlyphColor;
};

/**
 * A slider that is dragged from any place of its track. The value changes by
 * the distance of the drag, so touching the track never makes it jump.
 */
class TrackSlider final : public QWidget
{
    Q_OBJECT
public:
    TrackSlider(Qt::Orientation orientation, const QString &name, QWidget *parent = nullptr);

    /// The position between 0 and 1.
    qreal position() const;
    /// Changes the position without emitting a signal.
    void setPosition(qreal position);
    /// The position from which a horizontal track is filled.
    void setOrigin(qreal origin);
    void setGlyph(Glyph glyph);
    void setValueText(const QString &text);
    /// Shows a short name and the value below a vertical track.
    void setCaption(const QString &caption);
    bool isDragging() const;

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

Q_SIGNALS:
    void dragStarted();
    void positionChanged(qreal position);
    void dragFinished();

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void focusInEvent(QFocusEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    QRectF trackRect() const;
    void changePosition(qreal position);
    void finishDrag();

    Qt::Orientation m_orientation;
    Glyph m_glyph {Glyph::None};
    QString m_valueText;
    QString m_caption;
    qreal m_position {0.0};
    qreal m_origin {0.0};
    qreal m_pressPosition {0.0};
    QPointF m_pressPoint;
    bool m_pressed {false};
    bool m_dragging {false};
    bool m_keyboardFocus {false};
};

class Switch final : public QAbstractButton
{
    Q_OBJECT
public:
    explicit Switch(const QString &name, QWidget *parent = nullptr);
    QSize sizeHint() const override;

protected:
    void focusInEvent(QFocusEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private:
    bool m_keyboardFocus {false};
};

/// A rounded group of rows with a switch at the end of each one.
class SwitchGroup final : public QWidget
{
    Q_OBJECT
public:
    explicit SwitchGroup(QWidget *parent = nullptr);
    Switch *addSwitch(const QString &name);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QVBoxLayout *m_layout;
    QList<QWidget *> m_rows;
};

class SegmentedControl final : public QWidget
{
    Q_OBJECT
public:
    explicit SegmentedControl(const QStringList &labels, QWidget *parent = nullptr);

    /// The chosen segment, or -1 if none matches the current state.
    int currentIndex() const;
    /// Changes the segment without emitting a signal.
    void setCurrentIndex(int index);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

Q_SIGNALS:
    void activated(int index);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    QRectF segmentRect(int index) const;
    int segmentAt(const QPointF &point) const;

    QStringList m_labels;
    int m_current {0};
    int m_pressed {-1};
};

/// A row of pill buttons that scrolls sideways. One of them is chosen.
class ChipBar final : public QScrollArea
{
    Q_OBJECT
public:
    explicit ChipBar(QWidget *parent = nullptr);

    void setChips(const QStringList &labels);
    int currentIndex() const;
    void setCurrentIndex(int index);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

Q_SIGNALS:
    void activated(int index);

private:
    QWidget *m_content;
    QHBoxLayout *m_layout;
    QList<QAbstractButton *> m_chips;
    int m_current {-1};
};

/// A full width text button.
class WideButton final : public QAbstractButton
{
    Q_OBJECT
public:
    explicit WideButton(const QString &text, QWidget *parent = nullptr);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;
};

/// A row with a name and the chosen option. A tap opens a menu of the options.
class ChoiceRow final : public QAbstractButton
{
    Q_OBJECT
public:
    ChoiceRow(const QString &name, const QStringList &options, QWidget *parent = nullptr);

    int currentIndex() const;
    /// Changes the option without emitting a signal.
    void setCurrentIndex(int index);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

Q_SIGNALS:
    void activated(int index);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void showOptions();

    QStringList m_options;
    int m_current {0};
};

/**
 * Large cells with an icon and a name. They show a choice, or start commands.
 * Long rows of cells wrap to the next line.
 */
class OptionStrip final : public QWidget
{
    Q_OBJECT
public:
    struct Option {
        QString name;
        QIcon icon;
        bool checked {false};
        bool enabled {true};
        bool visible {true};
    };

    explicit OptionStrip(const QString &name, QWidget *parent = nullptr);

    /// Changes the cells without emitting a signal.
    void setOptions(const QList<Option> &options);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

Q_SIGNALS:
    void activated(int index);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    int columns() const;
    int rows() const;
    int cellHeight() const;
    QRectF cellRect(int position) const;
    int optionAt(const QPointF &point) const;

    QList<Option> m_options;
    /// The indexes of the visible options.
    QList<int> m_visible;
    int m_pressed {-1};
};

/// A row with a name, a number that can be typed, and buttons that change it by a step.
class StepperRow final : public QWidget
{
    Q_OBJECT
public:
    explicit StepperRow(const QString &name, QWidget *parent = nullptr);

    /// Changes the number without emitting a signal. Typing is not interrupted.
    void setValueText(const QString &text);

Q_SIGNALS:
    /// -1 or 1
    void stepped(int direction);
    void edited(const QString &text);

protected:
    void paintEvent(QPaintEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    QLineEdit *m_edit;
    QString m_text;
};

/// A floating panel with a title. A pinned panel stays open while drawing.
class Panel final : public Surface
{
    Q_OBJECT
public:
    Panel(const QString &title, const QString &pinName, const QString &closeName, QWidget *parent = nullptr);

    QVBoxLayout *contentLayout() const;
    /// Adds a button to the title, before the pin.
    void addHeaderButton(IconButton *button);
    bool isPinned() const;
    void setPinned(bool pinned);

Q_SIGNALS:
    void closeRequested();
    void pinnedChanged(bool pinned);

private:
    QHBoxLayout *m_header;
    QVBoxLayout *m_contentLayout;
    IconButton *m_pinButton;
};

/// Shows the value and the real size of the brush next to a dragged slider.
class ValueBubble final : public Surface
{
    Q_OBJECT
public:
    explicit ValueBubble(QWidget *parent = nullptr);
    void setBrush(qreal diameter, qreal opacity, const QString &text);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    qreal m_diameter {1.0};
    qreal m_opacity {1.0};
    QString m_text;
};

/// A caption above a group of controls.
QLabel *createCaption(const QString &text, QWidget *parent);

/// Makes a scroll area transparent and hides its scroll bars.
void prepareScrollArea(QAbstractScrollArea *area);

/// Gives a menu the rounded look and the row height of the panels.
void prepareMenu(QMenu *menu);
}

#endif // KIS_IOS_TOUCH_CONTROLS_H
