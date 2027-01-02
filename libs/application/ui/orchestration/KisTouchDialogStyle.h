/*
 * SPDX-FileCopyrightText: 2027 The Krita iPadOS Port Contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef KIS_TOUCH_DIALOG_STYLE_H
#define KIS_TOUCH_DIALOG_STYLE_H

#include <QProxyStyle>

/**
 * Draws the answers of a dialog as large rounded buttons without icons. The
 * default answer has the accent color. A modal dialog dims the window behind
 * it. A dialog that is translucent before its window exists, as KoDialog is, is
 * a rounded card. Everything else keeps the base style.
 */
class KisTouchDialogStyle : public QProxyStyle
{
    Q_OBJECT
public:
    explicit KisTouchDialogStyle(QStyle *baseStyle);

    using QProxyStyle::polish;
    using QProxyStyle::unpolish;
    void polish(QWidget *widget) override;
    void unpolish(QWidget *widget) override;
    void drawPrimitive(PrimitiveElement element,
                       const QStyleOption *option,
                       QPainter *painter,
                       const QWidget *widget = nullptr) const override;
    int styleHint(StyleHint hint,
                  const QStyleOption *option = nullptr,
                  const QWidget *widget = nullptr,
                  QStyleHintReturn *returnData = nullptr) const override;
    QSize sizeFromContents(ContentsType type,
                           const QStyleOption *option,
                           const QSize &size,
                           const QWidget *widget = nullptr) const override;
    void drawControl(ControlElement element,
                     const QStyleOption *option,
                     QPainter *painter,
                     const QWidget *widget = nullptr) const override;
    QIcon standardIcon(StandardPixmap standardIcon,
                       const QStyleOption *option = nullptr,
                       const QWidget *widget = nullptr) const override;
};

#endif // KIS_TOUCH_DIALOG_STYLE_H
