/*
 * SPDX-FileCopyrightText: 2026 The Krita iPadOS Port Contributors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "iostouchui.h"

#include "KisIOSTouchBrushDynamics.h"
#include "KisIOSTouchBrushPanel.h"
#include "KisIOSTouchColorPanel.h"
#include "KisIOSTouchColorWheel.h"
#include "KisIOSTouchCommandList.h"
#include "KisIOSTouchControls.h"
#include "KisIOSTouchLayerPanel.h"
#include "KisIOSTouchTextPanel.h"
#include "KisIOSTouchToolOptions.h"

#include <KisDockerHud.h>
#include <KisDlgInternalColorSelector.h>
#include <KisKineticScroller.h>
#include <KoColorDisplayRendererInterface.h>
#include <application/ui/workspace/KisMainWindow.h>
#include <application/ui/workspace/KisView.h>
#include <input/ui/KisPopupWidgetInterface.h>
#include <KisQuickPinchRecognizer.h>
#include <KisResourceModel.h>
#include <KisResourceThumbnailCache.h>
#include <KisResourceTypes.h>
#include <KisTagFilterResourceProxyModel.h>
#include <KisTagModel.h>
#include <application/ui/workspace/KisViewManager.h>
#include <KoCanvasResourceProvider.h>
#include <KoCanvasResourcesIds.h>
#include <KoColor.h>
#include <KoCompositeOpIds.h>
#include <KoInputDevice.h>
#include <KoResource.h>
#include <KoToolBase.h>
#include <KoToolFactoryBase.h>
#include <KoToolManager.h>
#include <KoToolRegistry.h>
#include <brushengine/kis_paintop_preset.h>
#include <brushengine/kis_paintop_settings.h>
#include <kactioncollection.h>
#include <application/ui/orchestration/kis_action.h>
#include <document/KisDocument.h>
#include <kis_canvas2.h>
#include <kis_coordinates_converter.h>
#include <canvas/KisCanvasOverlay.h>
#include <canvas/kis_canvas_resource_provider.h>
#include <application/kis_config.h>
#include <kis_icon_utils.h>
#include <kis_image_config.h>
#include <input/ui/kis_input_manager.h>
#include <tool/kis_paintop_box.h>

#include <QAction>
#include <QFileInfo>
#include <QComboBox>
#include <QDialog>
#include <QEvent>
#include <QFrame>
#include <QGuiApplication>
#include <QHash>
#include <QIcon>
#include <QListView>
#include <QLabel>
#include <QMargins>
#include <QMenu>
#include <QMenuBar>
#include <QPainter>
#include <QPointer>
#include <QScreen>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStringList>
#include <QStyle>
#include <QStyleOption>
#include <QTimer>
#include <QToolButton>
#include <QVariant>
#include <QVBoxLayout>
#include <QWindow>

#include <algorithm>
#include <functional>
#include <utility>

#include <klocalizedstring.h>
#include <kpluginfactory.h>

using namespace KisIOSTouch;
namespace Dynamics = KisIOSTouchBrushDynamics;

namespace
{
constexpr int OverlayMargin = 10;
constexpr int BarSpacing = 10;
constexpr int SideBarHeight = 540;
constexpr int MinimumSideBarHeight = 320;
constexpr int PanelWidth = 336;
/// The options of the fill and selection tools do not fit in a usual panel.
constexpr int ToolPanelWidth = 420;
constexpr int ToolPanelHeight = 640;
constexpr int MinimumPanelHeight = 190;
constexpr int BubbleSpacing = 14;
constexpr int MaximumTitleWidth = 180;
constexpr int QuickMenuBrushes = 5;
constexpr int ToolNameDuration = 1200;
/// The window controls of iPadOS cover this width of a window that does not
/// fill the screen. They are not a part of the safe area.
constexpr int WindowControlsWidth = 76;

const QString CanvasOnlyStartupModeKey = QStringLiteral("iostouchui/canvasOnlyStartupMode");
const QString LastControlsVisibleKey = QStringLiteral("iostouchui/lastControlsVisible");
const QString LeftHandedKey = QStringLiteral("iostouchui/leftHanded");
/// The name of the brush that the brush button returns to after a restart.
const QString LastBrushKey = QStringLiteral("iostouchui/lastBrush");
const QString StartupRememberLast = QStringLiteral("remember-last");
const QString StartupShowControls = QStringLiteral("show-controls");
const QString StartupHideControls = QStringLiteral("hide-controls");
const QString BrushToolId = QStringLiteral("KritaShape/KisToolBrush");
const QString TextToolId = QStringLiteral("SvgTextTool");
const QString SamplerToolId = QStringLiteral("KritaSelected/KisToolColorSampler");
const QString FavoriteBrushesUrl = QStringLiteral("★ My Favorites");
/// The Apple Pencil handler of the application reads these entries.
const QString PencilSqueezeKey = QStringLiteral("iostouchui/pencilSqueeze");
const QString PencilDoubleTapKey = QStringLiteral("iostouchui/pencilDoubleTap");
/// The Apple Pencil handler of the application reads and sets these properties.
const char QuickMenuShownProperty[] = "touchInterfaceShown";
const char QuickMenuPositionProperty[] = "globalPosition";

const QString ColorPanelStyle = QStringLiteral(
    "QDialog#KisIOSTouchColorPanel {"
    "  background-color: rgb(32, 32, 35);"
    "  border: 1px solid rgba(255, 255, 255, 26);"
    "  border-radius: 22px;"
    "}");


}

class KisIOSTouchPopupAdapter final : public QObject, public KisPopupWidgetInterface
{
    Q_OBJECT
    Q_INTERFACES(KisPopupWidgetInterface)

public:
    using VisibilityCallback = std::function<bool()>;
    using DismissCallback = std::function<void()>;

    KisIOSTouchPopupAdapter(VisibilityCallback visibilityCallback,
                            DismissCallback dismissCallback,
                            QObject *parent)
        : QObject(parent)
        , m_visibilityCallback(std::move(visibilityCallback))
        , m_dismissCallback(std::move(dismissCallback))
    {
    }

    void registerWith(KisInputManager *inputManager)
    {
        if (m_registered && m_inputManager == inputManager) {
            return;
        }

        if (!inputManager) {
            return;
        }

        if (m_registered) {
            finish();
        }

        m_registered = true;
        m_inputManager = inputManager;
        inputManager->registerPopupWidget(this);
    }

    void popup(const QPoint &) override
    {
        // The touch UI positions and shows its panels before registering them.
    }

    bool onScreen() override
    {
        return m_visibilityCallback && m_visibilityCallback();
    }

    void dismiss() override
    {
        m_registered = false;
        m_inputManager = nullptr;
        if (m_dismissCallback) {
            m_dismissCallback();
        }
    }

    void finish()
    {
        if (!m_registered) {
            return;
        }

        m_registered = false;
        m_inputManager = nullptr;
        Q_EMIT finished();
    }

Q_SIGNALS:
    void finished() override;

private:
    VisibilityCallback m_visibilityCallback;
    DismissCallback m_dismissCallback;
    QPointer<KisInputManager> m_inputManager;
    bool m_registered {false};
};

K_PLUGIN_FACTORY_WITH_JSON(KritaIOSTouchUIFactory, "kritaiostouchui.json", registerPlugin<KisIOSTouchUI>();)

class KisIOSTouchUI::Private final : public QObject
{
public:
    Private(KisIOSTouchUI *qq, KisViewManager *viewManager, QAction *touchUiAction, QAction *quickMenuAction)
        : QObject(qq)
        , viewManager(viewManager)
        , touchUiAction(touchUiAction)
        , quickMenuAction(quickMenuAction)
    {
        if (!viewManager || !viewManager->mainWindowAsQWidget()) {
            return;
        }

        mainWindow = viewManager->mainWindowAsQWidget();
        mainWindow->installEventFilter(this);

#ifdef Q_OS_IOS
        if (qGuiApp) {
            connect(qGuiApp,
                    &QGuiApplication::applicationStateChanged,
                    this,
                    [this](Qt::ApplicationState state) {
                        invalidatePendingLayout();
                        if (state == Qt::ApplicationActive) {
                            scheduleLayout();
                        } else {
                            hideAllOverlays();
                        }
                    });
        }
#endif

        popupAdapter = new KisIOSTouchPopupAdapter(
            [this] {
                return hasTemporaryPanel();
            },
            [this] {
                hidePanels(false);
            },
            this);

        if (touchUiAction) {
            touchUiAction->setCheckable(true);
            {
                KisConfig cfg(true);
                QSignalBlocker blocker(touchUiAction);
                touchUiAction->setChecked(
                    cfg.readEntry<bool>(LastControlsVisibleKey, true));
            }
            connect(touchUiAction, &QAction::toggled, this, [this](bool checked) {
                KisConfig cfg(false);
                cfg.writeEntry(LastControlsVisibleKey, checked);
                if (!checked) {
                    hideAllOverlays();
                }
                scheduleLayout();
            });
        }

        if (quickMenuAction) {
            connect(quickMenuAction, &QAction::triggered, this, [this] {
                toggleQuickMenu();
            });
        }

        canvasOnlyAction = findAction(QStringLiteral("view_show_canvas_only"));
        if (canvasOnlyAction) {
            connect(canvasOnlyAction, &QAction::toggled, this, [this](bool checked) {
                if (!checked) {
                    hideAllOverlays();
                }
                scheduleLayout();
            });
        }

        connect(viewManager, &KisViewManager::viewChanged, this, [this] {
            hideAllOverlays();
            updateColorPanelDisplayRenderer();
            scheduleLayout();
        });

        connect(viewManager->mainWindow(), &KisMainWindow::restoringDone, this, [this] {
            initialize();
        });
        connect(viewManager->mainWindow(), &KisMainWindow::guiLoadingFinished, this, [this] {
            initialize();
        });
        connect(viewManager->mainWindow(), &KisMainWindow::themeChanged, this, [this] {
            updateColorButton(this->viewManager->canvasResourceProvider()->fgColor());
        });

        QTimer::singleShot(0, this, [this] {
            initialize();
        });
    }

    ~Private() override
    {
        hideAllOverlays();
        if (canvas) {
            canvas->removeEventFilter(this);
        }
        if (window) {
            window->removeEventFilter(this);
        }
        if (mainWindow) {
            mainWindow->removeEventFilter(this);
        }

        // The overlays drop their event filters before their content goes away.
        qDeleteAll(overlays);
        overlays.clear();

        delete restoreControls.data();
        delete quickMenu.data();
        delete colorPanel.data();
        delete selectorPanel.data();
        delete brushPanel.data();
        delete layerPanel.data();
        delete toolPanel.data();
        delete pencilPanel.data();
        delete commandPanel.data();
        delete valueBubble.data();
        delete sideBar.data();
        delete documentBar.data();
        delete toolBar.data();
        delete drawBar.data();
        delete interfaceMenu;
    }

    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if ((watched == mainWindow || watched == canvas || watched == window)
            && (event->type() == QEvent::Resize
                || event->type() == QEvent::Move
                || event->type() == QEvent::Show
                || event->type() == QEvent::Hide
                || event->type() == QEvent::LayoutRequest
                || event->type() == QEvent::ParentChange
                || event->type() == QEvent::WindowStateChange
                || event->type() == QEvent::SafeAreaMarginsChange)) {
            scheduleLayout();
        }

        if (event->type() == QEvent::Paint && watched->isWidgetType()) {
            auto *widget = static_cast<QWidget *>(watched);
            // Qt leaves out the styled background of a translucent window, so
            // a control that is an own window paints it here.
            if (overlays.contains(widget)
                && widget->testAttribute(Qt::WA_StyledBackground)
                && widget->testAttribute(Qt::WA_NoSystemBackground)) {
                QStyleOption option;
                option.initFrom(widget);
                QPainter painter(widget);
                widget->style()->drawPrimitive(QStyle::PE_Widget, &option, &painter, widget);
            }
        }

        return QObject::eventFilter(watched, event);
    }

private:
    /**
     * The iPadOS canvas is composed with the widgets of the main window. Other
     * platforms may draw the canvas on a native surface that covers these
     * widgets, so every control goes through a canvas overlay there.
     */
    void addOverlay(QWidget *widget)
    {
#ifdef Q_OS_IOS
        Q_UNUSED(widget)
#else
        auto *overlay = new KisCanvasOverlay(widget, this);
        overlay->setContentOwner(mainWindow);
        overlays.insert(widget, overlay);
        widget->installEventFilter(this);
        if (canvas) {
            overlay->attach(canvas);
        }
#endif
    }

    void setOverlayGeometry(QWidget *widget, const QRect &mainWindowRect)
    {
        if (KisCanvasOverlay *overlay = overlays.value(widget)) {
            widget->resize(mainWindowRect.size());
            overlay->move(canvas->mapFrom(mainWindow, mainWindowRect.topLeft()));
        } else {
            widget->setGeometry(mainWindowRect);
        }
    }

    void setOverlayVisible(QWidget *widget, bool visible)
    {
        if (!widget) {
            return;
        }
        if (KisCanvasOverlay *overlay = overlays.value(widget)) {
            overlay->setVisible(visible);
        } else {
            widget->setVisible(visible);
        }
    }

    void initialize()
    {
        if (initialized || !mainWindow) {
            scheduleLayout();
            return;
        }

        initialized = true;
        createDocumentBar();
        createToolBar();
        createDrawBar();
        createSideBar();
        createRestoreButton();
        connectResourceState();
        scheduleLayout();
    }

    QAction *findAction(const QString &id) const
    {
        return viewManager && viewManager->actionCollection()
            ? viewManager->actionCollection()->action(id)
            : nullptr;
    }

    void triggerAction(const QString &id)
    {
        QAction *action = findAction(id);
        if (action && action->isEnabled()) {
            action->trigger();
        }
    }

    /// A button of an existing action. It closes the open panels.
    IconButton *createActionButton(QWidget *parent, const QString &actionId, Glyph glyph, const QString &name)
    {
        auto *button = new IconButton(glyph, name, parent);
        if (QAction *action = findAction(actionId)) {
            button->setDefaultAction(action);
            button->setToolTip(name);
            connect(button, &QToolButton::pressed, this, [this] {
                hidePanels();
            });
        } else {
            button->setEnabled(false);
        }
        return button;
    }

    /// A button with its own behavior. A checkable button shows a state that
    /// syncToolButtons() or syncPanelButtons() decide, not the tap itself.
    template<typename Function>
    IconButton *createButton(QWidget *parent, Glyph glyph, const QString &name, bool checkable, Function function)
    {
        auto *button = new IconButton(glyph, name, parent);
        button->setCheckable(checkable);
        connect(button, &QToolButton::clicked, this, function);
        return button;
    }

    void createDocumentBar()
    {
        documentBar = new Capsule(Qt::Horizontal, mainWindow);
        galleryButton = createButton(documentBar, Glyph::Back, i18n("Close document"), false, [this] {
            hidePanels();
            triggerAction(QStringLiteral("file_close"));
        });
        galleryButton->setLabel(i18n("Gallery"));
        documentBar->addWidget(galleryButton);

        titleButton = new IconButton(Glyph::None, i18n("Document"), documentBar);
        titleButton->setMaximumLabelWidth(MaximumTitleWidth);
        auto *menu = new QMenu(titleButton);
        prepareMenu(menu);
        for (const QString &id : {QStringLiteral("file_save"),
                                  QStringLiteral("file_save_as"),
                                  QStringLiteral("file_export_file"),
                                  QString(),
                                  QStringLiteral("imagesize"),
                                  QStringLiteral("canvassize"),
                                  QStringLiteral("image_properties"),
                                  QStringLiteral("mirror_canvas")}) {
            if (id.isEmpty()) {
                menu->addSeparator();
            } else if (QAction *action = findAction(id)) {
                menu->addAction(action);
            }
        }
        titleButton->setMenu(menu);
        titleButton->setPopupMode(QToolButton::InstantPopup);
        connect(titleButton, &QToolButton::pressed, this, [this] {
            hidePanels();
        });
        documentBar->addWidget(titleButton);

        commandButton = createButton(documentBar, Glyph::More, i18n("All Commands"), true, [this] {
            ensureCommandPanel();
            togglePanel(commandPanel);
        });
        documentBar->addWidget(commandButton);
        hideControlsButton = createButton(documentBar, Glyph::Hide, i18n("Hide Drawing Controls"), false, [this] {
            if (touchUiAction) {
                touchUiAction->setChecked(false);
            }
        });
        documentBar->addWidget(hideControlsButton);
        documentBar->hide();
        addOverlay(documentBar);
    }

    void createToolBar()
    {
        toolBar = new Capsule(Qt::Horizontal, mainWindow);

        // The first buttons stay when the window is narrow.
        addToolGroup(Glyph::Select,
                     i18n("Selection"),
                     {QStringLiteral("KisToolSelectOutline"),
                      QStringLiteral("KisToolSelectRectangular"),
                      QStringLiteral("KisToolSelectElliptical"),
                      QStringLiteral("KisToolSelectPolygonal"),
                      QStringLiteral("KisToolSelectContiguous"),
                      QStringLiteral("KisToolSelectSimilar"),
                      QStringLiteral("KisToolSelectMagnetic")});
        addToolGroup(Glyph::Transform,
                     i18n("Transform"),
                     {QStringLiteral("KisToolTransform"),
                      QStringLiteral("KritaTransform/KisToolMove"),
                      QStringLiteral("KisToolCrop")});
        addToolGroup(Glyph::Fill,
                     i18n("Fill"),
                     {QStringLiteral("KritaFill/KisToolFill"),
                      QStringLiteral("KritaFill/KisToolGradient"),
                      QStringLiteral("KisToolEncloseAndFill")});
        addToolGroup(Glyph::Shapes,
                     i18n("Shapes"),
                     {QStringLiteral("KritaShape/KisToolLine"),
                      QStringLiteral("KritaShape/KisToolRectangle"),
                      QStringLiteral("KritaShape/KisToolEllipse"),
                      QStringLiteral("KisToolPolygon"),
                      QStringLiteral("KisToolPolyline"),
                      QStringLiteral("KisToolPath")});
        addToolGroup(Glyph::Assistants,
                     i18n("Drawing Assistants"),
                     {QStringLiteral("KisAssistantTool"), QStringLiteral("KritaShape/KisToolMeasure")});
        addToolGroup(Glyph::Text, i18n("Text"), {QStringLiteral("SvgTextTool")});
        addToolGroup(Glyph::Sampler, i18nc("Tool that picks a color from the image", "Eyedropper"), {QStringLiteral("KritaSelected/KisToolColorSampler")});

        moreToolsButton = new IconButton(Glyph::Expand, i18n("More Tools"), toolBar);
        moreToolsButton->setCheckable(true);
        auto *menu = new QMenu(moreToolsButton);
        prepareMenu(menu);
        connect(menu, &QMenu::aboutToShow, this, [this, menu] {
            menu->clear();
            for (int i = visibleToolGroups; i < toolGroups.size(); ++i) {
                menu->addAction(toolGroups.at(i).name, this, [this, i] {
                    activateToolGroup(i);
                });
            }
        });
        moreToolsButton->setMenu(menu);
        moreToolsButton->setPopupMode(QToolButton::InstantPopup);
        moreToolsButton->hide();
        toolBar->addWidget(moreToolsButton);

        connect(KoToolManager::instance(), &KoToolManager::changedTool, this, [this] {
            syncToolButtons(viewManager->canvasResourceProvider()->currentPreset());
            if (toolPanel && toolPanel->isVisible()) {
                const int group = activeToolGroup();
                if (group >= 0) {
                    updateToolVariants(group);
                } else {
                    toolVariants->hide();
                }
                showToolOptions();
            }
        });
        toolBar->hide();
        addOverlay(toolBar);
    }

    void addToolGroup(Glyph glyph, const QString &name, const QStringList &toolIds)
    {
        ToolGroup group;
        for (const QString &id : toolIds) {
            if (KoToolRegistry::instance()->value(id)) {
                group.toolIds.append(id);
            }
        }
        if (group.toolIds.isEmpty()) {
            return;
        }

        group.name = name;
        group.currentId = group.toolIds.constFirst();
        const int index = toolGroups.size();
        group.button = createButton(toolBar, glyph, name, true, [this, index] {
            activateToolGroup(index);
        });
        toolBar->addWidget(group.button);
        toolGroups.append(group);
    }

    int activeToolGroup() const
    {
        const QString id = KoToolManager::instance()->activeToolId();
        for (int i = 0; i < toolGroups.size(); ++i) {
            if (toolGroups.at(i).toolIds.contains(id)) {
                return i;
            }
        }
        return -1;
    }

    void activateToolGroup(int index)
    {
        if (activeToolGroup() == index) {
            // A second tap opens the options of the active tool.
            ensureToolPanel();
            updateToolVariants(index);
            showToolOptions();
            togglePanel(toolPanel);
        } else {
            hidePanels();
            ensureStylusDevice();
            KoToolManager::instance()->switchToolRequested(toolGroups.at(index).currentId);
            if (!toolHintShown) {
                toolHintShown = true;
                viewManager->showFloatingMessage(toolGroups.at(index).name + QLatin1Char('\n')
                                                     + i18n("Tap the tool again to see its options"),
                                                 QIcon(),
                                                 2500);
            } else {
                showToolName(toolGroups.at(index).name);
            }
        }
        syncToolButtons(viewManager->canvasResourceProvider()->currentPreset());
    }

    /// The buttons have no captions, so the chosen tool tells its name.
    void showToolName(const QString &name)
    {
        viewManager->showFloatingMessage(name, QIcon(), ToolNameDuration);
    }

    void createDrawBar()
    {
        drawBar = new Capsule(Qt::Horizontal, mainWindow);
        brushButton = createButton(drawBar, Glyph::Brush, i18n("Brush Library"), true, [this] {
            if (brushIsActive()) {
                ensureBrushPanel();
                togglePanel(brushPanel);
            } else {
                hidePanels();
                activateBrush();
                if (brushIsActive()) {
                    showToolName(i18nc("Name of a tool", "Brush"));
                }
            }
            syncToolButtons(viewManager->canvasResourceProvider()->currentPreset());
        });
        drawBar->addWidget(brushButton);

        smudgeButton = createButton(drawBar, Glyph::Smudge, i18nc("Name of a tool", "Smudge"), true, [this] {
            hidePanels();
            activateSmudge();
            if (isSmudge(viewManager->canvasResourceProvider()->currentPreset())) {
                showToolName(i18nc("Name of a tool", "Smudge"));
            }
            syncToolButtons(viewManager->canvasResourceProvider()->currentPreset());
        });
        drawBar->addWidget(smudgeButton);

        eraserAction = findAction(QStringLiteral("eraser_preset_action"));
        eraserButton = createButton(drawBar, Glyph::Eraser, i18n("Eraser"), true, [this] {
            hidePanels();
            activateEraser();
        });
        if (eraserAction) {
            connect(eraserAction, &QAction::toggled, this, [this] {
                syncToolButtons(viewManager->canvasResourceProvider()->currentPreset());
            });
        }
        // The same brush can erase as well, for example after a double tap of
        // the Apple Pencil.
        eraseModeAction = findAction(QStringLiteral("erase_action"));
        if (eraseModeAction) {
            connect(eraseModeAction, &QAction::toggled, this, [this] {
                syncToolButtons(viewManager->canvasResourceProvider()->currentPreset());
            });
        }
        drawBar->addWidget(eraserButton);
        drawBar->addSeparator();

        layerButton = createButton(drawBar, Glyph::Layers, i18n("Layers"), true, [this] {
            ensureLayerPanel();
            togglePanel(layerPanel);
        });
        drawBar->addWidget(layerButton);

        colorButton = createButton(drawBar, Glyph::None, i18n("Foreground Color"), true, [this] {
            ensureStylusDevice();
            toggleColorPanel();
        });
        drawBar->addWidget(colorButton);
        drawBar->hide();
        addOverlay(drawBar);
    }

    void createRestoreButton()
    {
        restoreControls = new Capsule(Qt::Horizontal, mainWindow);
        restoreControls->addWidget(
            createButton(restoreControls, Glyph::Show, i18n("Show Drawing Controls"), false, [this] {
                if (touchUiAction) {
                    touchUiAction->setChecked(true);
                }
            }));
        restoreControls->hide();
        addOverlay(restoreControls);
    }

    void createSideBar()
    {
        sideBar = new Capsule(Qt::Vertical, mainWindow);
        sideBar->layout()->setSpacing(8);
        sideBar->layout()->setContentsMargins(CapsulePadding, 8, CapsulePadding, CapsulePadding);

        sizeSlider = new TrackSlider(Qt::Vertical, i18n("Brush Size"), sideBar);
        sizeSlider->setGlyph(Glyph::Size);
        sizeSlider->setCaption(i18nc("Short caption of the brush size slider", "Size"));
        sideBar->addWidget(sizeSlider, 1);
        opacitySlider = new TrackSlider(Qt::Vertical, i18n("Brush Opacity"), sideBar);
        opacitySlider->setGlyph(Glyph::Opacity);
        opacitySlider->setCaption(i18nc("Short caption of the brush opacity slider", "Opacity"));
        sideBar->addWidget(opacitySlider, 1);
        sideBar->addWidget(createActionButton(sideBar, QStringLiteral("edit_undo"), Glyph::Undo, i18n("Undo")));
        sideBar->addWidget(createActionButton(sideBar, QStringLiteral("edit_redo"), Glyph::Redo, i18n("Redo")));

        valueBubble = new ValueBubble(mainWindow);
        valueBubble->hide();
        addOverlay(valueBubble);

        for (TrackSlider *slider : {sizeSlider.data(), opacitySlider.data()}) {
            connect(slider, &TrackSlider::dragStarted, this, [this, slider] {
                ensureStylusDevice();
                showValueBubble(slider);
            });
            connect(slider, &TrackSlider::dragFinished, this, [this] {
                setOverlayVisible(valueBubble, false);
            });
        }
        connect(sizeSlider, &TrackSlider::positionChanged, this, [this](qreal position) {
            viewManager->canvasResourceProvider()->setSize(Dynamics::positionToSize(position, maximumBrushSize()));
            showValueBubble(sizeSlider);
        });
        connect(opacitySlider, &TrackSlider::positionChanged, this, [this](qreal position) {
            viewManager->canvasResourceProvider()->setOpacity(position);
            showValueBubble(opacitySlider);
        });

        sideBar->hide();
        addOverlay(sideBar);
    }

    void showValueBubble(TrackSlider *slider)
    {
        if (!valueBubble || !slider->isDragging()) {
            return;
        }

        const KisCanvasResourceProvider *provider = viewManager->canvasResourceProvider();
        const qreal size = provider->size();
        qreal zoom = 1.0;
        if (viewManager->canvasBase()) {
            zoom = viewManager->canvasBase()->coordinatesConverter()->effectiveZoom();
        }
        valueBubble->setBrush(size * zoom,
                              provider->opacity(),
                              slider == sizeSlider ? sizeText(size) : opacityText(provider->opacity()));

        const QSize extent = valueBubble->sizeHint();
        const QRect bar = sideBarGeometry;
        const int x = leftHanded() ? bar.left() - BubbleSpacing - extent.width() : bar.right() + BubbleSpacing;
        const int sliderTop = bar.top() + slider->y();
        const int y = qBound(0, sliderTop + (slider->height() - extent.height()) / 2, mainWindow->height() - extent.height());
        setOverlayGeometry(valueBubble, QRect(QPoint(x, y), extent));
        setOverlayVisible(valueBubble, true);
        valueBubble->raise();
    }

    void connectResourceState()
    {
        KisCanvasResourceProvider *provider = viewManager->canvasResourceProvider();
        connect(provider, &KisCanvasResourceProvider::sigOpacityChanged, this, [this](qreal value) {
            updateOpacitySlider(value);
        });
        connect(provider, &KisCanvasResourceProvider::sigFGColorChanged, this, [this](const KoColor &color) {
            updateColorButton(color);
            if (selectorPanel) {
                selectorPanel->slotColorUpdated(color);
            }
        });
        connect(provider, &KisCanvasResourceProvider::sigPaintOpPresetChanged, this, [this](const KisPaintOpPresetSP preset) {
            rememberPreset(preset);
            syncToolButtons(preset);
        });

        if (provider->resourceManager()) {
            connect(provider->resourceManager(),
                    &KoCanvasResourceProvider::canvasResourceChanged,
                    this,
                    [this](int key, const QVariant &value) {
                        if (key == KoCanvasResource::Size) {
                            updateSizeSlider(value.toReal());
                        }
                    });
        }

        updateSizeSlider(provider->size());
        updateOpacitySlider(provider->opacity());
        updateColorButton(provider->fgColor());
        // The application can start with the smudge preset of the last session.
        const QString lastBrush = KisConfig(true).readEntry<QString>(LastBrushKey, QString());
        if (!lastBrush.isEmpty()) {
            lastBrushPreset = findPreset([&lastBrush](const QString &name) {
                return name == lastBrush;
            });
        }
        rememberPreset(provider->currentPreset());
        syncToolButtons(provider->currentPreset());
    }

    Panel *createPanel(const QString &title, IconButton *button)
    {
        auto *panel = new Panel(title, i18n("Keep open while drawing"), i18n("Close"), mainWindow);
        connect(panel, &Panel::closeRequested, this, [this, panel] {
            setOverlayVisible(panel, false);
            updatePopupRegistration();
            syncPanelButtons();
        });
        connect(panel, &Panel::pinnedChanged, this, [this] {
            updatePopupRegistration();
        });
        if (button) {
            panelButtons.insert(panel, button);
        }
        panel->hide();
        addOverlay(panel);
        return panel;
    }

    void ensureBrushPanel()
    {
        if (brushPanel || !mainWindow) {
            return;
        }

        brushPanel = createPanel(i18n("Brushes"), nullptr);
        brushContent = new KisIOSTouchBrushPanel(viewManager, brushPanel);
        brushPanel->contentLayout()->addWidget(brushContent);
        connect(brushContent, &KisIOSTouchBrushPanel::presetChosen, this, [this](const KoResourceSP &resource) {
            selectPreset(resource);
        });
        connect(brushContent, &KisIOSTouchBrushPanel::editorRequested, this, [this] {
            hideEveryPanel();
            triggerAction(QStringLiteral("show_brush_editor"));
        });
    }

    void ensureCommandPanel()
    {
        if (!commandPanel) {
            commandPanel = createPanel(i18n("All Commands"), commandButton);
            commandList = new KisIOSTouchCommandList(i18n("Search commands"), i18n("Nothing found"), commandPanel);
            KisKineticScroller::createPreconfiguredScroller(commandList->view());
            commandPanel->contentLayout()->addWidget(commandList);
            connect(commandList, &KisIOSTouchCommandList::commandChosen, this, [this] {
                hidePanels();
            });

            interfaceMenu = new QMenu(i18n("Touch Interface"));
            QAction *leftHandedAction = interfaceMenu->addAction(i18n("Left-Handed Layout"));
            leftHandedAction->setCheckable(true);
            leftHandedAction->setChecked(leftHanded());
            connect(leftHandedAction, &QAction::toggled, this, [this](bool checked) {
                KisConfig(false).writeEntry(LeftHandedKey, checked);
                scheduleLayout();
            });
            if (quickMenuAction) {
                interfaceMenu->addAction(quickMenuAction);
            }
            QAction *pencilAction = interfaceMenu->addAction(i18n("Apple Pencil Gestures"));
            connect(pencilAction, &QAction::triggered, this, [this] {
                ensurePencilPanel();
                togglePanel(pencilPanel);
            });
        }

        // The menus change with the document, so the list is read every time.
        QList<QAction *> menus {interfaceMenu->menuAction()};
        if (const KisMainWindow *krita = viewManager->mainWindow()) {
            for (QAction *action : krita->menuBar()->actions()) {
                // Its commands arrange several windows, which a tablet does not have.
                if (action->objectName() != QLatin1String("window")) {
                    menus.append(action);
                }
            }
        }
        commandList->setMenus(menus);
    }

    /// What a squeeze and a double tap of the Apple Pencil do.
    void ensurePencilPanel()
    {
        if (pencilPanel) {
            return;
        }

        pencilPanel = createPanel(QStringLiteral("Apple Pencil"), nullptr);
        const QStringList names {i18nc("Action of a pen gesture", "As set in iPadOS"),
                                 i18nc("Action of a pen gesture", "Quick menu with brushes and colors"),
                                 i18nc("Action of a pen gesture", "Eraser on and off"),
                                 i18nc("Action of a pen gesture", "Previous brush"),
                                 i18nc("Action of a pen gesture", "Undo"),
                                 i18nc("Action of a pen gesture", "Eyedropper on and off"),
                                 i18nc("Action of a pen gesture", "Nothing")};
        const QStringList ids {QStringLiteral("system"),
                               QStringLiteral("quick-menu"),
                               QStringLiteral("eraser"),
                               QStringLiteral("previous-brush"),
                               QStringLiteral("undo"),
                               QStringLiteral("eyedropper"),
                               QStringLiteral("nothing")};
        const auto addGesture = [&](const QString &name, const QString &key) {
            auto *row = new ChoiceRow(name, names, pencilPanel);
            row->setCurrentIndex(int(ids.indexOf(KisConfig(true).readEntry<QString>(key, ids.constFirst()))));
            connect(row, &ChoiceRow::activated, this, [key, ids](int index) {
                KisConfig(false).writeEntry<QString>(key, ids.value(index));
            });
            pencilPanel->contentLayout()->addWidget(row);
        };
        addGesture(i18nc("Pen gesture", "Squeeze (Pencil Pro)"), PencilSqueezeKey);
        addGesture(i18nc("Pen gesture", "Double tap"), PencilDoubleTapKey);
        pencilPanel->contentLayout()->addWidget(
            createCaption(i18n("The brush panel has the settings of pressure, tilt and barrel roll."), pencilPanel));
        pencilPanel->contentLayout()->addStretch(1);
    }

    void ensureToolPanel()
    {
        if (toolPanel) {
            return;
        }

        toolPanel = createPanel(i18n("Tool Options"), nullptr);
        toolVariants = new ChipBar(toolPanel);
        KisKineticScroller::createPreconfiguredScroller(toolVariants);
        toolPanel->contentLayout()->addWidget(toolVariants);
        connect(toolVariants, &ChipBar::activated, this, [this](int index) {
            const int group = activeToolGroup();
            if (group >= 0 && index < toolGroups.at(group).toolIds.size()) {
                KoToolManager::instance()->switchToolRequested(toolGroups.at(group).toolIds.at(index));
            }
        });
        toolPages = new QStackedWidget(toolPanel);
        toolPanel->contentLayout()->addWidget(toolPages, 1);
        toolOptions = new KisIOSTouchToolOptions(toolPages);
        toolPages->addWidget(toolOptions);
        connect(toolOptions, &KisIOSTouchToolOptions::contentChanged, this, [this] { scheduleLayout(); });
        connect(toolOptions, &KisIOSTouchToolOptions::completeOptionsRequested, this, [this] {
            showCompleteToolOptions();
        });
    }

    /// Shows the large controls of the active tool.
    void showToolOptions()
    {
        KoCanvasBase *canvas = viewManager->canvasBase();
        const QString id = KoToolManager::instance()->activeToolId();
        if (!toolPages || !canvas) {
            return;
        }
        if (id == TextToolId) {
            if (!textPanel) {
                textPanel = new KisIOSTouchTextPanel(viewManager->canvasResourceProvider(), toolPages);
                toolPages->addWidget(textPanel);
                connect(textPanel, &KisIOSTouchTextPanel::contentChanged, this, [this] { scheduleLayout(); });
                connect(textPanel, &KisIOSTouchTextPanel::toolOptionsRequested, this, [this] {
                    showCompleteToolOptions();
                });
                connect(textPanel, &KisIOSTouchTextPanel::everyPropertyRequested, this, [this] {
                    if (!textPropertiesPage) {
                        textPropertiesPage = createCompletePage(QStringLiteral("iostouchui-text"), QStringLiteral("TextProperties"));
                    }
                    toolPages->setCurrentWidget(textPropertiesPage);
                    scheduleLayout();
                });
            }
            textPanel->showProperties();
            toolPages->setCurrentWidget(textPanel);
        } else {
            KoToolBase *tool = KoToolManager::instance()->toolById(canvas, id);
            toolOptions->setOptionWidgets(tool ? tool->optionWidgets() : QList<QPointer<QWidget>>());
            toolPages->setCurrentWidget(toolOptions);
        }
        scheduleLayout();
    }

    /// Shows the options of the tool as the usual interface does.
    void showCompleteToolOptions()
    {
        if (!completeToolPage) {
            completeToolPage = createCompletePage(QStringLiteral("iostouchui-tool"), QStringLiteral("sharedtooldocker"));
        }
        toolPages->setCurrentWidget(completeToolPage);
        scheduleLayout();
    }

    QWidget *createCompletePage(const QString &configId, const QString &dockerId)
    {
        auto *page = new QWidget(toolPages);
        auto *layout = new QVBoxLayout(page);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(8);
        auto *back = new WideButton(i18n("Back to the Main Options"), page);
        connect(back, &QAbstractButton::clicked, this, [this] {
            showToolOptions();
        });
        layout->addWidget(back);
        layout->addWidget(createDockerHost(configId, dockerId), 1);
        toolPages->addWidget(page);
        return page;
    }

    /// The height that shows every control without an empty place below them.
    int toolPanelHeight() const
    {
        if (!toolPanel || !toolPages->currentWidget()) {
            return ToolPanelHeight;
        }
        if (toolPages->currentWidget() != toolOptions && toolPages->currentWidget() != textPanel) {
            return ToolPanelHeight;
        }
        const QMargins margins = toolPanel->contentLayout()->contentsMargins();
        int around = toolPanel->layout()->contentsMargins().top() + toolPanel->layout()->itemAt(0)->sizeHint().height()
            + margins.top() + margins.bottom();
        if (!toolVariants->isHidden()) {
            around += toolVariants->sizeHint().height() + toolPanel->contentLayout()->spacing();
        }
        return qBound(MinimumPanelHeight, around + toolPages->currentWidget()->heightForWidth(ToolPanelWidth - 24), ToolPanelHeight);
    }

    static QString toolName(const QString &id)
    {
        // Short names fit on the panel side by side.
        static const QHash<QString, KLocalizedString> Names {
            {QStringLiteral("KisToolSelectOutline"), ki18nc("Short name of a tool", "Lasso")},
            {QStringLiteral("KisToolSelectRectangular"), ki18nc("Short name of a tool", "Rectangle")},
            {QStringLiteral("KisToolSelectElliptical"), ki18nc("Short name of a tool", "Ellipse")},
            {QStringLiteral("KisToolSelectPolygonal"), ki18nc("Short name of a tool", "Polygon")},
            {QStringLiteral("KisToolSelectContiguous"), ki18nc("Short name of a tool", "Wand")},
            {QStringLiteral("KisToolSelectSimilar"), ki18nc("Short name of a tool", "By Color")},
            {QStringLiteral("KisToolSelectMagnetic"), ki18nc("Short name of a tool", "Magnetic")},
            {QStringLiteral("KisToolTransform"), ki18nc("Short name of a tool", "Transform")},
            {QStringLiteral("KritaTransform/KisToolMove"), ki18nc("Short name of a tool", "Move")},
            {QStringLiteral("KisToolCrop"), ki18nc("Short name of a tool", "Crop")},
            {QStringLiteral("KritaFill/KisToolFill"), ki18nc("Short name of a tool", "Fill")},
            {QStringLiteral("KritaFill/KisToolGradient"), ki18nc("Short name of a tool", "Gradient")},
            {QStringLiteral("KisToolEncloseAndFill"), ki18nc("Short name of a tool", "Enclose")},
            {QStringLiteral("KritaShape/KisToolLine"), ki18nc("Short name of a tool", "Line")},
            {QStringLiteral("KritaShape/KisToolRectangle"), ki18nc("Short name of a tool", "Rectangle")},
            {QStringLiteral("KritaShape/KisToolEllipse"), ki18nc("Short name of a tool", "Ellipse")},
            {QStringLiteral("KisToolPolygon"), ki18nc("Short name of a tool", "Polygon")},
            {QStringLiteral("KisToolPolyline"), ki18nc("Short name of a tool", "Polyline")},
            {QStringLiteral("KisToolPath"), ki18nc("Short name of a tool", "Curve")},
            {QStringLiteral("KisAssistantTool"), ki18nc("Short name of a tool", "Assistants")},
            {QStringLiteral("KritaShape/KisToolMeasure"), ki18nc("Short name of a tool", "Measure")}};
        const auto name = Names.constFind(id);
        if (name != Names.constEnd()) {
            return name->toString();
        }
        // Some tool tips continue with a description on the next lines.
        return KoToolRegistry::instance()->value(id)->toolTip().section(QLatin1Char('\n'), 0, 0);
    }

    void updateToolVariants(int index)
    {
        const ToolGroup &group = toolGroups.at(index);
        QStringList names;
        for (const QString &id : group.toolIds) {
            names.append(toolName(id));
        }
        toolVariants->setChips(names);
        toolVariants->setCurrentIndex(group.toolIds.indexOf(KoToolManager::instance()->activeToolId()));
        toolVariants->setVisible(names.size() > 1);
    }

    /// Shows a single docker without the controls that choose another one.
    QWidget *createDockerHost(const QString &configId, const QString &dockerId)
    {
        {
            KisConfig cfg(false);
            cfg.writeList(configId + QStringLiteral("/dockerList"), QList<QString> {dockerId});
            cfg.writeEntry(configId + QStringLiteral("/currentDocker"), dockerId);
        }
        auto *host = new KisDockerHud(i18n("Touch UI"), configId);
        host->setAutoFillBackground(false);
        host->layout()->setContentsMargins(0, 0, 0, 0);
        const QList<QWidget *> children = host->findChildren<QWidget *>(Qt::FindDirectChildrenOnly);
        for (QWidget *child : children) {
            if (qobject_cast<QComboBox *>(child) || qobject_cast<QToolButton *>(child)
                || child->inherits("KSeparator")) {
                child->hide();
            }
        }
        return host;
    }

    KisIOSTouchColorState *ensureColorState()
    {
        if (!colorState) {
            colorState = new KisIOSTouchColorState(viewManager, this);
        }
        return colorState;
    }

    void ensureColorPanel()
    {
        if (colorPanel || !mainWindow) {
            return;
        }

        colorPanel = createPanel(i18nc("Title of the color panel", "Color"), colorButton);
        auto *content = new KisIOSTouchColorPanel(viewManager, ensureColorState(), colorPanel);
        colorPanel->contentLayout()->addWidget(content);
        connect(content, &KisIOSTouchColorPanel::selectorRequested, this, [this] {
            toggleSelectorPanel();
        });
    }

    /// The color selector of Krita, with palettes and hexadecimal values.
    void ensureSelectorPanel()
    {
        if (selectorPanel || !mainWindow || !viewManager) {
            return;
        }

        KisCanvasResourceProvider *provider = viewManager->canvasResourceProvider();
        if (!provider) {
            return;
        }

        KisDlgInternalColorSelector::Config config;
        config.modal = false;
        selectorPanel = new KisDlgInternalColorSelector(mainWindow,
                                                        provider->fgColor(),
                                                        config,
                                                        i18n("Foreground Color"),
                                                        colorPanelDisplayRenderer());
        selectorPanel->setObjectName(QStringLiteral("KisIOSTouchColorPanel"));
        selectorPanel->setWindowFlags(Qt::Widget);
        selectorPanel->setAttribute(Qt::WA_StyledBackground, true);
        selectorPanel->setStyleSheet(ColorPanelStyle);

        connect(selectorPanel,
                &KisDlgInternalColorSelector::signalForegroundColorChosen,
                provider,
                &KisCanvasResourceProvider::slotSetFGColor);
        connect(selectorPanel, &QDialog::finished, this, [this] {
            setOverlayVisible(selectorPanel, false);
            updatePopupRegistration();
            syncPanelButtons();
        });
        panelButtons.insert(selectorPanel, colorButton);
        selectorPanel->hide();
        addOverlay(selectorPanel);
    }

    const KoColorDisplayRendererInterface *colorPanelDisplayRenderer() const
    {
        return viewManager && viewManager->canvasBase()
            ? viewManager->canvasBase()->displayRendererInterface()
            : KoDumbColorDisplayRenderer::instance();
    }

    void updateColorPanelDisplayRenderer()
    {
        if (selectorPanel) {
            selectorPanel->setDisplayRenderer(colorPanelDisplayRenderer());
        }
    }

    void ensureLayerPanel()
    {
        if (layerPanel || !mainWindow) {
            return;
        }

        layerPanel = createPanel(i18n("Layers"), layerButton);
        auto *content = new KisIOSTouchLayerPanel(viewManager, layerPanel);
        layerPanel->contentLayout()->addWidget(content);
        auto *addLayerButton = new IconButton(Glyph::Add, i18n("New Layer"), layerPanel);
        connect(addLayerButton, &QAbstractButton::clicked, content, &KisIOSTouchLayerPanel::addLayer);
        layerPanel->addHeaderButton(addLayerButton);
    }

    /// Only one panel is open at a time.
    void togglePanel(QWidget *panel)
    {
        if (!panel) {
            return;
        }

        const bool show = !panel->isVisible();
        hideEveryPanel();
        if (show) {
            refreshCanvasAndLayout();
            setOverlayVisible(panel, true);
            panel->raise();
            updatePopupRegistration();
            scheduleLayout();
        }
        syncPanelButtons();
    }

    void toggleColorPanel()
    {
        if (selectorPanel && selectorPanel->isVisible()) {
            hidePanels();
            return;
        }
        ensureColorPanel();
        togglePanel(colorPanel);
    }

    void toggleSelectorPanel()
    {
        ensureSelectorPanel();
        if (!selectorPanel) {
            return;
        }

        if (!selectorPanel->isVisible()) {
            const KoColor color = viewManager->canvasResourceProvider()->fgColor();
            selectorPanel->slotColorUpdated(color);
            selectorPanel->setPreviousColor(color);
            updateColorPanelDisplayRenderer();
        }
        togglePanel(selectorPanel);
    }

    void ensureQuickMenu()
    {
        if (quickMenu) {
            return;
        }

        quickMenu = new RadialMenu(i18n("Foreground Color"), mainWindow);
        KisIOSTouchColorState *state = ensureColorState();
        connect(quickMenu->wheel(), &ColorWheel::colorPicked, state, &KisIOSTouchColorState::setColor);
        connect(state, &KisIOSTouchColorState::changed, quickMenu, [this, state] {
            quickMenu->wheel()->setColor(state->color());
        });
        quickMenu->wheel()->setColor(state->color());
        connect(quickMenu, &RadialMenu::activated, this, [this](int index) {
            runQuickMenuItem(index);
        });

        favoriteTags = new KisTagModel(ResourceType::PaintOpPresets, this);
        favoriteBrushes = new KisTagFilterResourceProxyModel(ResourceType::PaintOpPresets, this);
        favoriteBrushes->sort(KisAbstractResourceModel::Name);
        quickMenu->hide();
        addOverlay(quickMenu);
    }

    /// The favorite brushes, and the commands that a hand with a pen needs most.
    void updateQuickMenu()
    {
        QList<RadialMenu::Item> items;
        quickMenuBrushes.clear();
        for (int row = 0; row < favoriteTags->rowCount(); ++row) {
            const KisTagSP tag = favoriteTags->tagForIndex(favoriteTags->index(row, 0));
            if (tag && tag->url() == FavoriteBrushesUrl) {
                favoriteBrushes->setTagFilter(tag);
                const KisPaintOpPresetSP current = viewManager->canvasResourceProvider()->currentPreset();
                for (int i = 0; i < favoriteBrushes->rowCount() && items.size() < QuickMenuBrushes; ++i) {
                    const QModelIndex index = favoriteBrushes->index(i, 0);
                    const KisPaintOpPresetSP preset =
                        favoriteBrushes->resourceForIndex(index).dynamicCast<KisPaintOpPreset>();
                    if (!preset || !preset->settings() || preset->settings()->eraserMode()
                        || preset->settings()->paintOpCompositeOp() == COMPOSITE_ERASE) {
                        // The menu has a button for the eraser.
                        continue;
                    }
                    const int id = index.data(Qt::UserRole + KisAbstractResourceModel::Id).toInt();
                    RadialMenu::Item item;
                    item.name = index.data(Qt::UserRole + KisAbstractResourceModel::Name).toString();
                    item.picture = KisResourceThumbnailCache::instance()->getImage(index,
                                                                                   QSize(128, 128),
                                                                                   Qt::KeepAspectRatio,
                                                                                   Qt::SmoothTransformation);
                    item.glyph = Glyph::Brush;
                    item.checked = brushIsActive() && current && current->resourceId() == id;
                    items.append(item);
                    quickMenuBrushes.append(id);
                }
                break;
            }
        }
        items.append({i18n("Undo"), QImage(), Glyph::Undo, false});
        items.append({i18n("Eraser"), QImage(), Glyph::Eraser, activeToolGroup() < 0 && isErasing()});
        items.append({i18nc("Tool that picks a color from the image", "Eyedropper"),
                      QImage(),
                      Glyph::Sampler,
                      KoToolManager::instance()->activeToolId() == SamplerToolId});
        quickMenu->setItems(items);
    }

    void runQuickMenuItem(int index)
    {
        if (index < quickMenuBrushes.size()) {
            const int id = quickMenuBrushes.at(index);
            hidePanels();
            selectPreset(favoriteBrushes->resourceForIndex(favoriteBrushes->indexForResourceId(id)));
            return;
        }

        switch (index - quickMenuBrushes.size()) {
        case 0:
            // The menu stays open, because a single step is rarely enough.
            triggerAction(QStringLiteral("edit_undo"));
            break;
        case 1:
            hidePanels();
            activateEraser();
            break;
        default:
            hidePanels();
            ensureStylusDevice();
            KoToolManager::instance()->switchToolRequested(SamplerToolId);
            showToolName(i18nc("Tool that picks a color from the image", "Eyedropper"));
        }
    }

    void toggleQuickMenu()
    {
        const QVariant position = quickMenuAction->property(QuickMenuPositionProperty);
        quickMenuAction->setProperty(QuickMenuPositionProperty, QVariant());
        const bool show = quickMenuAction->property(QuickMenuShownProperty).toBool()
            && !(quickMenu && quickMenu->isVisible());
        hidePanels();
        if (!show || !canvas) {
            return;
        }

        ensureQuickMenu();
        updateQuickMenu();
        const QSize extent = quickMenu->sizeHint();
        const QPoint center = position.isValid() ? mainWindow->mapFromGlobal(position.toPointF().toPoint())
                                                 : canvas->mapTo(mainWindow, canvas->rect().center());
        const QRect area(canvas->mapTo(mainWindow, QPoint(0, 0)), canvas->size());
        const QPoint corner = center - QPoint(extent.width() / 2, extent.height() / 2);
        setOverlayGeometry(quickMenu,
                           QRect(QPoint(qBound(area.left(), corner.x(), qMax(area.left(), area.right() + 1 - extent.width())),
                                        qBound(area.top(), corner.y(), qMax(area.top(), area.bottom() + 1 - extent.height()))),
                                 extent));
        setOverlayVisible(quickMenu, true);
        quickMenu->raise();
        updatePopupRegistration();
    }

    void setQuickMenuAvailable(bool available)
    {
        if (quickMenuAction) {
            quickMenuAction->setProperty(QuickMenuShownProperty, available);
        }
    }

    QList<QWidget *> panels() const
    {
        QList<QWidget *> result;
        for (QWidget *panel : {static_cast<QWidget *>(brushPanel.data()),
                               static_cast<QWidget *>(layerPanel.data()),
                               static_cast<QWidget *>(toolPanel.data()),
                               static_cast<QWidget *>(commandPanel.data()),
                               static_cast<QWidget *>(pencilPanel.data()),
                               static_cast<QWidget *>(colorPanel.data()),
                               static_cast<QWidget *>(selectorPanel.data()),
                               static_cast<QWidget *>(quickMenu.data())}) {
            if (panel) {
                result.append(panel);
            }
        }
        return result;
    }

    static bool isPinned(const QWidget *widget)
    {
        const auto *panel = qobject_cast<const Panel *>(widget);
        return panel && panel->isPinned();
    }

    /// Whether a panel is open that the next touch of the canvas closes.
    bool hasTemporaryPanel() const
    {
        const QList<QWidget *> candidates = panels();
        return std::any_of(candidates.begin(), candidates.end(), [](const QWidget *panel) {
            return panel->isVisible() && !isPinned(panel);
        });
    }

    void updatePopupRegistration()
    {
        if (!popupAdapter) {
            return;
        }
        if (hasTemporaryPanel()) {
            popupAdapter->registerWith(viewManager->inputManager());
        } else {
            popupAdapter->finish();
        }
    }

    /// Closes the panels that are not pinned.
    void hidePanels(bool finishPopup = true)
    {
        for (QWidget *panel : panels()) {
            if (!isPinned(panel)) {
                setOverlayVisible(panel, false);
            }
        }
        syncPanelButtons();
        if (finishPopup && popupAdapter) {
            popupAdapter->finish();
        }
    }

    void hideEveryPanel()
    {
        for (QWidget *panel : panels()) {
            setOverlayVisible(panel, false);
        }
        syncPanelButtons();
        if (popupAdapter) {
            popupAdapter->finish();
        }
    }

    void syncPanelButtons()
    {
        // Two panels can belong to the same button.
        QHash<IconButton *, bool> open;
        for (auto it = panelButtons.cbegin(); it != panelButtons.cend(); ++it) {
            if (it.value()) {
                open[it.value()] |= it.key()->isVisible();
            }
        }
        for (auto it = open.cbegin(); it != open.cend(); ++it) {
            it.key()->setChecked(it.value());
        }
    }

    void hideAllOverlays()
    {
        hideEveryPanel();
        setQuickMenuAvailable(false);
        clearAvailableViewport();
        hideBars();
        setOverlayVisible(restoreControls, false);
    }

    void hideBars()
    {
        setOverlayVisible(valueBubble, false);
        setOverlayVisible(sideBar, false);
        setOverlayVisible(documentBar, false);
        setOverlayVisible(toolBar, false);
        setOverlayVisible(drawBar, false);
    }

    void applyCanvasOnlyStartupMode()
    {
        if (!touchUiAction) {
            return;
        }

        KisConfig cfg(true);
        const QString startupMode = cfg.readEntry<QString>(CanvasOnlyStartupModeKey,
                                                           StartupShowControls);

        bool showControls = true;
        if (startupMode == StartupRememberLast) {
            showControls = cfg.readEntry<bool>(LastControlsVisibleKey, true);
        } else if (startupMode == StartupHideControls) {
            showControls = false;
        }

        QSignalBlocker blocker(touchUiAction);
        touchUiAction->setChecked(showControls);
        if (!showControls) {
            hideAllOverlays();
        }
    }

    void selectPreset(const KoResourceSP &resource)
    {
        if (!resource || !viewManager->paintOpBox()) {
            return;
        }

        ensureStylusDevice();
        leaveEraserMode();
        // A preset that the user picks is the brush, whatever its engine: many
        // wet brushes paint with the engine of the smudge tool.
        const KisPaintOpPresetSP preset = resource.dynamicCast<KisPaintOpPreset>();
        if (preset && preset->settings() && !preset->settings()->eraserMode()
            && preset->settings()->paintOpCompositeOp() != COMPOSITE_ERASE) {
            setLastBrush(preset);
        }
        KoToolManager::instance()->switchToolRequested(BrushToolId);
        viewManager->paintOpBox()->resourceSelected(resource);
    }

    void activateBrush()
    {
        ensureStylusDevice();
        leaveEraserMode();
        KoToolManager::instance()->switchToolRequested(BrushToolId);

        if (!isSmudge(viewManager->canvasResourceProvider()->currentPreset())) {
            return;
        }
        if (!lastBrushPreset) {
            setLastBrush(defaultBrush());
        }
        if (lastBrushPreset) {
            viewManager->paintOpBox()->resourceSelected(lastBrushPreset);
        }
    }

    void activateEraser()
    {
        ensureStylusDevice();
        if (activeToolGroup() >= 0) {
            KoToolManager::instance()->switchToolRequested(BrushToolId);
        }
        triggerAction(QStringLiteral("eraser_select_preset_action"));
        showToolName(i18n("Eraser"));
        syncToolButtons(viewManager->canvasResourceProvider()->currentPreset());
    }

    void activateSmudge()
    {
        ensureStylusDevice();
        leaveEraserMode();

        const KisPaintOpPresetSP current = viewManager->canvasResourceProvider()->currentPreset();
        if (current && !isSmudge(current)) {
            setLastBrush(current);
        }

        if (!smudgePreset) {
            smudgePreset = defaultSmudge();
        }

        if (!smudgePreset) {
            viewManager->showFloatingMessage(i18n("No Color Smudge preset is available"), QIcon(), 2500);
            ensureBrushPanel();
            togglePanel(brushPanel);
            return;
        }

        KoToolManager::instance()->switchToolRequested(BrushToolId);
        viewManager->paintOpBox()->resourceSelected(smudgePreset);
    }

    void leaveEraserMode()
    {
        if (eraserAction && eraserAction->isChecked() && eraserAction->isEnabled()) {
            triggerAction(QStringLiteral("brush_select_preset_action"));
        }
        if (eraseModeAction && eraseModeAction->isChecked()) {
            eraseModeAction->trigger();
        }
    }

    void ensureStylusDevice()
    {
        KoToolManager *toolManager = KoToolManager::instance();
        if (toolManager->currentInputDevice().isMouse()) {
            toolManager->switchInputDeviceRequested(KoInputDevice::stylus());
        }
    }

    void rememberPreset(const KisPaintOpPresetSP &preset)
    {
        if (!preset) {
            return;
        }

        if (isSmudge(preset)) {
            smudgePreset = preset;
        } else if (!eraserAction || !eraserAction->isChecked()) {
            setLastBrush(preset);
        }
    }

    void setLastBrush(const KisPaintOpPresetSP &preset)
    {
        if (!preset) {
            return;
        }
        if (isSamePreset(preset, smudgePreset)) {
            smudgePreset.clear();
        }
        if (!isSamePreset(preset, lastBrushPreset)) {
            KisConfig(false).writeEntry(LastBrushKey, preset->name());
        }
        lastBrushPreset = preset;
    }

    KisResourceModel *presetModel()
    {
        if (!resourceModel) {
            resourceModel = new KisResourceModel(ResourceType::PaintOpPresets, this);
        }
        return resourceModel;
    }

    /// Reads the names from the database and loads only the preset that fits.
    KisPaintOpPresetSP findPreset(const std::function<bool(const QString &)> &fits)
    {
        KisResourceModel *model = presetModel();
        for (int row = 0; row < model->rowCount(); ++row) {
            const QModelIndex index = model->index(row, 0);
            if (fits(index.data(Qt::UserRole + KisAbstractResourceModel::Name).toString())) {
                return model->resourceForIndex(index).dynamicCast<KisPaintOpPreset>();
            }
        }
        return KisPaintOpPresetSP();
    }

    KisPaintOpPresetSP defaultBrush()
    {
        const KisPaintOpPresetSP basic = findPreset([](const QString &name) {
            return name.contains(QLatin1String("Basic-5 Size"));
        });
        if (basic && !isSmudgeEngine(basic)) {
            return basic;
        }
        KisResourceModel *model = presetModel();
        for (int row = 0; row < model->rowCount(); ++row) {
            const KisPaintOpPresetSP candidate =
                model->resourceForIndex(model->index(row, 0)).dynamicCast<KisPaintOpPreset>();
            if (candidate && candidate->settings() && !isSmudgeEngine(candidate)
                && !candidate->settings()->eraserMode()
                && candidate->settings()->paintOpCompositeOp() != COMPOSITE_ERASE) {
                return candidate;
            }
        }
        return KisPaintOpPresetSP();
    }

    /// A preset that only moves the paint, or else any that can smudge.
    KisPaintOpPresetSP defaultSmudge()
    {
        KisPaintOpPresetSP fallback;
        KisResourceModel *model = presetModel();
        for (int row = 0; row < model->rowCount(); ++row) {
            const KisPaintOpPresetSP candidate =
                model->resourceForIndex(model->index(row, 0)).dynamicCast<KisPaintOpPreset>();
            if (!isSmudge(candidate) || !candidate->settings()) {
                continue;
            }
            if (!candidate->settings()->getBool(QStringLiteral("PressureColorRate"), true)) {
                return candidate;
            }
            if (!fallback) {
                fallback = candidate;
            }
        }
        return fallback;
    }

    bool isErasing() const
    {
        return (eraserAction && eraserAction->isChecked()) || (eraseModeAction && eraseModeAction->isChecked());
    }

    static bool isSamePreset(const KisPaintOpPresetSP &first, const KisPaintOpPresetSP &second)
    {
        return first && second && (first == second || (first->resourceId() >= 0 && first->resourceId() == second->resourceId()));
    }

    static bool isSmudgeEngine(const KisPaintOpPresetSP &preset)
    {
        return preset && preset->paintOp().id() == QStringLiteral("colorsmudge");
    }

    bool isSmudge(const KisPaintOpPresetSP &preset) const
    {
        return isSmudgeEngine(preset) && !isSamePreset(preset, lastBrushPreset);
    }

    bool brushIsActive() const
    {
        return activeToolGroup() < 0 && !isErasing()
            && !isSmudge(viewManager->canvasResourceProvider()->currentPreset());
    }

    void syncToolButtons(const KisPaintOpPresetSP &preset)
    {
        if (!brushButton || !smudgeButton || !eraserButton) {
            return;
        }

        const int activeGroup = activeToolGroup();
        for (int i = 0; i < toolGroups.size(); ++i) {
            ToolGroup &group = toolGroups[i];
            group.button->setChecked(i == activeGroup);
            if (i == activeGroup) {
                // The button returns to the variant that was used last.
                group.currentId = KoToolManager::instance()->activeToolId();
            }
        }
        if (moreToolsButton) {
            moreToolsButton->setChecked(activeGroup >= visibleToolGroups);
        }

        const bool painting = activeGroup < 0;
        const bool erasing = isErasing();
        const bool smudging = !erasing && isSmudge(preset);
        brushButton->setChecked(painting && !erasing && !smudging);
        smudgeButton->setChecked(painting && smudging);
        eraserButton->setChecked(painting && erasing);
    }

    qreal maximumBrushSize() const
    {
        return qMax<qreal>(1.0, KisImageConfig(true).maxBrushSize());
    }

    static QString sizeText(qreal size)
    {
        return i18nc("Brush size in pixels",
                     "%1 px",
                     size < 10.0 ? QString::number(size, 'f', 1) : QString::number(qRound(size)));
    }

    static QString opacityText(qreal opacity)
    {
        return i18nc("Brush opacity percentage", "%1%", qRound(opacity * 100.0));
    }

    void updateSizeSlider(qreal size)
    {
        if (sizeSlider) {
            sizeSlider->setPosition(Dynamics::sizeToPosition(size, maximumBrushSize()));
            // The unit does not fit below the narrow track.
            sizeSlider->setValueText(size < 10.0 ? QString::number(size, 'f', 1) : QString::number(qRound(size)));
            sizeSlider->setAccessibleDescription(sizeText(size));
        }
    }

    void updateOpacitySlider(qreal opacity)
    {
        if (opacitySlider) {
            opacitySlider->setPosition(opacity);
            opacitySlider->setValueText(opacityText(opacity));
        }
    }

    void updateColorButton(const KoColor &color)
    {
        if (colorButton) {
            colorButton->setWell(color.toQColor());
        }
    }

    void updateDocument()
    {
        KisDocument *document = viewManager ? viewManager->document() : nullptr;
        if (document != currentDocument) {
            QObject::disconnect(documentPathConnection);
            currentDocument = document;
            if (document) {
                documentPathConnection = connect(document, &KisDocument::sigPathChanged, this, [this] {
                    updateDocument();
                    scheduleLayout();
                });
            }
        }

        const QString fileName = document ? QFileInfo(document->path()).completeBaseName() : QString();
        titleButton->setLabel((fileName.isEmpty() ? i18nc("Name of a new document", "Untitled") : fileName) + QStringLiteral(" ▾"));
    }

    static bool leftHanded()
    {
        return KisConfig(true).readEntry<bool>(LeftHandedKey, false);
    }

    void scheduleLayout()
    {
        if (!applicationAllowsLayout()) {
            return;
        }

        if (layoutPending) {
            return;
        }

        layoutPending = true;
        const quint64 generation = layoutGeneration;
        QTimer::singleShot(0, this, [this, generation] {
            if (generation != layoutGeneration) {
                return;
            }

            layoutPending = false;
            if (!applicationAllowsLayout()) {
                return;
            }

            refreshCanvasAndLayout();
        });
    }

    void refreshCanvasAndLayout()
    {
        if (!applicationAllowsLayout()) {
            return;
        }

        QWidget *newCanvas = viewManager ? viewManager->canvas() : nullptr;
        if (newCanvas != canvas) {
            if (canvas) {
                clearAvailableViewport();
                canvas->removeEventFilter(this);
            }
            canvas = newCanvas;
            if (canvas) {
                canvas->installEventFilter(this);
                for (KisCanvasOverlay *overlay : std::as_const(overlays)) {
                    overlay->attach(canvas);
                }
            }

            QObject::disconnect(canvasEngineConnection);
            if (viewManager && viewManager->canvasBase()) {
                canvasEngineConnection = connect(viewManager->canvasBase(),
                                                 &KisCanvas2::sigCanvasEngineChanged,
                                                 this,
                                                 [this] {
                                                     scheduleLayout();
                                                 });
            }
        }

        QWindow *newWindow = mainWindow ? mainWindow->windowHandle() : nullptr;
        if (newWindow != window) {
            if (window) {
                window->removeEventFilter(this);
            }
            window = newWindow;
            if (window) {
                window->installEventFilter(this);
            }
        }

        // A picture that is opened from the gallery starts in this interface.
        // Leaving it for the full set of menus and dockers lasts until the
        // last picture is closed.
        const QWidget *view = viewManager->mainWindow()->activeView();
        const bool hasPicture = initialized && view && view->isVisible();
        if (hasPicture && !hadPicture && canvasOnlyAction && !canvasOnlyAction->isChecked()) {
            // The window is still arranging itself around the new view.
            QTimer::singleShot(0, this, [this] {
                if (canvasOnlyAction && viewManager && viewManager->mainWindow()->activeView()) {
                    canvasOnlyAction->setChecked(true);
                }
            });
        }
        hadPicture = hasPicture;

        const bool inCanvasOnly = canvasOnlyAction && canvasOnlyAction->isChecked();
        if (inCanvasOnly && !wasCanvasOnly) {
            applyCanvasOnlyStartupMode();
        } else if (!inCanvasOnly && wasCanvasOnly) {
            hideAllOverlays();
        }
        wasCanvasOnly = inCanvasOnly;

        const bool shouldShow = initialized && canvas && canvas->isVisible() && inCanvasOnly;
        if (!shouldShow) {
            hideAllOverlays();
            return;
        }

        QRect contentRect(canvas->mapTo(mainWindow, QPoint(0, 0)), canvas->size());
        if (window) {
            contentRect = contentRect.intersected(mainWindow->rect().marginsRemoved(window->safeAreaMargins()));
        }
        if (contentRect.width() <= 0 || contentRect.height() <= 0) {
            hideAllOverlays();
            return;
        }

        QRect inner = contentRect.adjusted(OverlayMargin, OverlayMargin, -OverlayMargin, -OverlayMargin);
        QRect topRow = inner;
        topRow.setLeft(topRow.left() + windowControlsInset());
        if (topRow.width() < CapsuleHeight || inner.height() < CapsuleHeight) {
            hideAllOverlays();
            return;
        }

        // The menu also works on a clean canvas.
        setQuickMenuAvailable(true);
        const bool controlsVisible = !touchUiAction || touchUiAction->isChecked();
        if (!controlsVisible) {
            if (!quickMenu || !quickMenu->isVisible()) {
                hideEveryPanel();
            }
            clearAvailableViewport();
            hideBars();
            setOverlayGeometry(restoreControls, QRect(topRow.topLeft(), QSize(CapsuleHeight, CapsuleHeight)));
            setOverlayVisible(restoreControls, true);
            restoreControls->raise();
            return;
        }

        setOverlayVisible(restoreControls, false);
        updateDocument();
        layoutTopRow(topRow);

        // A fitted image stays clear of the floating bars at the top.
        QRect availableViewport = contentRect;
        availableViewport.setTop(inner.top() + CapsuleHeight);
        const QRect localAvailableViewport(
            canvas->mapFrom(mainWindow, availableViewport.topLeft()),
            availableViewport.size());
        canvas->setProperty(
            KisQuickPinchTransform::availableViewportPropertyName(),
            QRectF(localAvailableViewport.intersected(canvas->rect())));

        inner.setTop(inner.top() + CapsuleHeight + BarSpacing);
        layoutSideBar(inner);
        layoutPanels(inner);
    }

    /// The width that the window controls of iPadOS take from the top row.
    int windowControlsInset() const
    {
#ifdef Q_OS_IOS
        if (window && window->screen()) {
            const QSize screenSize = window->screen()->size();
            const bool fillsScreen = window->width() >= screenSize.width() && window->height() >= screenSize.height();
            return fillsScreen ? 0 : WindowControlsWidth;
        }
#endif
        return 0;
    }

    /// The width of a bar that shows only this number of icon buttons.
    static int buttonRowWidth(int count)
    {
        return 2 * CapsulePadding + count * TouchTarget + qMax(0, count - 1);
    }

    void layoutTopRow(const QRect &row)
    {
        const int drawWidth = drawBar->sizeHint().width();
        const int groupCount = toolGroups.size();

        const auto toolWidth = [groupCount](int visible) {
            return buttonRowWidth(visible < groupCount ? visible + 1 : groupCount);
        };

        // The title gives way first. Then the last tools move to a menu.
        int titleWidth = MaximumTitleWidth;
        int visible = groupCount;
        int documentWidth = documentBarWidth(titleWidth);
        const auto fits = [&] {
            return documentWidth + toolWidth(visible) + drawWidth + 2 * BarSpacing <= row.width();
        };
        for (const int narrower : {110, 64, 0}) {
            if (fits()) {
                break;
            }
            titleWidth = narrower;
            documentWidth = documentBarWidth(titleWidth);
        }
        while (visible > 0 && !fits()) {
            --visible;
        }

        visibleToolGroups = visible;
        for (int i = 0; i < groupCount; ++i) {
            toolGroups.at(i).button->setVisible(i < visible);
        }
        moreToolsButton->setVisible(visible < groupCount);
        syncToolButtons(viewManager->canvasResourceProvider()->currentPreset());

        const QSize documentSize(documentWidth, CapsuleHeight);
        const QSize toolSize(toolWidth(visible), CapsuleHeight);
        const QSize drawSize(drawWidth, CapsuleHeight);
        const bool mirrored = leftHanded();
        const int leftWidth = mirrored ? drawWidth : documentWidth;
        const int rightWidth = mirrored ? documentWidth : drawWidth;

        const QPoint left = row.topLeft();
        const QPoint right(row.right() + 1 - rightWidth, row.top());
        setOverlayGeometry(documentBar, QRect(mirrored ? right : left, documentSize));
        setOverlayGeometry(drawBar, QRect(mirrored ? left : right, drawSize));

        const int freeLeft = row.left() + leftWidth;
        const int freeWidth = right.x() - freeLeft;
        toolBarGeometry = QRect(QPoint(freeLeft + (freeWidth - toolSize.width()) / 2, row.top()), toolSize);
        setOverlayGeometry(toolBar, toolBarGeometry);

        for (Capsule *bar : {documentBar.data(), toolBar.data(), drawBar.data()}) {
            setOverlayVisible(bar, true);
            bar->raise();
        }
    }

    /// Applies a width of the title and returns the width of the whole bar.
    int documentBarWidth(int titleWidth)
    {
        titleButton->setVisible(titleWidth > 0);
        if (titleWidth > 0) {
            titleButton->setMaximumLabelWidth(titleWidth);
        }
        return documentBar->sizeHint().width();
    }

    void layoutSideBar(const QRect &area)
    {
        const int width = sideBar->sizeHint().width();
        const int height = qMin(SideBarHeight, area.height());
        const int x = leftHanded() ? area.right() + 1 - width : area.left();
        sideBarGeometry = QRect(x, area.top() + (area.height() - height) / 2, width, height);
        setOverlayGeometry(sideBar, sideBarGeometry);
        const bool visible = height >= MinimumSideBarHeight;
        setOverlayVisible(sideBar, visible);
        if (visible) {
            sideBar->raise();
        }
    }

    void layoutPanels(const QRect &area)
    {
        if (area.height() < MinimumPanelHeight) {
            hideEveryPanel();
            return;
        }

        const bool mirrored = leftHanded();
        const auto place = [&](QWidget *panel, int width, int height, int left) {
            if (!panel) {
                return;
            }
            const QSize size(qMin(width, area.width()), qMin(height, area.height()));
            const int x = qBound(area.left(), left, area.right() + 1 - size.width());
            setOverlayGeometry(panel, QRect(QPoint(x, area.top()), size));
            if (panel->isVisible()) {
                panel->raise();
            }
        };

        // Each panel opens below the bar with its button.
        const int drawSide = mirrored ? area.left() : area.right() + 1 - PanelWidth;
        const int documentSide = mirrored ? area.right() + 1 - PanelWidth : area.left();
        place(brushPanel, PanelWidth, 720, drawSide);
        place(layerPanel, PanelWidth, 600, drawSide);
        place(commandPanel, PanelWidth, 720, documentSide);
        place(pencilPanel, PanelWidth, 260, documentSide);
        place(toolPanel, ToolPanelWidth, toolPanelHeight(), toolBarGeometry.center().x() - ToolPanelWidth / 2);
        place(colorPanel, PanelWidth, 640, drawSide);
        if (selectorPanel) {
            const QSize preferred = selectorPanel->sizeHint().expandedTo(QSize(360, 420));
            const int width = qMin(520, preferred.width());
            place(selectorPanel, width, qMin(650, preferred.height()), mirrored ? area.left() : area.right() + 1 - width);
        }
    }

    bool applicationAllowsLayout() const
    {
#ifdef Q_OS_IOS
        return QGuiApplication::applicationState() == Qt::ApplicationActive;
#else
        return true;
#endif
    }

    void clearAvailableViewport()
    {
        if (canvas) {
            canvas->setProperty(
                KisQuickPinchTransform::availableViewportPropertyName(),
                QVariant());
        }
    }

    void invalidatePendingLayout()
    {
        ++layoutGeneration;
        layoutPending = false;
    }

