kis_add_test(
    KisIOSPencilActionTest.cpp
    TEST_NAME KisIOSPencilActionTest
    LINK_LIBRARIES Qt${QT_MAJOR_VERSION}::Test
)

kis_add_test(
    KisStorageCleanupTest.cpp
    TEST_NAME KisStorageCleanupTest
    LINK_LIBRARIES Qt${QT_MAJOR_VERSION}::Test
)
