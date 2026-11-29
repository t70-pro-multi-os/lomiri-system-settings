add_library(ethernet-plugin SHARED ethernet-plugin.h ethernet-plugin.cpp)
target_link_libraries(ethernet-plugin Qt5::Core Qt5::Qml LomiriSystemSettings PkgConfig::LIBNM)
install(TARGETS ethernet-plugin DESTINATION ${PLUGIN_MODULE_DIR})