private:
    QPointer<KisViewManager> viewManager;
    QPointer<QWidget> mainWindow;
    QPointer<QWidget> canvas;
    QPointer<QWindow> window;
    QPointer<QAction> canvasOnlyAction;
    QPointer<QAction> touchUiAction;
    QPointer<QAction> quickMenuAction;
    QPointer<QAction> eraserAction;
    QPointer<QAction> eraseModeAction;
    QPointer<KisIOSTouchPopupAdapter> popupAdapter;

    /// Empty on iPadOS, see addOverlay().
    QHash<QWidget *, KisCanvasOverlay *> overlays;

    struct ToolGroup {
        QString name;
        QStringList toolIds;
        /// The tool that the button activates.
        QString currentId;
        QPointer<IconButton> button;
    };

    QPointer<Capsule> documentBar;
    QPointer<Capsule> toolBar;
    QPointer<Capsule> drawBar;
    QPointer<Capsule> sideBar;
    QPointer<Capsule> restoreControls;
    QPointer<ValueBubble> valueBubble;
    QRect toolBarGeometry;
    QRect sideBarGeometry;

    QPointer<Panel> brushPanel;
    QPointer<Panel> layerPanel;
    QPointer<Panel> toolPanel;
    QPointer<Panel> commandPanel;
    QPointer<Panel> pencilPanel;
    QPointer<Panel> colorPanel;
    QPointer<KisDlgInternalColorSelector> selectorPanel;
    QPointer<KisIOSTouchColorState> colorState;
    QPointer<RadialMenu> quickMenu;
    /// The resource ids of the first items of the quick menu.
    QList<int> quickMenuBrushes;
    KisTagModel *favoriteTags {nullptr};
    KisTagFilterResourceProxyModel *favoriteBrushes {nullptr};
    /// The buttons that are highlighted while their panel is open.
    QHash<QWidget *, QPointer<IconButton>> panelButtons;
    QPointer<KisIOSTouchBrushPanel> brushContent;
    QPointer<KisIOSTouchCommandList> commandList;
    QPointer<ChipBar> toolVariants;
    QPointer<QStackedWidget> toolPages;
    QPointer<KisIOSTouchToolOptions> toolOptions;
    QPointer<KisIOSTouchTextPanel> textPanel;
    QPointer<QWidget> completeToolPage;
    QPointer<QWidget> textPropertiesPage;
    QMenu *interfaceMenu {nullptr};

    QPointer<IconButton> galleryButton;
    QPointer<IconButton> titleButton;
    QPointer<IconButton> commandButton;
    QPointer<IconButton> hideControlsButton;
    QPointer<IconButton> moreToolsButton;
    QPointer<IconButton> brushButton;
    QPointer<IconButton> smudgeButton;
    QPointer<IconButton> eraserButton;
    QPointer<IconButton> layerButton;
    QPointer<IconButton> colorButton;
    QList<ToolGroup> toolGroups;
    int visibleToolGroups {0};
    bool toolHintShown {false};

    QPointer<TrackSlider> sizeSlider;
    QPointer<TrackSlider> opacitySlider;

    QPointer<KisDocument> currentDocument;
    QMetaObject::Connection documentPathConnection;

    QPointer<KisResourceModel> resourceModel;
    KisPaintOpPresetSP lastBrushPreset;
    KisPaintOpPresetSP smudgePreset;
    QMetaObject::Connection canvasEngineConnection;

    bool initialized {false};
    bool layoutPending {false};
    bool wasCanvasOnly {false};
    bool hadPicture {false};
    quint64 layoutGeneration {0};
};

KisIOSTouchUI::KisIOSTouchUI(QObject *parent, const QVariantList &args)
    : KisActionPlugin(parent)
    , d(std::make_unique<Private>(this,
                                  viewManager(),
                                  createAction(QStringLiteral("view_show_ios_touch_ui")),
                                  createAction(QStringLiteral("show_ios_quick_menu"))))
{
    Q_UNUSED(args)
}

KisIOSTouchUI::~KisIOSTouchUI() = default;

#include "iostouchui.moc"
