# QML tests that require graphical capabilities.
add_custom_target(qmluitests)

add_custom_target(qmltests)
add_dependencies(qmltests qmluitests)

add_subdirectory(mocks)

add_subdirectory(arguments)
add_subdirectory(plugin_manager)
add_subdirectory(systemimage)
add_subdirectory(plugins)
