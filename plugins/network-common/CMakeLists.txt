# Lomiri.SystemSettings.Network: the settings of a network (Wi-Fi, Ethernet,
# mobile data) through NetworkManager's libnm, shared by those pages.
set(QML_SOURCES
    ConnectionSettings.qml
    ConnectionSettingsPage.qml
    MobileDataSettingsPage.qml
)

add_library(LomiriNetworkSettings MODULE
    networkclient.cpp
    networkclient.h
    networkconnection.cpp
    networkconnection.h
    networkmodels.cpp
    networkmodels.h
    plugin.cpp
    ${QML_SOURCES}
)
target_link_libraries(LomiriNetworkSettings Qt5::Qml PkgConfig::LIBNM)

set(PLUG_DIR ${PLUGIN_PRIVATE_MODULE_DIR}/Lomiri/SystemSettings/Network)
install(TARGETS LomiriNetworkSettings DESTINATION ${PLUG_DIR})
install(FILES qmldir ${QML_SOURCES} DESTINATION ${PLUG_DIR})
