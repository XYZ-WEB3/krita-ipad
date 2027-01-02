/*
 * SPDX-FileCopyrightText: 2027 The Krita iPadOS Port Contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "KisIOSTouchLayerPanel.h"

#include "KisIOSTouchControls.h"

#include <KisKineticScroller.h>
#include <KoColorSpace.h>
#include <KoCompositeOp.h>
#include <KoCompositeOpIds.h>
#include <KoCompositeOpRegistry.h>
#include <application/ui/workspace/KisViewManager.h>
#include <document/KisDocument.h>
#include <kactioncollection.h>
#include <kis_base_node.h>
#include <kis_group_layer.h>
#include <kis_image.h>
#include <kis_layer_properties_icons.h>
#include <kis_node.h>
#include <kis_shape_controller.h>
#include <nodes/kis_node_filter_proxy_model.h>
#include <nodes/kis_node_manager.h>
#include <nodes/kis_node_model.h>
#include <selection/KisSelectionActionsAdapter.h>

#include <QAction>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QStyledItemDelegate>
#include <QTreeView>
#include <QVBoxLayout>

#include <klocalizedstring.h>

using namespace KisIOSTouch;

namespace
{
constexpr int LayerRowHeight = 58;
constexpr int ThumbnailWidth = 54;
constexpr int ThumbnailHeight = 42;
/// The longer side of the cached thumbnails, in pixels of a retina screen.
constexpr int ThumbnailPixels = 108;
constexpr int EyeWidth = 46;
constexpr int DisclosureWidth = 26;
constexpr int Indentation = 16;
constexpr int OpacityInterval = 60;

QStringList commonModes()
{
    return {COMPOSITE_OVER,
            COMPOSITE_MULT,
            COMPOSITE_SCREEN,
            COMPOSITE_OVERLAY,
            COMPOSITE_SOFT_LIGHT_SVG,
            COMPOSITE_ADD,
            COMPOSITE_DODGE,
            COMPOSITE_BURN,
            COMPOSITE_DARKEN,
            COMPOSITE_LIGHTEN,
            COMPOSITE_COLOR};
}

QString modeName(const QString &id)
{
    return KoCompositeOpRegistry::instance().getCompositeOpDisplayName(id);
}

int depthOf(const QModelIndex &index)
{
    int depth = 0;
    for (QModelIndex parent = index.parent(); parent.isValid(); parent = parent.parent()) {
        ++depth;
    }
    return depth;
}

/// The left end of the thumbnail, after the indentation and the disclosure arrow.
int contentLeft(const QModelIndex &index)
{
    return 8 + qMin(depthOf(index), 4) * Indentation + (index.model()->hasChildren(index) ? DisclosureWidth : 0);
}

class LayerDelegate final : public QStyledItemDelegate
{
public:
    LayerDelegate(const KisNodeFilterProxyModel *layers, QObject *parent)
        : QStyledItemDelegate(parent)
        , m_layers(layers)
    {
    }

    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override
    {
        return QSize(120, LayerRowHeight);
    }

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        const KisNodeSP node = m_layers->nodeFromIndex(index);
        if (!node) {
            return;
        }

        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setRenderHint(QPainter::SmoothPixmapTransform);
        const QRectF row = QRectF(option.rect).adjusted(0, 1, 0, -1);
        const qreal ratio = painter->device()->devicePixelRatioF();
        const bool active = index.data(KisNodeModel::ActiveRole).toBool();
        if (active) {
            painter->setPen(Qt::NoPen);
            painter->setBrush(Colors::tint());
            painter->drawRoundedRect(row, 14, 14);
        }
        const QColor secondary = active ? QColor(228, 240, 255) : Colors::secondaryText();

        const qreal left = row.left() + contentLeft(index);
        if (index.model()->hasChildren(index)) {
            constexpr int Extent = 20;
            painter->drawPixmap(QPointF(left - DisclosureWidth, row.center().y() - Extent / 2.0),
                                glyphPixmap(node->collapsed() ? Glyph::Forward : Glyph::Expand, secondary, Extent, ratio));
        }

        const bool visible = node->visible(false);
        const QRectF frame(left, row.center().y() - ThumbnailHeight / 2.0, ThumbnailWidth, ThumbnailHeight);
        painter->setOpacity(node->visible(true) ? 1.0 : 0.45);
        paintThumbnail(painter, frame, index);

        QString details;
        if (node->inherits("KisLayer")) {
            details = modeName(node->compositeOpId());
            if (node->opacity() < 255) {
                details = i18nc("Blending mode and opacity of a layer",
                                "%1, %2%",
                                details,
                                qRound(node->opacity() * 100.0 / 255.0));
            }
        }

        const QRectF text(frame.right() + 10, row.top(), row.right() - frame.right() - 10 - EyeWidth, row.height());
        painter->setPen(Colors::text());
        painter->setFont(KisIOSTouch::font(option.widget, 15, active ? QFont::DemiBold : QFont::Normal));
        painter->drawText(details.isEmpty() ? text : text.adjusted(0, 8, 0, -row.height() / 2 + 2),
                          Qt::AlignVCenter | Qt::AlignLeft,
                          painter->fontMetrics().elidedText(node->name(), Qt::ElideRight, int(text.width())));
        if (!details.isEmpty()) {
            painter->setPen(secondary);
            painter->setFont(KisIOSTouch::font(option.widget, 13));
            painter->drawText(text.adjusted(0, row.height() / 2, 0, -7),
                              Qt::AlignVCenter | Qt::AlignLeft,
                              painter->fontMetrics().elidedText(details, Qt::ElideRight, int(text.width())));
        }
        painter->setOpacity(1.0);

        constexpr int Extent = 24;
        painter->drawPixmap(QPointF(row.right() - (EyeWidth + Extent) / 2.0, row.center().y() - Extent / 2.0),
                            glyphPixmap(visible ? Glyph::Visible : Glyph::Hidden,
                                        visible ? Colors::text() : secondary,
                                        Extent,
                                        ratio));
        painter->restore();
    }

private:
    static void paintThumbnail(QPainter *painter, const QRectF &frame, const QModelIndex &index)
    {
        QPainterPath clip;
        clip.addRoundedRect(frame, 7, 7);
        painter->save();
        painter->setClipPath(clip, Qt::IntersectClip);
        painter->fillRect(frame, Qt::white);
        constexpr int Cell = 6;
        for (int y = 0; y * Cell < frame.height(); ++y) {
            for (int x = y % 2; x * Cell < frame.width(); x += 2) {
                painter->fillRect(QRectF(frame.left() + x * Cell, frame.top() + y * Cell, Cell, Cell),
                                  QColor(207, 207, 212));
            }
        }
        const QImage image = index.data(int(KisNodeModel::BeginThumbnailRole) + ThumbnailPixels).value<QImage>();
        if (!image.isNull()) {
            const QSizeF size = QSizeF(image.size()).scaled(frame.size(), Qt::KeepAspectRatio);
            painter->drawImage(QRectF(frame.center() - QPointF(size.width(), size.height()) / 2, size), image);
        }
        painter->restore();
    }

    const KisNodeFilterProxyModel *m_layers;
};
}

KisIOSTouchLayerPanel::KisIOSTouchLayerPanel(KisViewManager *viewManager, QWidget *parent)
    : QWidget(parent)
    , m_viewManager(viewManager)
    , m_model(new KisNodeModel(this))
    , m_layers(new KisNodeFilterProxyModel(this))
    , m_list(new QTreeView(this))
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    m_model->setPreferredThumnalSize(ThumbnailPixels);
    m_layers->setNodeModel(m_model);

    prepareScrollArea(m_list);
    m_list->setModel(m_layers);
    m_list->setItemDelegate(new LayerDelegate(m_layers, m_list));
    m_list->header()->setStretchLastSection(true);
    m_list->setHeaderHidden(true);
    // The delegate draws the levels and the arrows, which are too small here.
    m_list->setIndentation(0);
    m_list->setRootIsDecorated(false);
    m_list->setExpandsOnDoubleClick(false);
    m_list->setUniformRowHeights(true);
    m_list->setSelectionMode(QAbstractItemView::NoSelection);
    m_list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_list->setDragDropMode(QAbstractItemView::NoDragDrop);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->setFocusPolicy(Qt::NoFocus);
    m_list->viewport()->installEventFilter(this);
    KisKineticScroller::createPreconfiguredScroller(m_list);
    layout->addWidget(m_list, 1);

    m_opacity = new TrackSlider(Qt::Horizontal, i18n("Layer Opacity"), this);
    layout->addWidget(m_opacity);
    m_modes = new ChipBar(this);
    KisKineticScroller::createPreconfiguredScroller(m_modes);
    layout->addWidget(m_modes);

    auto *buttons = new QHBoxLayout;
    buttons->setSpacing(0);
    const auto addButton = [this, buttons](Glyph glyph, const QString &name, const QString &caption, auto function) {
        auto *button = new IconButton(glyph, name, this);
        button->setCaption(caption);
        connect(button, &QAbstractButton::clicked, this, function);
        if (buttons->count() > 0) {
            buttons->addStretch(1);
        }
        buttons->addWidget(button);
        return button;
    };
    m_duplicate = addButton(Glyph::Duplicate, i18n("Duplicate Layer"), i18nc("Short name of a layer command", "Copy"), [this] {
        if (nodeManager()) {
            nodeManager()->duplicateActiveNode();
        }
    });
    m_merge = addButton(Glyph::MergeDown, i18n("Merge with Layer Below"), i18nc("Short name of a layer command", "Merge"), [this] {
        triggerAction(QStringLiteral("merge_layer"));
    });
    m_up = addButton(Glyph::MoveUp, i18n("Move Layer Up"), i18nc("Short name of a layer command", "Up"), [this] {
        if (nodeManager()) {
            nodeManager()->raiseNode();
        }
    });
    m_down = addButton(Glyph::MoveDown, i18n("Move Layer Down"), i18nc("Short name of a layer command", "Down"), [this] {
        if (nodeManager()) {
            nodeManager()->lowerNode();
        }
    });
    m_more = addButton(Glyph::More, i18n("Layer Commands"), i18nc("Short name of a layer command", "More"), [this] {
        showMenu();
    });
    // At the end, away from the arrows that are tapped many times.
    const QString deleteCaption = i18nc("Short name of a layer command", "Delete");
    m_delete = addButton(Glyph::Delete, i18n("Delete Layer"), deleteCaption, [this] {
        if (nodeManager()) {
            nodeManager()->removeNode();
        }
    });
    m_delete->setCaption(deleteCaption, QColor(255, 105, 97));
    layout->addLayout(buttons);

    connect(m_list, &QTreeView::clicked, this, &KisIOSTouchLayerPanel::slotRowClicked);
    connect(m_modes, &ChipBar::activated, this, [this](int index) {
        changeMode(m_modeIds.value(index));
    });

    m_opacityTimer.setSingleShot(true);
    m_opacityTimer.setInterval(OpacityInterval);
    connect(&m_opacityTimer, &QTimer::timeout, this, &KisIOSTouchLayerPanel::applyOpacity);
    connect(m_opacity, &TrackSlider::dragStarted, this, [this] {
        m_opacityNode = activeNode();
    });
    connect(m_opacity, &TrackSlider::positionChanged, this, [this](qreal position) {
        if (!m_opacity->isDragging()) {
            m_opacityNode = activeNode();
        }
        m_newOpacity = position;
        m_opacity->setValueText(i18nc("Brush opacity percentage", "%1%", qRound(position * 100.0)));
        if (!m_opacityTimer.isActive()) {
            m_opacityTimer.start();
        }
    });
    connect(m_opacity, &TrackSlider::dragFinished, this, [this] {
        if (m_opacityTimer.isActive()) {
            m_opacityTimer.stop();
            applyOpacity();
        }
    });

    // One change of the picture can report several changes of the model.
    m_syncTimer.setSingleShot(true);
    m_syncTimer.setInterval(0);
    connect(&m_syncTimer, &QTimer::timeout, this, [this] {
        syncExpanded();
        syncControls();
    });
    const auto sync = [this] {
        m_syncTimer.start();
    };
    connect(m_layers, &QAbstractItemModel::rowsInserted, this, sync);
    connect(m_layers, &QAbstractItemModel::rowsRemoved, this, sync);
    connect(m_layers, &QAbstractItemModel::modelReset, this, sync);
    connect(m_layers, &QAbstractItemModel::layoutChanged, this, sync);
    connect(m_layers, &QAbstractItemModel::dataChanged, this, sync);

    connect(m_viewManager, &KisViewManager::viewChanged, this, [this] {
        if (isVisible()) {
            attach();
        } else {
            detach();
        }
    });
}

KisIOSTouchLayerPanel::~KisIOSTouchLayerPanel()
{
    detach();
}

KisNodeManager *KisIOSTouchLayerPanel::nodeManager() const
{
    return m_viewManager && m_image ? m_viewManager->nodeManager() : nullptr;
}

KisNodeSP KisIOSTouchLayerPanel::activeNode() const
{
    KisNodeManager *manager = nodeManager();
    return manager ? manager->activeNode() : KisNodeSP();
}

void KisIOSTouchLayerPanel::triggerAction(const QString &id)
{
    QAction *action = m_viewManager ? m_viewManager->actionCollection()->action(id) : nullptr;
    if (action && action->isEnabled()) {
        action->trigger();
    }
}

void KisIOSTouchLayerPanel::attach()
{
    KisDocument *document = m_viewManager ? m_viewManager->document() : nullptr;
    const KisImageWSP image = document ? KisImageWSP(document->image()) : KisImageWSP();
    if (image && m_image == image) {
        return;
    }
    detach();

    auto *shapeController = document ? dynamic_cast<KisShapeController *>(document->shapeController()) : nullptr;
    KisNodeManager *manager = m_viewManager ? m_viewManager->nodeManager() : nullptr;
    if (!image || !shapeController || !manager) {
        syncControls();
        return;
    }

    m_image = image;
    m_selectionActions = std::make_unique<KisSelectionActionsAdapter>(m_viewManager->selectionManager());
    m_model->setDummiesFacade(shapeController, m_image, shapeController, m_selectionActions.get(), manager);
    m_model->setIdleTaskManager(m_viewManager->idleTasksManager());
    connect(m_image.data(), &KisImage::sigAboutToBeDeleted, this, &KisIOSTouchLayerPanel::detach);
    connect(m_image.data(), &KisImage::sigNodeCollapsedChanged, this, &KisIOSTouchLayerPanel::syncExpanded);
    connect(manager, &KisNodeManager::sigUiNeedChangeActiveNode, this, &KisIOSTouchLayerPanel::showActiveNode);
    showActiveNode(manager->activeNode());
    syncExpanded();
}

void KisIOSTouchLayerPanel::detach()
{
    m_opacityTimer.stop();
    if (!m_image) {
        return;
    }

    m_model->setIdleTaskManager(nullptr);
    m_layers->unsetDummiesFacade();
    m_selectionActions.reset();
    disconnect(m_image.data(), nullptr, this, nullptr);
    if (m_viewManager) {
        disconnect(m_viewManager->nodeManager(), nullptr, this, nullptr);
    }
    m_image = nullptr;
}

void KisIOSTouchLayerPanel::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    attach();
    if (m_image) {
        m_model->setIdleTaskManager(m_viewManager->idleTasksManager());
        showActiveNode(activeNode());
    }
}

void KisIOSTouchLayerPanel::hideEvent(QHideEvent *event)
{
    // A hidden panel must not take time from drawing.
    m_model->setIdleTaskManager(nullptr);
    QWidget::hideEvent(event);
}

bool KisIOSTouchLayerPanel::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_list->viewport() && event->type() == QEvent::MouseButtonPress) {
        m_pressPoint = static_cast<QMouseEvent *>(event)->position().toPoint();
    }
    return QWidget::eventFilter(watched, event);
}

void KisIOSTouchLayerPanel::addLayer()
{
    triggerAction(QStringLiteral("add_new_paint_layer"));
}

void KisIOSTouchLayerPanel::slotRowClicked(const QModelIndex &index)
{
    KisNodeSP node = m_layers->nodeFromIndex(index);
    KisNodeManager *manager = nodeManager();
    if (!node || !manager) {
        return;
    }

    const QRect row = m_list->visualRect(index);
    if (m_pressPoint.x() >= row.right() - EyeWidth) {
        KisBaseNode::PropertyList properties = node->sectionModelProperties();
        KisLayerPropertiesIcons::setNodeProperty(&properties, KisLayerPropertiesIcons::visible, !node->visible(false));
        m_layers->setData(index, QVariant::fromValue(properties), KisNodeModel::PropertiesRole);
        return;
    }
    if (m_layers->hasChildren(index) && m_pressPoint.x() < row.left() + contentLeft(index)) {
        node->setCollapsed(!node->collapsed());
        syncExpanded();
        m_list->viewport()->update();
        return;
    }

    manager->slotUiActivatedNode(node);
    manager->slotSetSelectedNodes({node});
}

void KisIOSTouchLayerPanel::showActiveNode(KisNodeSP node)
{
    // The manager can still report a layer of the previous picture.
    if (!m_image || (node && node->graphListener() != m_image.data())) {
        return;
    }
    m_layers->setActiveNode(node);
    const QModelIndex index = node ? m_layers->indexFromNode(node) : QModelIndex();
    m_layers->setData(index, true, KisNodeModel::ActiveRole);
    if (index.isValid()) {
        m_list->scrollTo(index);
    }
    m_list->viewport()->update();
    syncControls();
}

void KisIOSTouchLayerPanel::syncExpanded()
{
    if (!m_image) {
        return;
    }
    QList<QModelIndex> pending {QModelIndex()};
    while (!pending.isEmpty()) {
        const QModelIndex parent = pending.takeLast();
        for (int row = 0; row < m_layers->rowCount(parent); ++row) {
            const QModelIndex index = m_layers->index(row, 0, parent);
            const KisNodeSP node = m_layers->nodeFromIndex(index);
            if (node && m_layers->hasChildren(index)) {
                m_list->setExpanded(index, !node->collapsed());
                pending.append(index);
            }
        }
    }
}

void KisIOSTouchLayerPanel::syncControls()
{
    const KisNodeSP node = activeNode();
    const bool editable = node && node->isEditable(false);
    const KisNodeSP parent = node ? node->parent() : KisNodeSP();
    const bool nested = parent && m_image && parent != m_image->root();
    m_duplicate->setEnabled(bool(node));
    m_merge->setEnabled(editable && node->inherits("KisLayer") && node->prevSibling());
    m_up->setEnabled(editable && (node->nextSibling() || nested));
    m_down->setEnabled(editable && (node->prevSibling() || nested));
    m_delete->setEnabled(editable);
    m_more->setEnabled(bool(node));

    const auto *group = qobject_cast<const KisGroupLayer *>(node.data());
    const bool blends = node && node->compositeOp() && (node->inherits("KisLayer") || node->inherits("KisColorizeMask"));
    m_opacity->setEnabled(blends);
    m_modes->setVisible(blends && !(group && group->passThroughMode()));
    if (!blends) {
        m_opacity->setPosition(1.0);
        m_opacity->setValueText(QString());
        return;
    }

    if (!m_opacity->isDragging() && !m_opacityTimer.isActive()) {
        m_opacity->setPosition(node->opacity() / 255.0);
        m_opacity->setValueText(i18nc("Brush opacity percentage", "%1%", qRound(node->opacity() * 100.0 / 255.0)));
    }

    QStringList ids = commonModes();
    const QString current = node->compositeOpId();
    if (!ids.contains(current)) {
        // A rare mode of the menu stays in sight while the layer uses it.
        ids.prepend(current);
    }
    if (ids != m_modeIds) {
        m_modeIds = ids;
        QStringList names;
        for (const QString &id : std::as_const(ids)) {
            names.append(modeName(id));
        }
        m_modes->setChips(names);
    }
    if (m_modes->currentIndex() != m_modeIds.indexOf(current)) {
        m_modes->setCurrentIndex(m_modeIds.indexOf(current));
    }
}

void KisIOSTouchLayerPanel::changeMode(const QString &id)
{
    KisNodeManager *manager = nodeManager();
    const KoColorSpace *colorSpace = manager ? manager->activeColorSpace() : nullptr;
    if (colorSpace && !id.isEmpty()) {
        manager->nodeCompositeOpChanged(colorSpace->compositeOp(id));
    }
    m_syncTimer.start();
}

void KisIOSTouchLayerPanel::applyOpacity()
{
    KisNodeManager *manager = nodeManager();
    const KisNodeSP node = m_opacityNode;
    if (manager && node && node->graphListener() == m_image.data()) {
        manager->setNodeOpacity(node, qRound(m_newOpacity * 255.0));
    }
}

void KisIOSTouchLayerPanel::renameLayer()
{
    const KisNodeSP node = activeNode();
    if (!node) {
        return;
    }
    auto *dialog = new QInputDialog(window());
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(i18n("Rename Layer"));
    dialog->setLabelText(i18n("Layer name:"));
    dialog->setTextValue(node->name());
    const KisNodeWSP target = node;
    connect(dialog, &QInputDialog::textValueSelected, this, [this, target](const QString &name) {
        const KisNodeSP layer = target;
        if (nodeManager() && layer && layer->graphListener() == m_image.data() && !name.trimmed().isEmpty()) {
            nodeManager()->setNodeName(layer, name.trimmed());
        }
    });
    dialog->open();
}

void KisIOSTouchLayerPanel::showMenu()
{
    const KisNodeSP node = activeNode();
    if (!node || !m_viewManager) {
        return;
    }

    auto *menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    prepareMenu(menu);
    const auto addCommand = [this](QMenu *target, const QString &id, const QString &text) {
        QAction *command = m_viewManager->actionCollection()->action(id);
        if (!command) {
            return static_cast<QAction *>(nullptr);
        }
        QAction *row = target->addAction(text.isEmpty() ? command->text() : text);
        row->setEnabled(command->isEnabled());
        connect(row, &QAction::triggered, this, [this, id] {
            triggerAction(id);
        });
        return row;
    };
    const auto addState = [&](const QString &id, const QString &text, const KoID &property) {
        const QVariant state = KisLayerPropertiesIcons::nodeProperty(node, property, QVariant());
        if (!state.isValid()) {
            return;
        }
        if (QAction *row = addCommand(menu, id, text)) {
            row->setCheckable(true);
            row->setChecked(state.toBool());
        }
    };

    connect(menu->addAction(i18n("Rename Layer")), &QAction::triggered, this, &KisIOSTouchLayerPanel::renameLayer);
    addState(QStringLiteral("toggle_layer_alpha_lock"), i18n("Lock Transparent Pixels"), KisLayerPropertiesIcons::alphaLocked);
    addState(QStringLiteral("toggle_layer_inherit_alpha"), i18n("Clip to Layers Below"), KisLayerPropertiesIcons::inheritAlpha);
    addState(QStringLiteral("toggle_layer_lock"), i18n("Lock Layer"), KisLayerPropertiesIcons::locked);
    menu->addSeparator();

    QMenu *addMenu = menu->addMenu(i18nc("Menu with the kinds of a new layer", "Add"));
    prepareMenu(addMenu);
    for (const char *id : {"add_new_group_layer",
                           "add_new_transparency_mask",
                           "add_new_shape_layer",
                           "add_new_adjustment_layer",
                           "add_new_fill_layer"}) {
        addCommand(addMenu, QLatin1String(id), QString());
    }

    if (m_modes->isVisible()) {
        const KoCompositeOpRegistry &registry = KoCompositeOpRegistry::instance();
        const KoColorSpace *colorSpace = nodeManager()->activeColorSpace();
        QMenu *modes = menu->addMenu(i18n("Blending Mode"));
        prepareMenu(modes);
        const QList<KoID> categories = registry.getCategories();
        for (const KoID &category : categories) {
            const QList<KoID> operations = registry.getCompositeOps(category, colorSpace);
            if (operations.isEmpty()) {
                continue;
            }
            QMenu *submenu = modes->addMenu(registry.getCategoryDisplayName(category.id()));
            prepareMenu(submenu);
            for (const KoID &operation : operations) {
                QAction *row = submenu->addAction(operation.name());
                row->setCheckable(true);
                row->setChecked(operation.id() == node->compositeOpId());
                connect(row, &QAction::triggered, this, [this, id = operation.id()] {
                    changeMode(id);
                });
            }
        }
    }

    menu->addSeparator();
    addCommand(menu, QStringLiteral("selectopaque"), i18n("Select Layer Contents"));
    addCommand(menu, QStringLiteral("clear"), i18n("Clear Layer"));
    addCommand(menu, QStringLiteral("layer_style"), QString());
    addCommand(menu, QStringLiteral("layer_properties"), QString());
    const QSize extent = menu->sizeHint();
    menu->popup(m_more->mapToGlobal(QPoint(m_more->width() - extent.width(), -extent.height() - 6)));
}
