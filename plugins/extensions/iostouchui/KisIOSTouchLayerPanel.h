/*
 * SPDX-FileCopyrightText: 2027 The Krita iPadOS Port Contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef KIS_IOS_TOUCH_LAYER_PANEL_H
#define KIS_IOS_TOUCH_LAYER_PANEL_H

#include <kis_types.h>

#include <QPointer>
#include <QStringList>
#include <QTimer>
#include <QWidget>

#include <memory>

class KisNodeFilterProxyModel;
class KisNodeManager;
class KisNodeModel;
class KisSelectionActionsAdapter;
class KisViewManager;
class QModelIndex;
class QTreeView;

namespace KisIOSTouch
{
class ChipBar;
class IconButton;
class TrackSlider;
}

/// The layers of the picture, and the controls of the chosen layer.
class KisIOSTouchLayerPanel final : public QWidget
{
    Q_OBJECT
public:
    explicit KisIOSTouchLayerPanel(KisViewManager *viewManager, QWidget *parent = nullptr);
    ~KisIOSTouchLayerPanel() override;

public Q_SLOTS:
    void addLayer();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    void attach();
    void detach();
    KisNodeManager *nodeManager() const;
    KisNodeSP activeNode() const;
    void triggerAction(const QString &id);

    void slotRowClicked(const QModelIndex &index);
    void showActiveNode(KisNodeSP node);
    void syncExpanded();
    void syncControls();
    void changeMode(const QString &id);
    void applyOpacity();
    void renameLayer();
    void showMenu();

    QPointer<KisViewManager> m_viewManager;
    KisImageWSP m_image;
    std::unique_ptr<KisSelectionActionsAdapter> m_selectionActions;
    KisNodeModel *m_model;
    KisNodeFilterProxyModel *m_layers;
    QTreeView *m_list;
    QPoint m_pressPoint;

    KisIOSTouch::TrackSlider *m_opacity;
    KisIOSTouch::ChipBar *m_modes;
    QStringList m_modeIds;
    KisIOSTouch::IconButton *m_duplicate;
    KisIOSTouch::IconButton *m_merge;
    KisIOSTouch::IconButton *m_up;
    KisIOSTouch::IconButton *m_down;
    KisIOSTouch::IconButton *m_delete;
    KisIOSTouch::IconButton *m_more;

    /// Collects the steps of a drag, because each one renders the picture.
    QTimer m_opacityTimer;
    KisNodeWSP m_opacityNode;
    qreal m_newOpacity {1.0};
    QTimer m_syncTimer;
};

#endif // KIS_IOS_TOUCH_LAYER_PANEL_H
