/*
 * SPDX-FileCopyrightText: 2027 The Krita iPadOS Port Contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "KisIOSTouchBrushPanel.h"

#include "KisIOSTouchBrushDynamics.h"
#include "KisIOSTouchControls.h"

#include <KisKineticScroller.h>
#include <KisResourceModel.h>
#include <KisResourceThumbnailCache.h>
#include <KisResourceTypes.h>
#include <KisResourceUserOperations.h>
#include <KisTagFilterResourceProxyModel.h>
#include <KisTagModel.h>
#include <KisTagResourceModel.h>
#include <KoCanvasResourceProvider.h>
#include <KoCanvasResourcesIds.h>
#include <KoToolBase.h>
#include <KoToolManager.h>
#include <application/kis_config.h>
#include <application/ui/workspace/KisViewManager.h>
#include <brushengine/KisPaintOpPresetUpdateProxy.h>
#include <brushengine/kis_paintop_preset.h>
#include <brushengine/kis_paintop_settings.h>
#include <canvas/kis_canvas_resource_provider.h>
#include <kactioncollection.h>
#include <kis_canvas2.h>
#include <kis_config_notifier.h>
#include <kis_image_config.h>
#include <kis_smoothing_options.h>
#include <widgets/kis_preset_live_preview_view.h>

#include <QAction>
#include <QHBoxLayout>
#include <QLabel>
#include <QListView>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QRegularExpression>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStyledItemDelegate>
#include <QVBoxLayout>

#include <klocalizedstring.h>

using namespace KisIOSTouch;
namespace Dynamics = KisIOSTouchBrushDynamics;

namespace
{
constexpr int BrushRowHeight = 64;
constexpr int ThumbnailExtent = 52;
constexpr int StarWidth = 44;
constexpr int PreviewWidth = 312;
constexpr int PreviewHeight = 92;

const QString FavoritesUrl = QStringLiteral("★ My Favorites");
const QString CurrentTagKey = QStringLiteral("iostouchui/brushTag");
const QString BrushToolId = QStringLiteral("KritaShape/KisToolBrush");

const QStringList SensitivityCurves {
    QStringLiteral("0,0;0.3,0.55;1,1;"),
    QStringLiteral("0,0;1,1;"),
    QStringLiteral("0,0;0.55,0.3;1,1;"),
};

const QList<Dynamics::Link> Links {
    Dynamics::Link::PressureToSize,
    Dynamics::Link::PressureToOpacity,
    Dynamics::Link::TiltToSize,
    Dynamics::Link::RollToRotation,
};

int resourceId(const QModelIndex &index)
{
    return index.data(Qt::UserRole + KisAbstractResourceModel::Id).toInt();
}

/// Preset names start with a sorting prefix, such as "b)_Basic-5_Size".
QString displayName(QString name)
{
    static const QRegularExpression prefix(QStringLiteral("^[A-Za-z0-9]{1,3}\\)[ _]*"));
    name.remove(prefix);
    return name.replace(QLatin1Char('_'), QLatin1Char(' ')).trimmed();
}

QString percentText(qreal value)
{
    return i18nc("Brush opacity percentage", "%1%", qRound(value * 100.0));
}

class BrushDelegate final : public QStyledItemDelegate
{
public:
    BrushDelegate(const QSet<int> *favorites, QObject *parent)
        : QStyledItemDelegate(parent)
        , m_favorites(favorites)
    {
    }

    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override
    {
        return QSize(120, BrushRowHeight);
    }

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setRenderHint(QPainter::SmoothPixmapTransform);
        const QRectF row = QRectF(option.rect).adjusted(0, 1, 0, -1);
        if (option.state & QStyle::State_Selected) {
            painter->setPen(Qt::NoPen);
            painter->setBrush(Colors::tint());
            painter->drawRoundedRect(row, 14, 14);
        }

        const QRectF frame(row.left() + 6, row.center().y() - ThumbnailExtent / 2.0, ThumbnailExtent, ThumbnailExtent);
        const qreal ratio = painter->device()->devicePixelRatioF();
        QImage image = KisResourceThumbnailCache::instance()->getImage(index,
                                                                       (frame.size() * ratio).toSize(),
                                                                       Qt::KeepAspectRatio,
                                                                       Qt::SmoothTransformation);
        QPainterPath clip;
        clip.addRoundedRect(frame, 9, 9);
        painter->save();
        painter->setClipPath(clip);
        painter->fillRect(frame, Qt::white);
        if (!image.isNull()) {
            const QSizeF size = QSizeF(image.size()).scaled(frame.size(), Qt::KeepAspectRatio);
            const QPointF corner = frame.center() - QPointF(size.width(), size.height()) / 2;
            painter->drawImage(QRectF(corner, size), image);
        }
        painter->restore();

        const QString name = displayName(index.data(Qt::UserRole + KisAbstractResourceModel::Name).toString());
        const QRectF text(frame.right() + 12, row.top(), row.right() - frame.right() - 12 - StarWidth, row.height());
        painter->setPen(Colors::text());
        painter->setFont(KisIOSTouch::font(option.widget, 15));
        painter->drawText(text,
                          Qt::AlignVCenter | Qt::AlignLeft,
                          painter->fontMetrics().elidedText(name, Qt::ElideRight, int(text.width())));

        const bool favorite = m_favorites->contains(resourceId(index));
        const QPointF star(row.right() - StarWidth / 2.0 - 11, row.center().y() - 11);
        painter->drawPixmap(star,
                            glyphPixmap(favorite ? Glyph::StarFilled : Glyph::Star,
                                        favorite ? Colors::favorite() : Colors::secondaryText(),
                                        22,
                                        ratio));
        painter->restore();
    }

private:
    const QSet<int> *m_favorites;
};
}

KisIOSTouchBrushPanel::KisIOSTouchBrushPanel(KisViewManager *viewManager, QWidget *parent)
    : QWidget(parent)
    , m_viewManager(viewManager)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);

    m_tabs = new SegmentedControl({i18nc("Tab of the brush panel", "Library"),
                                   i18nc("Tab of the brush panel", "Settings")},
                                  this);
    layout->addWidget(m_tabs);
    m_pages = new QStackedWidget(this);
    m_pages->addWidget(createLibrary());
    m_pages->addWidget(createSettings());
    layout->addWidget(m_pages, 1);
    connect(m_tabs, &SegmentedControl::activated, this, [this](int index) {
        m_pages->setCurrentIndex(index);
        syncSettings();
    });

    KisCanvasResourceProvider *provider = m_viewManager->canvasResourceProvider();
    connect(provider, &KisCanvasResourceProvider::sigPaintOpPresetChanged, this, [this](const KisPaintOpPresetSP preset) {
        setCurrentPreset(preset);
    });
    if (provider->resourceManager()) {
        connect(provider->resourceManager(), &KoCanvasResourceProvider::canvasResourceChanged, this, [this](int key) {
            if (key == KoCanvasResource::Size || key == KoCanvasResource::Opacity || key == KoCanvasResource::Flow) {
                syncSettings();
            }
        });
    }
    setCurrentPreset(provider->currentPreset());
}

KisIOSTouchBrushPanel::~KisIOSTouchBrushPanel()
{
    QObject::disconnect(m_presetConnection);
}

void KisIOSTouchBrushPanel::showLibrary()
{
    m_tabs->setCurrentIndex(0);
    m_pages->setCurrentIndex(0);
}

QWidget *KisIOSTouchBrushPanel::createLibrary()
{
    auto *page = new QWidget(m_pages);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);

    m_tagBar = new ChipBar(page);
    KisKineticScroller::createPreconfiguredScroller(m_tagBar);
    layout->addWidget(m_tagBar);

    m_tagModel = new KisTagModel(ResourceType::PaintOpPresets, this);
    m_favoriteLinks = new KisTagResourceModel(ResourceType::PaintOpPresets, this);
    m_brushes = new KisTagFilterResourceProxyModel(ResourceType::PaintOpPresets, this);
    m_brushes->sort(KisAbstractResourceModel::Name);

    m_list = new QListView(page);
    prepareScrollArea(m_list);
    m_list->setModel(m_brushes);
    m_list->setModelColumn(KisAbstractResourceModel::Name);
    m_list->setItemDelegate(new BrushDelegate(&m_favorites, m_list));
    m_list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->setUniformItemSizes(true);
    m_list->setFocusPolicy(Qt::NoFocus);
    m_list->viewport()->installEventFilter(this);
    KisKineticScroller::createPreconfiguredScroller(m_list);
    layout->addWidget(m_list, 1);

    connect(m_tagBar, &ChipBar::activated, this, &KisIOSTouchBrushPanel::showTag);
    connect(m_list, &QListView::clicked, this, &KisIOSTouchBrushPanel::slotBrushClicked);
    return page;
}

QWidget *KisIOSTouchBrushPanel::createSettings()
{
    m_settingsArea = new QScrollArea(m_pages);
    prepareScrollArea(m_settingsArea);
    m_settingsArea->setWidgetResizable(true);
    auto *page = new QWidget(m_settingsArea);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    m_preview = new KisPresetLivePreviewView(page);
    m_preview->setFrameShape(QFrame::NoFrame);
    // The preview paints with the text color on the window color.
    QPalette previewPalette = m_preview->palette();
    previewPalette.setColor(QPalette::Window, QColor(32, 32, 35));
    previewPalette.setColor(QPalette::Base, QColor(32, 32, 35));
    previewPalette.setColor(QPalette::Text, Qt::white);
    m_preview->setPalette(previewPalette);
    m_preview->setInteractive(false);
    m_preview->setAttribute(Qt::WA_TransparentForMouseEvents);
    // The preview takes the size of its image from the size of the widget.
    m_preview->setFixedSize(PreviewWidth, PreviewHeight);
    m_preview->setup(m_viewManager->canvasResourceProvider()->resourceManager());
    layout->addWidget(m_preview, 0, Qt::AlignHCenter);
    m_brushName = createCaption(QString(), page);
    layout->addWidget(m_brushName);

    KisCanvasResourceProvider *provider = m_viewManager->canvasResourceProvider();
    m_size = new TrackSlider(Qt::Horizontal, i18n("Brush Size"), page);
    layout->addWidget(m_size);
    connect(m_size, &TrackSlider::positionChanged, provider, [this, provider](qreal position) {
        provider->setSize(Dynamics::positionToSize(position, maximumBrushSize()));
    });

    m_opacity = new TrackSlider(Qt::Horizontal, i18n("Brush Opacity"), page);
    layout->addWidget(m_opacity);
    connect(m_opacity, &TrackSlider::positionChanged, provider, [provider](qreal position) {
        provider->setOpacity(position);
    });

    m_flow = new TrackSlider(Qt::Horizontal, i18n("Brush Flow"), page);
    layout->addWidget(m_flow);
    connect(m_flow, &TrackSlider::positionChanged, provider, [provider](qreal position) {
        provider->setFlow(position);
    });

    m_smoothing = new TrackSlider(Qt::Horizontal, i18n("Line Smoothing"), page);
    layout->addWidget(m_smoothing);
    connect(m_smoothing, &TrackSlider::positionChanged, this, &KisIOSTouchBrushPanel::changeSmoothing);

    m_pressureCaption = createCaption(i18n("Pen pressure changes"), page);
    layout->addWidget(m_pressureCaption);
    m_pressureGroup = new SwitchGroup(page);
    layout->addWidget(m_pressureGroup);
    m_linkSwitches.append(m_pressureGroup->addSwitch(i18nc("Changed by pen pressure", "Size")));
    m_linkSwitches.append(m_pressureGroup->addSwitch(i18nc("Changed by pen pressure", "Opacity")));

    layout->addWidget(createCaption(i18n("Pressure sensitivity for all brushes"), page));
    m_sensitivity = new SegmentedControl({i18nc("Pressure sensitivity", "Soft"),
                                          i18nc("Pressure sensitivity", "Normal"),
                                          i18nc("Pressure sensitivity", "Firm")},
                                         page);
    layout->addWidget(m_sensitivity);
    connect(m_sensitivity, &SegmentedControl::activated, this, [](int index) {
        KisConfig(false).setPressureTabletCurve(SensitivityCurves.value(index));
        KisConfigNotifier::instance()->notifyConfigChanged();
    });

    m_pencilCaption = createCaption(QStringLiteral("Apple Pencil"), page);
    layout->addWidget(m_pencilCaption);
    m_pencilGroup = new SwitchGroup(page);
    layout->addWidget(m_pencilGroup);
    m_linkSwitches.append(m_pencilGroup->addSwitch(i18n("Tilt changes the size")));
    m_linkSwitches.append(m_pencilGroup->addSwitch(i18n("Barrel roll turns the brush")));

    for (int i = 0; i < m_linkSwitches.size(); ++i) {
        connect(m_linkSwitches.at(i), &QAbstractButton::clicked, this, [this, i](bool checked) {
            if (!m_preset) {
                return;
            }
            {
                // All the properties of the option change as one step.
                KisPaintOpPreset::UpdatedPostponer postponer(m_preset);
                Dynamics::setActive(m_preset->settings().data(), Links.at(i), checked);
            }
            syncSettings();
        });
    }

    auto *buttons = new QHBoxLayout;
    buttons->setSpacing(8);
    m_reset = new WideButton(i18nc("Undo the changes of a brush", "Reset"), page);
    buttons->addWidget(m_reset);
    m_save = new WideButton(i18nc("Keep the changes of a brush", "Save"), page);
    buttons->addWidget(m_save);
    layout->addLayout(buttons);
    connect(m_reset, &QAbstractButton::clicked, this, [this] {
        QAction *action = m_viewManager ? m_viewManager->actionCollection()->action(QStringLiteral("reload_preset_action"))
                                        : nullptr;
        if (action) {
            action->trigger();
        }
        setCurrentPreset(m_viewManager->canvasResourceProvider()->currentPreset());
    });
    connect(m_save, &QAbstractButton::clicked, this, [this] {
        if (m_preset) {
            KisResourceUserOperations::updateResourceWithUserInput(window(), m_preset);
            syncSettings();
        }
    });

    auto *editor = new WideButton(i18n("All Brush Settings"), page);
    layout->addWidget(editor);
    connect(editor, &QAbstractButton::clicked, this, &KisIOSTouchBrushPanel::editorRequested);
    layout->addStretch(1);

    m_settingsArea->setWidget(page);
    // The scroll area turns this on for its content.
    page->setAutoFillBackground(false);
    KisKineticScroller::createPreconfiguredScroller(m_settingsArea);
    return m_settingsArea;
}

bool KisIOSTouchBrushPanel::eventFilter(QObject *watched, QEvent *event)
{
    if (m_list && watched == m_list->viewport() && event->type() == QEvent::MouseButtonPress) {
        m_pressPoint = static_cast<QMouseEvent *>(event)->position().toPoint();
    }
    return QWidget::eventFilter(watched, event);
}

void KisIOSTouchBrushPanel::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    // Tags and brushes can change in other windows, such as the brush editor.
    reloadTags();
    syncLibrary();
    syncSettings();
}

void KisIOSTouchBrushPanel::reloadTags()
{
    QList<KisTagSP> tags;
    KisTagSP allBrushes;
    m_favoriteTag = nullptr;
    for (int row = 0; row < m_tagModel->rowCount(); ++row) {
        const KisTagSP tag = m_tagModel->tagForIndex(m_tagModel->index(row, 0));
        if (!tag || tag->url() == KisAllTagsModel::urlAllUntagged()) {
            continue;
        }
        if (tag->url() == KisAllTagsModel::urlAll()) {
            allBrushes = tag;
        } else if (tag->url() == FavoritesUrl) {
            m_favoriteTag = tag;
        } else {
            tags.append(tag);
        }
    }
    if (!m_favoriteTag) {
        // The user can delete the tag, but the stars of the list need it.
        m_favoriteTag = m_tagModel->addTag(FavoritesUrl, false, {});
    }
    if (m_favoriteTag) {
        tags.prepend(m_favoriteTag);
    }
    if (allBrushes) {
        tags.append(allBrushes);
    }

    m_tags = tags;
    reloadFavorites();

    QStringList labels;
    int current = 0;
    const QString currentUrl = KisConfig(true).readEntry<QString>(CurrentTagKey, FavoritesUrl);
    for (int i = 0; i < m_tags.size(); ++i) {
        const KisTagSP &tag = m_tags.at(i);
        labels.append(tag == m_favoriteTag ? i18nc("Favorite brushes", "Favorites")
                          : tag == allBrushes ? i18nc("All brushes", "All")
                                              : tag->name());
        if (tag->url() == currentUrl) {
            current = i;
        }
    }
    m_tagBar->setChips(labels);
    m_tagBar->setCurrentIndex(current);
    if (!m_tags.isEmpty()) {
        m_brushes->setTagFilter(m_tags.at(current));
    }
}

void KisIOSTouchBrushPanel::showTag(int index)
{
    if (index < 0 || index >= m_tags.size()) {
        return;
    }
    KisConfig(false).writeEntry<QString>(CurrentTagKey, m_tags.at(index)->url());
    m_brushes->setTagFilter(m_tags.at(index));
    m_list->scrollToTop();
    syncLibrary();
}

void KisIOSTouchBrushPanel::reloadFavorites()
{
    m_favorites.clear();
    if (m_favoriteTag) {
        m_favoriteLinks->setTagsFilter(QVector<KisTagSP> {m_favoriteTag});
        for (int row = 0; row < m_favoriteLinks->rowCount(); ++row) {
            m_favorites.insert(m_favoriteLinks->index(row, 0)
                                   .data(Qt::UserRole + KisAllTagResourceModel::ResourceId)
                                   .toInt());
        }
    }
    m_list->viewport()->update();
}

void KisIOSTouchBrushPanel::toggleFavorite(const QModelIndex &index)
{
    if (!m_favoriteTag) {
        return;
    }
    const int id = resourceId(index);
    if (m_favorites.contains(id)) {
        m_favoriteLinks->untagResources(m_favoriteTag, {id});
    } else {
        m_favoriteLinks->tagResources(m_favoriteTag, {id});
    }
    reloadFavorites();
}

void KisIOSTouchBrushPanel::slotBrushClicked(const QModelIndex &index)
{
    if (!index.isValid()) {
        return;
    }
    if (m_pressPoint.x() >= m_list->visualRect(index).right() - StarWidth) {
        toggleFavorite(index);
        syncLibrary();
        return;
    }

    if (m_preset && m_preset->resourceId() == resourceId(index)) {
        // A second tap opens the settings of the chosen brush.
        m_tabs->setCurrentIndex(1);
        m_pages->setCurrentIndex(1);
        syncSettings();
    }
    if (const KoResourceSP resource = m_brushes->resourceForIndex(index)) {
        Q_EMIT presetChosen(resource);
    }
}

void KisIOSTouchBrushPanel::setCurrentPreset(const KisPaintOpPresetSP &preset)
{
    QObject::disconnect(m_presetConnection);
    m_preset = preset;
    if (m_preset) {
        m_presetConnection = connect(m_preset->updateProxy().data(),
                                     &KisPaintOpPresetUpdateProxy::sigSettingsChanged,
                                     this,
                                     &KisIOSTouchBrushPanel::syncSettings);
    }
    if (isVisible()) {
        syncLibrary();
        syncSettings();
    }
}

void KisIOSTouchBrushPanel::syncLibrary()
{
    const QModelIndex index = m_preset ? m_brushes->indexForResourceId(m_preset->resourceId()) : QModelIndex();
    if (index.isValid()) {
        m_list->setCurrentIndex(index.siblingAtColumn(m_list->modelColumn()));
    } else {
        m_list->clearSelection();
        m_list->setCurrentIndex(QModelIndex());
    }
}

void KisIOSTouchBrushPanel::syncSettings()
{
    if (!isVisible() || m_pages->currentIndex() != 1 || !m_viewManager) {
        return;
    }

    KisCanvasResourceProvider *provider = m_viewManager->canvasResourceProvider();
    const qreal size = provider->size();
    m_size->setPosition(Dynamics::sizeToPosition(size, maximumBrushSize()));
    m_size->setValueText(i18nc("Brush size in pixels",
                               "%1 px",
                               size < 10.0 ? QString::number(size, 'f', 1) : QString::number(qRound(size))));
    m_opacity->setPosition(provider->opacity());
    m_opacity->setValueText(percentText(provider->opacity()));
    m_flow->setPosition(provider->flow());
    m_flow->setValueText(percentText(provider->flow()));
    syncSmoothing();

    m_sensitivity->setCurrentIndex(SensitivityCurves.indexOf(KisConfig(true).pressureTabletCurve()));

    const bool hasPreset = m_preset && m_preset->settings();
    m_reset->setEnabled(hasPreset && m_preset->isDirty());
    m_save->setEnabled(hasPreset && m_preset->isDirty());
    if (!hasPreset) {
        return;
    }

    m_brushName->setText(displayName(m_preset->name()));
    m_preview->setCurrentPreset(m_preset);
    m_preview->requestUpdateStroke();

    const KisPaintOpSettingsSP settings = m_preset->settings();
    const QString engine = m_preset->paintOp().id();
    for (int i = 0; i < m_linkSwitches.size(); ++i) {
        Switch *control = m_linkSwitches.at(i);
        const bool supported = Dynamics::isSupported(engine, settings.data(), Links.at(i));
        control->parentWidget()->setVisible(supported);
        control->setChecked(supported && Dynamics::isActive(settings.data(), Links.at(i)));
    }
    const auto anySupported = [this](int first) {
        return !m_linkSwitches.at(first)->parentWidget()->isHidden()
            || !m_linkSwitches.at(first + 1)->parentWidget()->isHidden();
    };
    m_pressureGroup->setVisible(anySupported(0));
    m_pressureCaption->setVisible(anySupported(0));
    m_pencilGroup->setVisible(anySupported(2));
    m_pencilCaption->setVisible(anySupported(2));
}

QObject *KisIOSTouchBrushPanel::brushTool() const
{
    // The tool creates its option widget on activation, and changing the
    // smoothing needs that widget.
    KoToolManager *manager = KoToolManager::instance();
    if (!m_viewManager || !m_viewManager->canvasBase() || manager->activeToolId() != BrushToolId) {
        return nullptr;
    }
    return manager->toolById(m_viewManager->canvasBase(), BrushToolId);
}

void KisIOSTouchBrushPanel::syncSmoothing()
{
    const QObject *tool = brushTool();
    m_smoothing->setEnabled(tool);
    if (!tool) {
        return;
    }

    const int type = tool->property("smoothingType").toInt();
    const int distance = tool->property("smoothnessQualityMax").toInt();
    switch (type) {
    case KisSmoothingOptions::NO_SMOOTHING:
    case KisSmoothingOptions::SIMPLE_SMOOTHING:
        m_smoothing->setPosition(0);
        m_smoothing->setValueText(i18nc("Line smoothing", "Off"));
        break;
    case KisSmoothingOptions::WEIGHTED_SMOOTHING:
        m_smoothing->setPosition(Dynamics::smoothingToPosition(distance));
        m_smoothing->setValueText(QString::number(distance));
        break;
    case KisSmoothingOptions::STABILIZER:
        m_smoothing->setPosition(Dynamics::smoothingToPosition(distance));
        m_smoothing->setValueText(i18n("Stabilizer"));
        break;
    default:
        m_smoothing->setPosition(0);
        m_smoothing->setValueText(i18n("Pixel"));
    }
}

void KisIOSTouchBrushPanel::changeSmoothing(qreal position)
{
    QObject *tool = brushTool();
    if (!tool) {
        return;
    }

    if (position <= 0.0) {
        tool->setProperty("smoothingType", int(KisSmoothingOptions::SIMPLE_SMOOTHING));
    } else {
        const int distance = Dynamics::positionToSmoothing(position);
        if (tool->property("smoothingType").toInt() != KisSmoothingOptions::WEIGHTED_SMOOTHING) {
            tool->setProperty("smoothingType", int(KisSmoothingOptions::WEIGHTED_SMOOTHING));
        }
        tool->setProperty("smoothnessQualityMin", distance);
        tool->setProperty("smoothnessQualityMax", distance);
    }
    // The tool options show the same values.
    QMetaObject::invokeMethod(tool, "updateSettingsViews");

    // The slider keeps the exact place of the finger.
    m_smoothing->setValueText(position <= 0.0 ? i18nc("Line smoothing", "Off")
                                              : QString::number(Dynamics::positionToSmoothing(position)));
}

qreal KisIOSTouchBrushPanel::maximumBrushSize() const
{
    return qMax<qreal>(1.0, KisImageConfig(true).maxBrushSize());
}
