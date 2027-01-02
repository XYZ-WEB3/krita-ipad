/*
 *  SPDX-FileCopyrightText: 2026 Luna Lovecraft <ciubix8514@gmail.com>
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "selection/kis_selection_actions_panel_button.h"

#include "events/KisLongPressEventFilter.h"
#include "kis_icon_utils.h"
#include <qapplication.h>
#include <qcolor.h>
#include <qcoreevent.h>
#include <qevent.h>
#include <qhashfunctions.h>
#include <qimage.h>
#include <qnamespace.h>
#include <qpaintdevice.h>
#include <qpainter.h>
#include <qpainterpath.h>
#include <qpixmap.h>
#include <KoColorDisplayRendererInterface.h>
#include <QtGlobal>
#include <qwidget.h>

static constexpr int ICON_SIZE_OFFSET = 6;

KisSelectionActionsPanelButton::KisSelectionActionsPanelButton(const QString& iconName, const QString &tooltip, const QSize &size, const QString &caption, QWidget *parent)
    : QAbstractButton(parent)
    , m_caption(caption)
{
    setIcon(KisIconUtils::loadIcon(iconName));
    setFixedSize(size);
    setAccessibleName(tooltip);
    if (caption.isEmpty()) {
        setToolTip(tooltip);
    }
    setCursor(Qt::PointingHandCursor);
    setIconSize(size - QSize(ICON_SIZE_OFFSET, ICON_SIZE_OFFSET));
    setAttribute(Qt::WA_AcceptTouchEvents);
    setProperty(KisLongPressEventFilter::ENABLED_PROPERTY, true);
}

KisSelectionActionsPanelButton::~KisSelectionActionsPanelButton()
{

}

void KisSelectionActionsPanelButton::drawWithCaption(QPainter &painter)
{
    constexpr int iconSize = 24;
    const QRect rect = geometry();

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    if (isDown() || (isCheckable() && isChecked())) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(255, 255, 255, isDown() ? 70 : 45));
        painter.drawRoundedRect(QRectF(rect).adjusted(2, 2, -2, -2), 12, 12);
    }

    // The bar is dark in every theme, so the icon is always white.
    QPixmap picture = icon().pixmap(QSize(iconSize, iconSize), devicePixelRatioF());
    {
        QPainter tint(&picture);
        tint.setCompositionMode(QPainter::CompositionMode_SourceIn);
        tint.fillRect(QRect(QPoint(0, 0), picture.deviceIndependentSize().toSize()), Qt::white);
    }
    const QSize size = picture.deviceIndependentSize().toSize();
    painter.drawPixmap(rect.center().x() + 1 - size.width() / 2, rect.top() + 7 + (iconSize - size.height()) / 2, picture);

    QFont captionFont = font();
    captionFont.setPixelSize(11);
    painter.setFont(captionFont);
    painter.setPen(QColor(255, 255, 255, 200));
    const QRect text(rect.left() + 2, rect.bottom() - 19, rect.width() - 4, 16);
    painter.drawText(text, Qt::AlignCenter, QFontMetrics(captionFont).elidedText(m_caption, Qt::ElideRight, text.width()));
    painter.restore();
}

void KisSelectionActionsPanelButton::draw(QPainter &painter, const KoColorDisplayRendererInterface *displayRendererInterface)
{
    if (!m_caption.isEmpty()) {
        drawWithCaption(painter);
        return;
    }

    QRect rect = geometry();
    //Draw an outline when the button is pressed


    QPainterPath rectAroundButton;
    rectAroundButton.addRoundedRect(rect, 3, 3);

    if (isCheckable() && isChecked()) {
        painter.save();
        QBrush brush  = displayRendererInterface->systemPaletteForDisplayColorSpace().base();
        QColor color = brush.color();
        color.setAlphaF(0.5);
        brush.setColor(color);
        painter.setBrush(brush);
        painter.setPen(Qt::NoPen);
        painter.drawPath(rectAroundButton);
        painter.restore();
    }

    if (!isCheckable() && isDown()) {
        QPen pen = displayRendererInterface->systemPaletteForDisplayColorSpace().highlight().color();
        pen.setWidth(2);

        painter.setPen(pen);
        painter.drawPath(rectAroundButton);
    }

    int padding = ICON_SIZE_OFFSET / 2;

#if (QT_VERSION < QT_VERSION_CHECK(6, 0, 0))
    icon().paint(&painter, rect.marginsRemoved(QMargins(padding, padding, padding, padding)));
#else
    QImage ic = displayRendererInterface->convertImageToDisplayColorSpace(icon().pixmap(rect.width()-(padding*2), rect.height()-(padding*2)).toImage());
    QRect target = QRect(QPoint(0, 0), ic.deviceIndependentSize().toSize());
    target.moveCenter(rect.center());
    painter.drawImage(target.intersected(rect.marginsRemoved(QMargins(padding, padding, padding, padding))), ic);
#endif

}


//Dummy paint event, so that this class isn't treated like an abstract class
void KisSelectionActionsPanelButton::paintEvent(QPaintEvent *e)
{
    Q_UNUSED(e);
}

// For whatever reason the children of the canvas don't interpret tabletPress/Release events as mouse press/release events
// So we have to do this manually
void KisSelectionActionsPanelButton::tabletEvent(QTabletEvent *e)
{
    if (e->type() == QEvent::TabletPress) {
        QMouseEvent mouseEvent(QEvent::MouseButtonPress,
                               e->posF(),
                               e->globalPosF(),
                               e->button(),
                               e->buttons(),
                               e->modifiers());
        QAbstractButton::mousePressEvent(&mouseEvent);
        e->accept();
    } else if (e->type() == QEvent::TabletRelease) {
        QMouseEvent mouseEvent(QEvent::MouseButtonRelease,
                               e->posF(),
                               e->globalPosF(),
                               e->button(),
                               e->buttons(),
                               e->modifiers());
        QAbstractButton::mouseReleaseEvent(&mouseEvent);
        e->accept();
    }
}

bool KisSelectionActionsPanelButton::event(QEvent *e)
{
    //Manually handle the button being pressed on touch
    if (e->type() == QEvent::TouchBegin) {
        QTouchEvent *touchEvent = static_cast<QTouchEvent *>(e);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
        int pointsCount = touchEvent->points().count();
#else
        int pointsCount = touchEvent->touchPoints().count();
#endif
        if (pointsCount == 1) {
            this->animateClick();
            e->accept();
            return true;
        }
    }
    return QAbstractButton::event(e);
}

void KisSelectionActionsPanelButton::contextMenuEvent(QContextMenuEvent *event)
{
    Q_EMIT customContextMenuRequested(mapToGlobal(event->pos()));
    event->accept();
}

void KisSelectionActionsPanelButton::mousePressEvent(QMouseEvent *event)
{
    //Do not propagate the rmb event, to prevent other tool context menus from appearing
    if (event->button() == Qt::RightButton) {
        event->accept();
    } else {
        QAbstractButton::mousePressEvent(event);
    }
}
