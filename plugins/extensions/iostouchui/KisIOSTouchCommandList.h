/*
 * SPDX-FileCopyrightText: 2027 The Krita iPadOS Port Contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef KIS_IOS_TOUCH_COMMAND_LIST_H
#define KIS_IOS_TOUCH_COMMAND_LIST_H

#include <QList>
#include <QPointer>
#include <QWidget>

class QAction;
class QLineEdit;
class QListView;
class QModelIndex;
class QStandardItemModel;

/**
 * Lists every command of the application menus, with a search field. The
 * menus themselves are too small for a finger.
 */
class KisIOSTouchCommandList final : public QWidget
{
    Q_OBJECT
public:
    KisIOSTouchCommandList(const QString &searchHint, const QString &emptyText, QWidget *parent = nullptr);

    /// Reads the commands again. Each action of the list has a menu.
    void setMenus(const QList<QAction *> &menus);
    QListView *view() const;

Q_SIGNALS:
    /// Emitted before the action is triggered, so that the panel can close.
    void commandChosen(QAction *action);

private:
    struct Command {
        QPointer<QAction> action;
        QString section;
        QString path;
        QString name;
    };

    void collect(QAction *menuAction, const QString &section, const QString &path, int depth);
    void rebuild();
    void activate(const QModelIndex &index);

    QLineEdit *m_search;
    QListView *m_view;
    QStandardItemModel *m_model;
    QString m_emptyText;
    QList<Command> m_commands;
};

#endif // KIS_IOS_TOUCH_COMMAND_LIST_H
