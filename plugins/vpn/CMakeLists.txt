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
