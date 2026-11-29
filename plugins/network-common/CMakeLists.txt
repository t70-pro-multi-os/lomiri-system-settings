# Lomiri.SystemSettings.Network: the settings of a network (Wi-Fi, Ethernet,
# mobile data, WireGuard) through NetworkManager's libnm, and Tailscale,
# shared by those pages. WireGuard keys: OpenSSL's X25519.
set(QML_SOURCES
    ConnectionSettings.qml
    ConnectionSettingsPage.qml
    MobileDataSettingsPage.qml
    WireGuardImportPage.qml
    WireGuardPage.qml
)

add_library(LomiriNetworkSettings MODULE
    networkclient.cpp
    networkclient.h
    networkconnection.cpp
    networkconnection.h
    networkmodels.cpp
    networkmodels.h
    plugin.cpp
    tailscale.cpp
    tailscale.h
    wireguard.cpp
    wireguard.h
    ${QML_SOURCES}
)
target_link_libraries(LomiriNetworkSettings Qt5::Qml PkgConfig::LIBNM PkgConfig::LIBCRYPTO)
target_compile_definitions(LomiriNetworkSettings PRIVATE
    TAILSCALE_HELPER="${CMAKE_INSTALL_FULL_LIBEXECDIR}/lomiri-system-settings/tailscale-set-operator")

set(PLUG_DIR ${PLUGIN_PRIVATE_MODULE_DIR}/Lomiri/SystemSettings/Network)
install(TARGETS LomiriNetworkSettings DESTINATION ${PLUG_DIR})
install(FILES qmldir ${QML_SOURCES} DESTINATION ${PLUG_DIR})
