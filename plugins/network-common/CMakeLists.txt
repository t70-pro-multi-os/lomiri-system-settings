# Lomiri.SystemSettings.Network: the settings of a network (Wi-Fi, Ethernet,
# mobile data, WireGuard) through NetworkManager's libnm, and Tailscale,
# shared by those pages. WireGuard keys: OpenSSL's X25519; archives: zlib;
# QR codes: zbar.
set(QML_SOURCES
    ButtonRow.qml
    ConnectionSettings.qml
    ConnectionSettingsPage.qml
    CopyRow.qml
    LogPage.qml
    MobileDataSettingsPage.qml
    TailscaleAboutPage.qml
    TailscaleAccountsPage.qml
    TailscaleDnsPage.qml
    TailscaleExitNodePage.qml
    TailscaleLoginPage.qml
    TailscalePage.qml
    TailscalePeerPage.qml
    TailscaleSubnetsPage.qml
    TailscaleTime.js
    WireGuardImportPage.qml
    WireGuardPage.qml
    WireGuardQrScanPage.qml
)

pkg_check_modules(ZLIB REQUIRED IMPORTED_TARGET GLOBAL zlib)
pkg_check_modules(ZBAR REQUIRED IMPORTED_TARGET zbar)

# The parsing of the tailscale CLI's output, also for the tests.
add_library(TailscaleParse STATIC tailscaleparse.cpp tailscaleparse.h)
set_target_properties(TailscaleParse PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(TailscaleParse Qt5::Core)

# The manual proxy in a profile's user data, also for the tests.
add_library(ProxyData STATIC proxydata.cpp proxydata.h)
set_target_properties(ProxyData PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(ProxyData Qt5::Core PkgConfig::LIBNM)

add_library(LomiriNetworkSettings MODULE
    logreader.cpp
    logreader.h
    networkclient.cpp
    networkclient.h
    networkconnection.cpp
    networkconnection.h
    networkmodels.cpp
    networkmodels.h
    plugin.cpp
    qrdecoder.cpp
    qrdecoder.h
    tailscale.cpp
    tailscale.h
    vpnpreferences.h
    wireguard.cpp
    wireguard.h
    ziparchive.cpp
    ziparchive.h
    ${QML_SOURCES}
)
target_link_libraries(LomiriNetworkSettings Qt5::Qml Qt5::Gui Qt5::Network TailscaleParse ProxyData
                      PkgConfig::LIBNM PkgConfig::LIBCRYPTO PkgConfig::ZLIB PkgConfig::ZBAR)
target_compile_definitions(LomiriNetworkSettings PRIVATE
    TAILSCALE_HELPER="${CMAKE_INSTALL_FULL_LIBEXECDIR}/lomiri-system-settings/tailscale-set-operator"
    WIREGUARD_STATUS_HELPER="${CMAKE_INSTALL_FULL_LIBEXECDIR}/lomiri-system-settings/wireguard-peer-status")

set(PLUG_DIR ${PLUGIN_PRIVATE_MODULE_DIR}/Lomiri/SystemSettings/Network)
install(TARGETS LomiriNetworkSettings DESTINATION ${PLUG_DIR})
install(FILES qmldir ${QML_SOURCES} DESTINATION ${PLUG_DIR})
