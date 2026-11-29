include_directories(${CMAKE_CURRENT_BINARY_DIR})

add_library(developer-plugin SHARED developer-plugin.h developer-plugin.cpp)
target_link_libraries(developer-plugin Qt5::Core Qt5::Qml LomiriSystemSettings PkgConfig::QTGSETTINGS)
install(TARGETS developer-plugin DESTINATION ${PLUGIN_MODULE_DIR})
