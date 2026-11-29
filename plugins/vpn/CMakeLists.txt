set(QML_SOURCES
    PageComponent.qml
)

install(FILES vpn.settings DESTINATION ${PLUGIN_MANIFEST_DIR})
install(FILES ${QML_SOURCES} DESTINATION ${PLUGIN_QML_DIR}/vpn)

# Tailscale: pkexec makes the user tailscaled's operator, once.
set(TAILSCALE_HELPER "${CMAKE_INSTALL_FULL_LIBEXECDIR}/lomiri-system-settings/tailscale-set-operator")
install(PROGRAMS tailscale-set-operator DESTINATION "${CMAKE_INSTALL_LIBEXECDIR}/lomiri-system-settings")
configure_file(com.lomiri.system-settings.tailscale.policy.in
               ${CMAKE_CURRENT_BINARY_DIR}/com.lomiri.system-settings.tailscale.policy @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/com.lomiri.system-settings.tailscale.policy
        DESTINATION "${CMAKE_INSTALL_DATADIR}/polkit-1/actions")
install(FILES com.lomiri.system-settings.tailscale.rules
        DESTINATION "${CMAKE_INSTALL_DATADIR}/polkit-1/rules.d")

# WireGuard: pkexec reads a tunnel's per-peer handshakes and traffic
# (`wg show <iface> dump`, which needs root), keys left out.
set(WIREGUARD_STATUS_HELPER "${CMAKE_INSTALL_FULL_LIBEXECDIR}/lomiri-system-settings/wireguard-peer-status")
install(PROGRAMS wireguard-peer-status DESTINATION "${CMAKE_INSTALL_LIBEXECDIR}/lomiri-system-settings")
configure_file(com.lomiri.system-settings.wireguard.policy.in
               ${CMAKE_CURRENT_BINARY_DIR}/com.lomiri.system-settings.wireguard.policy @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/com.lomiri.system-settings.wireguard.policy
        DESTINATION "${CMAKE_INSTALL_DATADIR}/polkit-1/actions")
install(FILES com.lomiri.system-settings.wireguard.rules
        DESTINATION "${CMAKE_INSTALL_DATADIR}/polkit-1/rules.d")

# Tailscale for the user: Taildrop's receiver (turned on from the Tailscale
# page) and the key expiry reminder (daily, on for everyone; quiet without
# Tailscale).
install(PROGRAMS tailscale-taildrop-receive tailscale-key-expiry
        DESTINATION "${CMAKE_INSTALL_LIBEXECDIR}/lomiri-system-settings")
configure_file(lomiri-system-settings-taildrop.service.in
               ${CMAKE_CURRENT_BINARY_DIR}/lomiri-system-settings-taildrop.service @ONLY)
configure_file(lomiri-system-settings-tailscale-key-expiry.service.in
               ${CMAKE_CURRENT_BINARY_DIR}/lomiri-system-settings-tailscale-key-expiry.service @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/lomiri-system-settings-taildrop.service
              ${CMAKE_CURRENT_BINARY_DIR}/lomiri-system-settings-tailscale-key-expiry.service
              lomiri-system-settings-tailscale-key-expiry.timer
        DESTINATION "${CMAKE_INSTALL_PREFIX}/lib/systemd/user")
