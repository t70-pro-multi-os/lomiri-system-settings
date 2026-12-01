add_subdirectory(plugin)

set(QML_SOURCES PageComponent.qml)
# The helper pkexec runs to change journald's reading of the kernel log.
set(KERNEL_MESSAGES_HELPER ${PLUGIN_MODULE_DIR}/kernel-messages-helper)

add_library(LomiriDeveloperPanel MODULE plugin.h plugin.cpp developeroptions.h developeroptions.cpp
${QML_SOURCES})
target_compile_definitions(LomiriDeveloperPanel PRIVATE KERNEL_MESSAGES_HELPER="${KERNEL_MESSAGES_HELPER}")
target_link_libraries(LomiriDeveloperPanel Qt5::Qml Qt5::Quick)

set(PLUG_DIR ${PLUGIN_PRIVATE_MODULE_DIR}/Lomiri/SystemSettings/Developer)
install(TARGETS LomiriDeveloperPanel DESTINATION ${PLUG_DIR})
install(FILES qmldir DESTINATION ${PLUG_DIR})
install(FILES ${QML_SOURCES} DESTINATION ${PLUGIN_QML_DIR}/developer)
install(FILES developer.settings DESTINATION ${PLUGIN_MANIFEST_DIR})
install(PROGRAMS kernel-messages-helper DESTINATION ${PLUGIN_MODULE_DIR})

configure_file(com.lomiri.system-settings.kernel-messages.policy.in
    com.lomiri.system-settings.kernel-messages.policy @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/com.lomiri.system-settings.kernel-messages.policy
    DESTINATION ${CMAKE_INSTALL_DATADIR}/polkit-1/actions)
install(FILES com.lomiri.system-settings.developer.rules
    DESTINATION ${CMAKE_INSTALL_DATADIR}/polkit-1/rules.d)

# At start: the setting an earlier version kept under another name moves to
# the current drop-in's file.
configure_file(lomiri-system-settings-kernel-messages-migrate.service.in
    lomiri-system-settings-kernel-messages-migrate.service @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/lomiri-system-settings-kernel-messages-migrate.service
    DESTINATION ${CMAKE_INSTALL_PREFIX}/lib/systemd/system)
