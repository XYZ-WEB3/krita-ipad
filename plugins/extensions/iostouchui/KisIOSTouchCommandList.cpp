/*
 * SPDX-FileCopyrightText: 2027 The Krita iPadOS Port Contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "KisIOSTouchCommandList.h"

#include "KisIOSTouchControls.h"

#include <QAction>
#include <QLineEdit>
#include <QListView>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QStandardItemModel>
#include <QStyledItemDelegate>
#include <QTimer>
#include <QVBoxLayout>

namespace
{
constexpr int CommandIndexRole = Qt::UserRole + 1;
constexpr int PathRole = Qt::UserRole + 2;
/// The name of a menu that the row opens.
constexpr int MenuRole = Qt::UserRole + 3;
/// The row returns to the previous menu.
constexpr int BackRole = Qt::UserRole + 4;
constexpr int HeaderHeight = 36;
constexpr int MaximumDepth = 6;

QString plainText(const QString &text)
{
    QString result;
    for (int i = 0; i < text.size(); ++i) {
        if (text.at(i) == QLatin1Char('&')) {
            if (i + 1 < text.size() && text.at(i + 1) == QLatin1Char('&')) {
                result += QLatin1Char('&');
                ++i;
            }
            continue;
        }
        result += text.at(i);
    }
    return result.trimmed();
}

class CommandDelegate final : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &index) const override
    {
        return QSize(120, isRow(index) || index.data(BackRole).toBool() ? KisIOSTouch::RowHeight + 2 : HeaderHeight);
    }

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        using namespace KisIOSTouch;
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        const QString text = index.data(Qt::DisplayRole).toString();
        const QRectF rect(option.rect);

        if (index.data(BackRole).toBool()) {
            constexpr int Extent = 22;
            painter->drawPixmap(QPointF(rect.left(), rect.center().y() - Extent / 2.0),
                                glyphPixmap(Glyph::Back, Colors::tint(), Extent, painter->device()->devicePixelRatioF()));
            painter->setPen(Colors::tint());
            painter->setFont(KisIOSTouch::font(option.widget, 16, QFont::DemiBold));
            painter->drawText(rect.adjusted(Extent + 4, 0, -4, 0), Qt::AlignVCenter | Qt::AlignLeft, text);
            painter->restore();
            return;
        }

        if (!isRow(index)) {
            painter->setPen(Colors::secondaryText());
            painter->setFont(KisIOSTouch::font(option.widget, 13));
            painter->drawText(rect.adjusted(4, 0, -4, -6), Qt::AlignBottom | Qt::AlignLeft, text);
            painter->restore();
            return;
        }

        // Neighbouring commands share one rounded background.
        const bool first = !isRow(index.sibling(index.row() - 1, 0));
        const bool last = !isRow(index.sibling(index.row() + 1, 0));
        QRectF background = rect;
        background.adjust(0, first ? 0 : -14, 0, last ? 0 : 14);
        painter->setClipRect(rect);
        painter->setPen(Qt::NoPen);
        painter->setBrush(option.state & QStyle::State_Selected ? Colors::strongFill() : Colors::group());
        painter->drawRoundedRect(background, 14, 14);
        if (!first) {
            painter->fillRect(QRectF(rect.left() + 12, rect.top(), rect.width() - 24, 1), Colors::separator());
        }

        const bool enabled = index.flags() & Qt::ItemIsEnabled;
        QColor color = Colors::text();
        color.setAlphaF(enabled ? 1.0 : 0.35);
        QRectF area = rect.adjusted(12, 0, -12, 0);
        if (index.data(MenuRole).isValid()) {
            constexpr int Extent = 18;
            painter->drawPixmap(QPointF(area.right() - Extent + 4, area.center().y() - Extent / 2.0),
                                glyphPixmap(Glyph::Forward,
                                            Colors::secondaryText(),
                                            Extent,
                                            painter->device()->devicePixelRatioF()));
            area.adjust(0, 0, -Extent, 0);
        }
        if (index.data(Qt::CheckStateRole).toInt() == Qt::Checked) {
            QPainterPath mark;
            const QPointF right(area.right() - 2, area.center().y());
            mark.moveTo(right + QPointF(-14, 0));
            mark.lineTo(right + QPointF(-9, 5));
            mark.lineTo(right + QPointF(0, -6));
            painter->setBrush(Qt::NoBrush);
            painter->setPen(QPen(Colors::tint(), 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            painter->drawPath(mark);
            area.adjust(0, 0, -24, 0);
        }

        const QString path = index.data(PathRole).toString();
        painter->setPen(color);
        painter->setFont(KisIOSTouch::font(option.widget, 15));
        const QRectF nameArea = path.isEmpty() ? area : area.adjusted(0, 5, 0, -20);
        painter->drawText(nameArea,
                          Qt::AlignVCenter | Qt::AlignLeft,
                          painter->fontMetrics().elidedText(text, Qt::ElideRight, int(area.width())));
        if (!path.isEmpty()) {
            painter->setPen(Colors::secondaryText());
            painter->setFont(KisIOSTouch::font(option.widget, 12));
            painter->drawText(area.adjusted(0, 26, 0, -3),
                              Qt::AlignVCenter | Qt::AlignLeft,
                              painter->fontMetrics().elidedText(path, Qt::ElideRight, int(area.width())));
        }
        painter->restore();
    }

private:
    static bool isRow(const QModelIndex &index)
    {
        return index.isValid() && (index.data(CommandIndexRole).isValid() || index.data(MenuRole).isValid());
    }
};
}

KisIOSTouchCommandList::KisIOSTouchCommandList(const QString &searchHint, const QString &emptyText, QWidget *parent)
    : QWidget(parent)
    , m_search(new QLineEdit(this))
    , m_view(new QListView(this))
    , m_model(new QStandardItemModel(this))
    , m_emptyText(emptyText)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);

    m_search->setPlaceholderText(searchHint);
    m_search->setAccessibleName(searchHint);
    m_search->setClearButtonEnabled(true);
    m_search->setFixedHeight(40);
    m_search->setFont(KisIOSTouch::font(this, 16));
    m_search->setInputMethodHints(Qt::ImhNoPredictiveText);
    m_search->setStyleSheet(QStringLiteral(
        "QLineEdit { background: rgba(120, 120, 128, 61); color: white; border: 0; border-radius: 12px;"
        " padding: 0 10px; selection-background-color: #0a84ff; }"));
    layout->addWidget(m_search);

    KisIOSTouch::prepareScrollArea(m_view);
    m_view->setModel(m_model);
    m_view->setItemDelegate(new CommandDelegate(m_view));
    m_view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_view->setFocusPolicy(Qt::NoFocus);
    layout->addWidget(m_view, 1);

    connect(m_search, &QLineEdit::textChanged, this, &KisIOSTouchCommandList::rebuild);
    connect(m_view, &QListView::clicked, this, &KisIOSTouchCommandList::activate);
}

QListView *KisIOSTouchCommandList::view() const
{
    return m_view;
}

void KisIOSTouchCommandList::setMenus(const QList<QAction *> &menus)
{
    m_commands.clear();
    m_location.clear();
    for (QAction *menu : menus) {
        if (menu && menu->menu() && menu->isVisible()) {
            collect(menu, {plainText(menu->text())});
        }
    }
    // Without blocked signals, which would leave the clear button in the empty field.
    m_search->clear();
    rebuild();
    m_view->scrollToTop();
}

void KisIOSTouchCommandList::collect(QAction *menuAction, const QStringList &menus)
{
    QMenu *menu = menuAction->menu();
    if (menus.size() > MaximumDepth) {
        return;
    }
    // Some menus are filled only when they open.
    Q_EMIT menu->aboutToShow();

    const QList<QAction *> actions = menu->actions();
    for (QAction *action : actions) {
        const QString name = plainText(action->text());
        if (action->isSeparator() || !action->isVisible() || name.isEmpty()) {
            continue;
        }
        if (action->menu()) {
            if (action->isEnabled()) {
                collect(action, menus + QStringList {name});
            }
        } else {
            m_commands.append({action, menus, name});
        }
    }
}

void KisIOSTouchCommandList::appendCommand(int index, const QString &path)
{
    const Command &command = m_commands.at(index);
    auto *item = new QStandardItem(command.name);
    item->setData(index, CommandIndexRole);
    item->setData(path, PathRole);
    if (command.action->isCheckable()) {
        item->setData(command.action->isChecked() ? Qt::Checked : Qt::Unchecked, Qt::CheckStateRole);
    }
    item->setFlags(command.action->isEnabled() ? Qt::ItemIsEnabled | Qt::ItemIsSelectable : Qt::NoItemFlags);
    m_model->appendRow(item);
}

void KisIOSTouchCommandList::rebuild()
{
    m_model->clear();
    const QString needle = m_search->text().trimmed();
    if (needle.isEmpty()) {
        showMenu();
    } else {
        showFoundCommands(needle);
    }

    if (m_model->rowCount() == 0) {
        auto *item = new QStandardItem(m_emptyText);
        item->setFlags(Qt::NoItemFlags);
        m_model->appendRow(item);
    }
}

void KisIOSTouchCommandList::showMenu()
{
    const qsizetype depth = m_location.size();
    if (depth > 0) {
        auto *back = new QStandardItem(m_location.constLast());
        back->setData(true, BackRole);
        back->setFlags(Qt::ItemIsEnabled);
        m_model->appendRow(back);
    }

    QStringList shownMenus;
    for (int i = 0; i < m_commands.size(); ++i) {
        const Command &command = m_commands.at(i);
        if (!command.action || command.menus.mid(0, depth) != m_location) {
            continue;
        }
        if (command.menus.size() == depth) {
            appendCommand(i, QString());
            continue;
        }
        // The command belongs to a menu inside of this one.
        const QString name = command.menus.at(depth);
        if (!shownMenus.contains(name)) {
            shownMenus.append(name);
            auto *item = new QStandardItem(name);
            item->setData(name, MenuRole);
            item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
            m_model->appendRow(item);
        }
    }
}

void KisIOSTouchCommandList::showFoundCommands(const QString &needle)
{
    QString section;
    for (int i = 0; i < m_commands.size(); ++i) {
        const Command &command = m_commands.at(i);
        const QString path = command.menus.mid(1).join(QStringLiteral(" › "));
        if (!command.action
            || (!command.name.contains(needle, Qt::CaseInsensitive) && !path.contains(needle, Qt::CaseInsensitive)
                && !command.menus.constFirst().contains(needle, Qt::CaseInsensitive))) {
            continue;
        }
        if (section != command.menus.constFirst()) {
            section = command.menus.constFirst();
            auto *header = new QStandardItem(section);
            header->setFlags(Qt::NoItemFlags);
            m_model->appendRow(header);
        }
        appendCommand(i, path);
    }
}

void KisIOSTouchCommandList::openMenu(const QStringList &location)
{
    m_location = location;
    rebuild();
    m_view->scrollToTop();
}

void KisIOSTouchCommandList::activate(const QModelIndex &index)
{
    if (!(index.flags() & Qt::ItemIsEnabled)) {
        return;
    }
    if (index.data(BackRole).toBool()) {
        openMenu(m_location.mid(0, m_location.size() - 1));
        return;
    }
    const QVariant menu = index.data(MenuRole);
    if (menu.isValid()) {
        openMenu(m_location + QStringList {menu.toString()});
        return;
    }
    const QVariant row = index.data(CommandIndexRole);
    if (!row.isValid()) {
        return;
    }

    const QPointer<QAction> action = m_commands.value(row.toInt()).action;
    m_view->clearSelection();
    if (!action) {
        return;
    }
    Q_EMIT commandChosen(action);
    // The command may open a dialog, which must not run inside this click.
    QTimer::singleShot(0, action, [action] {
        if (action && action->isEnabled()) {
            action->trigger();
        }
    });
}
