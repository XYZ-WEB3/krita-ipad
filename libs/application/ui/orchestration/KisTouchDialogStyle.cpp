/*
 * SPDX-FileCopyrightText: 2027 The Krita iPadOS Port Contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "KisTouchDialogStyle.h"

#include <QDialog>
#include <QDialogButtonBox>
#include <QEvent>
#include <QMessageBox>
#include <QPainter>
#include <QPointer>
#include <QPushButton>
#include <QStyleOptionButton>

namespace
{
constexpr int AnswerHeight = 44;
constexpr int AnswerWidth = 104;
constexpr int AnswerPadding = 20;
constexpr int AnswerRadius = 14;
constexpr int CardRadius = 22;
constexpr int TipRadius = 8;

/// Buttons with a menu keep the base style, which draws their arrow.
bool isAnswer(const QWidget *widget)
{
    const auto *button = qobject_cast<const QPushButton *>(widget);
    return button && !button->menu() && qobject_cast<const QDialogButtonBox *>(button->parentWidget());
}

QDialogButtonBox::ButtonRole answerRole(const QWidget *answer)
{
    const auto *box = qobject_cast<const QDialogButtonBox *>(answer->parentWidget());
    return box->buttonRole(static_cast<QAbstractButton *>(const_cast<QWidget *>(answer)));
}

QFont answerFont(const QWidget *widget, bool isDefault)
{
    QFont font = widget->font();
    font.setWeight(isDefault ? QFont::DemiBold : QFont::Normal);
    return font;
}

/// Dims the window behind a modal dialog.
class Backdrop : public QWidget
{
public:
    explicit Backdrop(QWidget *window)
        : QWidget(window, Qt::Tool | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint | Qt::WindowDoesNotAcceptFocus)
    {
        setObjectName(QStringLiteral("touch-dialog-backdrop"));
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_ShowWithoutActivating);
        setFocusPolicy(Qt::NoFocus);
        setGeometry(window->geometry());
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter(this).fillRect(rect(), QColor(0, 0, 0, 110));
    }
};

/// Belongs to one dialog: paints its card and keeps its backdrop.
class DialogCard : public QObject
{
public:
    explicit DialogCard(QDialog *dialog)
        : QObject(dialog)
        , m_dialog(dialog)
    {
        setObjectName(QStringLiteral("touch-dialog-card"));
        // Only a window that does not exist yet can become translucent.
        if (dialog->isWindow() && !dialog->testAttribute(Qt::WA_WState_Created)) {
            dialog->setAttribute(Qt::WA_TranslucentBackground);
        }
        dialog->installEventFilter(this);
    }

    ~DialogCard() override
    {
        delete m_backdrop;
    }

    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (watched != m_dialog) {
            if (event->type() == QEvent::Resize && m_backdrop) {
                m_backdrop->setGeometry(static_cast<QWidget *>(watched)->geometry());
            }
            return false;
        }
        switch (event->type()) {
        case QEvent::Show:
            if (!event->spontaneous()) {
                showBackdrop();
            }
            break;
        case QEvent::Hide:
            if (!event->spontaneous()) {
                delete m_backdrop;
            }
            break;
        case QEvent::Paint:
            paintCard();
            break;
        default:
            break;
        }
        return false;
    }

private:
    void showBackdrop()
    {
        // The system shows its own alerts, with their own backdrop.
        if (m_backdrop || !m_dialog->isWindow() || !m_dialog->isModal() || !m_dialog->parentWidget()
            || m_dialog->testAttribute(Qt::WA_DontShowOnScreen)) {
            return;
        }
        QWidget *window = m_dialog->parentWidget()->window();
        if (!window->isVisible()) {
            return;
        }
        m_backdrop = new Backdrop(window);
        window->installEventFilter(this);
        m_backdrop->show();
    }

    void paintCard()
    {
        if (!m_dialog->isWindow() || !m_dialog->testAttribute(Qt::WA_TranslucentBackground)) {
            return;
        }
        QPainter painter(m_dialog);
        painter.setRenderHint(QPainter::Antialiasing);
        QColor border = m_dialog->palette().color(QPalette::WindowText);
        border.setAlphaF(0.16f);
        painter.setPen(QPen(border, 1));
        painter.setBrush(m_dialog->palette().color(QPalette::Window));
        painter.drawRoundedRect(QRectF(m_dialog->rect()).adjusted(0.5, 0.5, -0.5, -0.5), CardRadius, CardRadius);
    }

    QDialog *m_dialog;
    QPointer<Backdrop> m_backdrop;
};

DialogCard *dialogCard(const QWidget *dialog)
{
    return static_cast<DialogCard *>(
        dialog->findChild<QObject *>(QStringLiteral("touch-dialog-card"), Qt::FindDirectChildrenOnly));
}
}

KisTouchDialogStyle::KisTouchDialogStyle(QStyle *baseStyle)
    : QProxyStyle(baseStyle)
{
}

void KisTouchDialogStyle::polish(QWidget *widget)
{
    QProxyStyle::polish(widget);
    if (auto *dialog = qobject_cast<QDialog *>(widget)) {
        if (!dialogCard(dialog)) {
            new DialogCard(dialog);
        }
    } else if (widget->inherits("QTipLabel") && !widget->testAttribute(Qt::WA_WState_Created)) {
        widget->setAttribute(Qt::WA_TranslucentBackground);
    } else if (isAnswer(widget)) {
        switch (answerRole(widget)) {
        case QDialogButtonBox::RejectRole:
        case QDialogButtonBox::DestructiveRole:
        case QDialogButtonBox::NoRole:
        case QDialogButtonBox::ResetRole:
        case QDialogButtonBox::HelpRole:
            // A tap must not turn such an answer into the main one.
            static_cast<QPushButton *>(widget)->setAutoDefault(false);
            break;
        default:
            break;
        }
    }
}

void KisTouchDialogStyle::unpolish(QWidget *widget)
{
    if (qobject_cast<QDialog *>(widget)) {
        delete dialogCard(widget);
    }
    QProxyStyle::unpolish(widget);
}

void KisTouchDialogStyle::drawPrimitive(PrimitiveElement element,
                                        const QStyleOption *option,
                                        QPainter *painter,
                                        const QWidget *widget) const
{
    if (element == PE_PanelTipLabel && widget && widget->testAttribute(Qt::WA_TranslucentBackground)) {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setPen(Qt::NoPen);
        painter->setBrush(option->palette.color(QPalette::ToolTipBase));
        painter->drawRoundedRect(option->rect, TipRadius, TipRadius);
        painter->restore();
        return;
    }
    QProxyStyle::drawPrimitive(element, option, painter, widget);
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
    if (hint == SH_DialogButtonLayout) {
        // The main answer is the last one.
        return QDialogButtonBox::MacLayout;
    }
    if (hint == SH_UnderlineShortcut) {
        return 0;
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
        if (!isDefault && answerRole(widget) == QDialogButtonBox::DestructiveRole) {
            color = color.lightness() > 127 ? QColor(255, 105, 97) : QColor(215, 0, 21);
        }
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
