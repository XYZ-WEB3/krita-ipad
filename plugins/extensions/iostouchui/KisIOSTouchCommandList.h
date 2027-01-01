/*
 * SPDX-FileCopyrightText: 2027 The Krita iPadOS Port Contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef KIS_IOS_TOUCH_COMMAND_LIST_H
#define KIS_IOS_TOUCH_COMMAND_LIST_H

#include <QList>
#include <QPointer>
#include <QStringList>
#include <QWidget>

class QAction;
class QLineEdit;
class QListView;
class QModelIndex;
class QStandardItemModel;

/**
 * Shows the application menus one level at a time, with rows for a finger. The
 * search field finds the commands of all menus.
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
        /// The menus that lead to the command, the outermost one first.
        QStringList menus;
        QString name;
    };

    void collect(QAction *menuAction, const QStringList &menus);
    void rebuild();
    void showMenu();
    void showFoundCommands(const QString &needle);
    void openMenu(const QStringList &location);
    void appendCommand(int index, const QString &path);
    void activate(const QModelIndex &index);

    QLineEdit *m_search;
    QListView *m_view;
    QStandardItemModel *m_model;
    QString m_emptyText;
    QList<Command> m_commands;
    /// The menu on screen, or empty for the list of menus.
    QStringList m_location;
};

#endif // KIS_IOS_TOUCH_COMMAND_LIST_H
