set(kritaiostouchui_SOURCES
    KisIOSTouchBrushDynamics.cpp
    KisIOSTouchBrushPanel.cpp
    KisIOSTouchCommandList.cpp
    KisIOSTouchControls.cpp
    iostouchui.cpp
    iostouchui.h
)

kis_add_library(kritaiostouchui MODULE ${kritaiostouchui_SOURCES})
target_link_libraries(kritaiostouchui PRIVATE kritaapplication kritainput kritainputui kritaapplicationui kritawidgets kritalibpaintop kritaresourceui Qt${QT_MAJOR_VERSION}::Svg)
install(TARGETS kritaiostouchui ${KRITA_PLUGIN_INSTALL_ARGS})
install(FILES iostouchui.action DESTINATION ${KDE_INSTALL_DATADIR}/krita/actions)
