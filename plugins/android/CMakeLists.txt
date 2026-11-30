# Settings > Android: Waydroid's state and settings. The steps that need
# root go through pkexec waydroid-manager-helper (waydroid-packaging).
set(QML_SOURCES
    PageComponent.qml
    AppsPage.qml
)

add_definitions(-DQT_NO_KEYWORDS)
add_library(LomiriAndroidPanel MODULE
    plugin.cpp
    plugin.h
    waydroidmanager.cpp
    waydroidmanager.h
    ${QML_SOURCES}
)
target_link_libraries(LomiriAndroidPanel Qt5::Qml Qt5::Quick Qt5::Network)

set(PLUG_DIR ${PLUGIN_PRIVATE_MODULE_DIR}/Lomiri/SystemSettings/Android)
install(TARGETS LomiriAndroidPanel DESTINATION ${PLUG_DIR})
install(FILES qmldir DESTINATION ${PLUG_DIR})
install(FILES ${QML_SOURCES} DESTINATION ${PLUGIN_QML_DIR}/android)
install(FILES android.settings DESTINATION ${PLUGIN_MANIFEST_DIR})

