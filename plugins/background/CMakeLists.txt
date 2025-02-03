add_subdirectory(Components)
add_subdirectory(Theme)

set(QML_SOURCES
    MainPage.qml
    WallpaperGrid.qml
    Preview.qml
    utilities.js
)
add_library(LomiriBackgroundPanel MODULE
plugin.cpp background.cpp plugin.h background.h
${QML_SOURCES}) # So they show up in Qt designer.
target_include_directories (LomiriBackgroundPanel PUBLIC ${GIO_INCLUDE_DIRS})
target_link_libraries (LomiriBackgroundPanel ${GIO_LDFLAGS} Qt5::Qml Qt5::Quick Qt5::DBus LomiriSystemSettingsPrivate)

set(PLUG_DIR ${PLUGIN_PRIVATE_MODULE_DIR}/Lomiri/SystemSettings/Background)
install(TARGETS LomiriBackgroundPanel DESTINATION ${PLUG_DIR})
install(FILES qmldir DESTINATION ${PLUG_DIR})
install(FILES ${QML_SOURCES} DESTINATION ${PLUGIN_QML_DIR}/background)
install(FILES chevron-down.png chevron-up.png bullet.png
        DESTINATION ${PLUGIN_QML_DIR}/background)
install(FILES background.settings DESTINATION ${PLUGIN_MANIFEST_DIR})
