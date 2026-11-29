set(QML_SOURCES
    ChooseApp.qml
    PageComponent.qml
)

add_library(LomiriDefaultAppsPanel MODULE
    defaultapps.cpp
    defaultapps.h
    plugin.cpp
    plugin.h
    ${QML_SOURCES}
)

target_link_libraries(LomiriDefaultAppsPanel Qt5::Qml Qt5::Quick Qt5::DBus)

set(PLUG_DIR ${PLUGIN_PRIVATE_MODULE_DIR}/Lomiri/SystemSettings/DefaultApps)
install(TARGETS LomiriDefaultAppsPanel DESTINATION ${PLUG_DIR})
install(FILES qmldir DESTINATION ${PLUG_DIR})
install(FILES default-apps.settings DESTINATION ${PLUGIN_MANIFEST_DIR})
install(FILES ${QML_SOURCES} DESTINATION ${PLUGIN_QML_DIR}/default-apps)
