/*
 * SPDX-FileCopyrightText: 2027 The Krita iPadOS Port Contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef KIS_IOS_TOUCH_TOOL_OPTIONS_H
#define KIS_IOS_TOUCH_TOOL_OPTIONS_H

#include <QList>
#include <QPointer>
#include <QSet>
#include <QTimer>
#include <QWidget>

#include <functional>

class QAbstractButton;
class QAbstractSpinBox;
class QCheckBox;
class QComboBox;
class QLabel;
class QLayout;
class QScrollArea;
class QVBoxLayout;
class KisAngleSelector;
class KisColorLabelSelectorWidget;
class KisCompositeOpComboBox;

namespace KisIOSTouch
{
class SwitchGroup;
class WideButton;
}

/**
 * Shows the options of a tool with large controls.
 *
 * The option widgets of the tool stay hidden and keep the values. Each control
 * here works on one of them, and follows its value, visibility and state.
 * So a tool needs no second set of options for the touch interface.
 *
 * A tool may set the property "secondaryOption" on a widget. Such an option is
 * shown only after a tap on "More Options".
 */
class KisIOSTouchToolOptions final : public QWidget
{
    Q_OBJECT
public:
    explicit KisIOSTouchToolOptions(QWidget *parent = nullptr);
    ~KisIOSTouchToolOptions() override;

    void setOptionWidgets(const QList<QPointer<QWidget>> &widgets);
    /// False if the tool has an option that has no large control.
    bool isComplete() const;

    QSize sizeHint() const override;
    /// The captions wrap, so the height depends on the width.
    int heightForWidth(int width) const override;

Q_SIGNALS:
    /// The options of the tool in their usual form were requested.
    void completeOptionsRequested();
    void contentChanged();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    struct Row {
        QPointer<QWidget> control;
        QPointer<QWidget> model;
        /// Updates the texts and states that do not have an own signal.
        std::function<void()> update;
        bool secondary;
        int section;
    };

    void rebuild();
    void sync();
    bool isShown(const QWidget *model) const;
    bool isUsable(const QWidget *model) const;

    void beginSection(const QString &title);
    void addWidget(QWidget *widget, bool secondary);
    void addLayout(QLayout *layout, bool secondary);
    void addDialogButton(QAbstractButton *button);
    void addButton(QAbstractButton *button, bool secondary);
    void addStrip(const QList<QAbstractButton *> &buttons, bool choice, bool secondary);
    void addSwitch(QAbstractButton *button, bool secondary);
    void addCommand(QAbstractButton *button, bool secondary);
    void addSpinBox(QAbstractSpinBox *spinBox, bool secondary);
    void addAngle(KisAngleSelector *selector, bool secondary);
    void addComboBox(QComboBox *comboBox, bool secondary);
    void addCompositeOps(KisCompositeOpComboBox *comboBox, bool secondary);
    void addColorLabels(KisColorLabelSelectorWidget *labels, bool secondary);
    void addRow(QWidget *control, QWidget *model, bool secondary, const std::function<void()> &update = {});
    void watch(QWidget *model);
    QString takeName(const QWidget *model, const QString &text = QString());

    QScrollArea *m_area;
    QWidget *m_page {nullptr};
    QVBoxLayout *m_layout {nullptr};
    QPointer<QWidget> m_footer;
    KisIOSTouch::WideButton *m_moreButton {nullptr};
    KisIOSTouch::WideButton *m_completeButton {nullptr};
    QPointer<KisIOSTouch::SwitchGroup> m_switches;
    QList<QPointer<QWidget>> m_roots;
    QList<Row> m_rows;
    QList<QPointer<QLabel>> m_captions;
    QSet<const QWidget *> m_added;
    QString m_label;
    QTimer m_syncTimer;
    QTimer m_rebuildTimer;
    bool m_expanded {false};
    bool m_complete {true};
};

#endif // KIS_IOS_TOUCH_TOOL_OPTIONS_H
