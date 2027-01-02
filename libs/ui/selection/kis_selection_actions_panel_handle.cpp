/*
 *  SPDX-FileCopyrightText: 2026 Luna Lovecraft <ciubix8514@gmail.com>
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "selection/kis_selection_actions_panel_handle.h"
#include "kis_icon_utils.h"
#include "selection/kis_selection_actions_panel.h"
#include <qapplication.h>
#include <KoColorDisplayRendererInterface.h>
#include <qcursor.h>
#include <qevent.h>
#include <qimage.h>
#include <qnamespace.h>
#include <qpainter.h>
#include <qpoint.h>
#include <QtGlobal>
#include <qwidget.h>

struct KisSelectionActionsPanelHandle::Private
{
    Private(const QSize &handleSize, bool isTouch)
        : size(handleSize.width())
        , touch(isTouch)
    {
    }
    QCursor default_cursor;
    QCursor held_cursor;
    QIcon handle_icon;
    int size;
    bool touch;
    Orientation orientation;
};

KisSelectionActionsPanelHandle::KisSelectionActionsPanelHandle(const QSize &size, bool touch, Orientation orientation, QWidget *parent)
    : QWidget(parent)
    , d(new Private(size, touch))
{
    d->orientation = orientation;
    d->default_cursor = Qt::OpenHandCursor;
    d->held_cursor = Qt::ClosedHandCursor;
    d->handle_icon = KisIconUtils::loadIcon("drag-handle");
    this->setCursor(d->default_cursor);
    setFixedSize(size);
    setAttribute(Qt::WA_AcceptTouchEvents);
}

KisSelectionActionsPanelHandle::~KisSelectionActionsPanelHandle()
{
}

void KisSelectionActionsPanelHandle::set_held(bool held)
{
    if(held)
    {
        this->setCursor(d->held_cursor);
    }
    else
    {
        this->setCursor(d->default_cursor);
    }
}

void KisSelectionActionsPanelHandle::draw(QPainter& painter, const KoColorDisplayRendererInterface *renderInterface)
{
    QRect rect = geometry();
    if (d->touch) {
        painter.save();
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(255, 255, 255, 120));
        for (int column = -1; column <= 1; column += 2) {
            for (int row = -1; row <= 1; ++row) {
                painter.drawEllipse(QRectF(rect).center() + QPointF(column * 3.5, row * 7), 2, 2);
            }
        }
        painter.restore();
        return;
    }
    QPoint offset;

    // Adjust the rect a bit to fill the right side of the bar properly
    if (d->orientation == Orientation::Horizontal) {
        painter.fillRect(rect.marginsAdded(QMargins(-3, 4, 1, 4)),
                         renderInterface->systemPaletteForDisplayColorSpace().window().color());
        offset = QPoint(3, 0);
    } else {
        painter.fillRect(rect.marginsAdded(QMargins(4, -3, 4, 1)),
                         renderInterface->systemPaletteForDisplayColorSpace().window().color());
        offset = QPoint(0, 3);
    }

    // Adjusting the icon location a bit to be properly centered


#if (QT_VERSION < QT_VERSION_CHECK(6, 0, 0))
    d->handle_icon.paint(&painter, QRect(QPoint(rect.topLeft() + offset), QSize(d->size, d->size)));
#else
    QImage ic = renderInterface->convertImageToDisplayColorSpace(d->handle_icon.pixmap(d->size, d->size).toImage());
    QRect target = QRect(QPoint(0, 0), ic.deviceIndependentSize().toSize());
    target.moveCenter(rect.center() + offset);
    painter.drawImage(target, ic);
#endif
}

void KisSelectionActionsPanelHandle::contextMenuEvent(QContextMenuEvent *event)
{
    Q_EMIT customContextMenuRequested(mapToGlobal(event->pos()));
    event->accept();
}

void KisSelectionActionsPanelHandle::mousePressEvent(QMouseEvent *event)
{
    //Do not propagate the rmb event, to prevent other tool context menus from appearing
    if (event->button() == Qt::RightButton) {
        event->accept();
    } else {
        QWidget::mousePressEvent(event);
    }
}

void KisSelectionActionsPanelHandle::setOrientation(Orientation orientation)
{
    d->orientation = orientation;
}

void KisSelectionActionsPanelHandle::themeChanged()
{
    d->handle_icon = KisIconUtils::loadIcon(d->handle_icon.name());
}
