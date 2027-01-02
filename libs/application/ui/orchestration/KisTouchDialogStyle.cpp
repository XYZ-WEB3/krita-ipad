/*
 * SPDX-FileCopyrightText: 2027 The Krita iPadOS Port Contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "KisTouchDialogStyle.h"

#include <QDialogButtonBox>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QStyleOptionButton>

namespace
{
constexpr int AnswerHeight = 44;
constexpr int AnswerWidth = 104;
constexpr int AnswerPadding = 20;
constexpr int AnswerRadius = 14;

/// Buttons with a menu keep the base style, which draws their arrow.
bool isAnswer(const QWidget *widget)
{
    const auto *button = qobject_cast<const QPushButton *>(widget);
    return button && !button->menu() && qobject_cast<const QDialogButtonBox *>(button->parentWidget());
}

QFont answerFont(const QWidget *widget, bool isDefault)
{
    QFont font = widget->font();
    font.setWeight(isDefault ? QFont::DemiBold : QFont::Normal);
    return font;
}
}

KisTouchDialogStyle::KisTouchDialogStyle(QStyle *baseStyle)
    : QProxyStyle(baseStyle)
{
}

int KisTouchDialogStyle::styleHint(StyleHint hint,
                                   const QStyleOption *option,
                                   const QWidget *widget,
                                   QStyleHintReturn *returnData) const
{
    if (hint == SH_DialogButtonBox_ButtonsHaveIcons) {
        return 0;
    }
    if (hint == SH_MessageBox_CenterButtons) {
        return 1;
    }
    return QProxyStyle::styleHint(hint, option, widget, returnData);
}

QSize KisTouchDialogStyle::sizeFromContents(ContentsType type,
                                            const QStyleOption *option,
                                            const QSize &size,
                                            const QWidget *widget) const
{
    const auto *button = qstyleoption_cast<const QStyleOptionButton *>(option);
    if (type != CT_PushButton || !button || !isAnswer(widget)) {
        return QProxyStyle::sizeFromContents(type, option, size, widget);
    }

    // The widest font, so that a button does not grow when it becomes the default.
    const QFontMetrics metrics(answerFont(widget, true));
    const QSize text = metrics.size(Qt::TextShowMnemonic, button->text);
    return QSize(qMax(AnswerWidth, text.width() + 2 * AnswerPadding), qMax(AnswerHeight, text.height() + AnswerPadding));
}

void KisTouchDialogStyle::drawControl(ControlElement element,
                                      const QStyleOption *option,
                                      QPainter *painter,
                                      const QWidget *widget) const
{
    const auto *button = qstyleoption_cast<const QStyleOptionButton *>(option);
    if (!button || !isAnswer(widget) || (element != CE_PushButtonBevel && element != CE_PushButtonLabel)) {
        QProxyStyle::drawControl(element, option, painter, widget);
        return;
    }

    const bool enabled = button->state & State_Enabled;
    const bool isDefault = enabled && (button->features & QStyleOptionButton::DefaultButton);
    painter->save();
    if (element == CE_PushButtonBevel) {
        QColor color(10, 132, 255);
        if (!isDefault) {
            color = button->palette.color(QPalette::WindowText);
            color.setAlphaF(enabled ? 0.14f : 0.07f);
        }
        if (button->state & State_Sunken) {
            color = isDefault ? color.darker(125) : color;
            color.setAlphaF(isDefault ? 1.0f : 0.28f);
        }
        const bool focused = (button->state & State_HasFocus) && (button->state & State_KeyboardFocusChange);
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setPen(focused ? QPen(button->palette.color(QPalette::WindowText), 2) : QPen(Qt::NoPen));
        painter->setBrush(color);
        painter->drawRoundedRect(QRectF(button->rect).adjusted(1, 1, -1, -1), AnswerRadius, AnswerRadius);
    } else {
        QColor color = isDefault ? QColor(Qt::white) : button->palette.color(QPalette::WindowText);
        if (!enabled) {
            color.setAlphaF(0.4f);
        }
        const bool underline = proxy()->styleHint(SH_UnderlineShortcut, button, widget);
        painter->setPen(color);
        painter->setFont(answerFont(widget, isDefault));
        painter->drawText(button->rect,
                          Qt::AlignCenter | (underline ? Qt::TextShowMnemonic : Qt::TextHideMnemonic),
                          button->text);
    }
    painter->restore();
}

QIcon KisTouchDialogStyle::standardIcon(StandardPixmap standardIcon,
                                        const QStyleOption *option,
                                        const QWidget *widget) const
{
    switch (standardIcon) {
    case SP_MessageBoxInformation:
    case SP_MessageBoxWarning:
    case SP_MessageBoxCritical:
    case SP_MessageBoxQuestion:
        // The text says it all, as in the alerts of the system.
        if (qobject_cast<const QMessageBox *>(widget)) {
            return QIcon();
        }
        break;
    default:
        break;
    }
    return QProxyStyle::standardIcon(standardIcon, option, widget);
}
