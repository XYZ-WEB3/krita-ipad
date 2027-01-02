kis_add_test(
    KisIOSTouchControlsTest.cpp
    ../KisIOSTouchColorWheel.cpp
    ../KisIOSTouchCommandList.cpp
    ../KisIOSTouchControls.cpp
    TEST_NAME KisIOSTouchControlsTest
    LINK_LIBRARIES Qt${QT_MAJOR_VERSION}::Widgets Qt${QT_MAJOR_VERSION}::Svg Qt${QT_MAJOR_VERSION}::Test
)
target_include_directories(KisIOSTouchControlsTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)

kis_add_test(
    KisIOSTouchBrushDynamicsTest.cpp
    ../KisIOSTouchBrushDynamics.cpp
    TEST_NAME KisIOSTouchBrushDynamicsTest
    LINK_LIBRARIES kritaimage kritalibpaintop Qt${QT_MAJOR_VERSION}::Test
)
target_include_directories(KisIOSTouchBrushDynamicsTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)

kis_add_test(
    KisIOSTouchToolOptionsTest.cpp
    ../KisIOSTouchControls.cpp
    ../KisIOSTouchToolOptions.cpp
    TEST_NAME KisIOSTouchToolOptionsTest
    LINK_LIBRARIES kritaapplicationui kritatoolsui kritawidgets kritawidgetutils Qt${QT_MAJOR_VERSION}::Svg Qt${QT_MAJOR_VERSION}::Test
)
target_include_directories(KisIOSTouchToolOptionsTest PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/..
    ${CMAKE_SOURCE_DIR}/libs/ui
    ${CMAKE_BINARY_DIR}/libs/ui
)
