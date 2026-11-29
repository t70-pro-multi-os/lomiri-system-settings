add_subdirectory(plugin)

set(QML_SOURCES
    PageComponent.qml
)

add_custom_target(ethernet-holder
COMMAND echo This is just a dummy.
SOURCES ${QML_SOURCES})

install(FILES ethernet.settings DESTINATION ${PLUGIN_MANIFEST_DIR})
install(FILES ${QML_SOURCES} DESTINATION ${PLUGIN_QML_DIR}/ethernet)
