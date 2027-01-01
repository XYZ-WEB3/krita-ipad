/*
 * SPDX-FileCopyrightText: 2027 The Krita iPadOS Port Contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef KIS_IOS_TOUCH_BRUSH_PANEL_H
#define KIS_IOS_TOUCH_BRUSH_PANEL_H

#include <KisTag.h>
#include <KoResource.h>
#include <kis_types.h>

#include <QList>
#include <QPointer>
#include <QSet>
#include <QWidget>

class KisPresetLivePreviewView;
class KisTagFilterResourceProxyModel;
class KisTagModel;
class KisTagResourceModel;
class KisViewManager;
class QLabel;
class QListView;
class QModelIndex;
class QScrollArea;
class QStackedWidget;

namespace KisIOSTouch
{
class ChipBar;
class SegmentedControl;
class Switch;
class SwitchGroup;
class TrackSlider;
class WideButton;
}

/// The brush library and the settings of the chosen brush on one panel.
class KisIOSTouchBrushPanel final : public QWidget
{
    Q_OBJECT
public:
    explicit KisIOSTouchBrushPanel(KisViewManager *viewManager, QWidget *parent = nullptr);
    ~KisIOSTouchBrushPanel() override;

    void showLibrary();

Q_SIGNALS:
    void presetChosen(KoResourceSP resource);
    /// The complete brush editor of Krita was requested.
    void editorRequested();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void showEvent(QShowEvent *event) override;

private:
    QWidget *createLibrary();
    QWidget *createSettings();
    void reloadTags();
    void showTag(int index);
    void reloadFavorites();
    void toggleFavorite(const QModelIndex &index);
    void slotBrushClicked(const QModelIndex &index);

    void setCurrentPreset(const KisPaintOpPresetSP &preset);
    void syncLibrary();
    void syncSettings();
    void syncSmoothing();
    void changeSmoothing(qreal position);
    QObject *brushTool() const;
    qreal maximumBrushSize() const;

    QPointer<KisViewManager> m_viewManager;
    KisPaintOpPresetSP m_preset;
    QMetaObject::Connection m_presetConnection;

    KisIOSTouch::SegmentedControl *m_tabs {nullptr};
    QStackedWidget *m_pages {nullptr};

    KisIOSTouch::ChipBar *m_tagBar {nullptr};
    QListView *m_list {nullptr};
    KisTagModel *m_tagModel {nullptr};
    KisTagFilterResourceProxyModel *m_brushes {nullptr};
    KisTagResourceModel *m_favoriteLinks {nullptr};
    QList<KisTagSP> m_tags;
    KisTagSP m_favoriteTag;
    QSet<int> m_favorites;
    QPoint m_pressPoint;

    QScrollArea *m_settingsArea {nullptr};
    KisPresetLivePreviewView *m_preview {nullptr};
    QLabel *m_brushName {nullptr};
    KisIOSTouch::TrackSlider *m_size {nullptr};
    KisIOSTouch::TrackSlider *m_opacity {nullptr};
    KisIOSTouch::TrackSlider *m_flow {nullptr};
    KisIOSTouch::TrackSlider *m_smoothing {nullptr};
    QLabel *m_pressureCaption {nullptr};
    QLabel *m_pencilCaption {nullptr};
    KisIOSTouch::SwitchGroup *m_pressureGroup {nullptr};
    KisIOSTouch::SwitchGroup *m_pencilGroup {nullptr};
    QList<KisIOSTouch::Switch *> m_linkSwitches;
    KisIOSTouch::SegmentedControl *m_sensitivity {nullptr};
    KisIOSTouch::WideButton *m_reset {nullptr};
    KisIOSTouch::WideButton *m_save {nullptr};
};

#endif // KIS_IOS_TOUCH_BRUSH_PANEL_H
