include_directories(${CMAKE_CURRENT_BINARY_DIR})

add_library(printing-plugin SHARED printing-plugin.h printing-plugin.cpp)

target_include_directories (printing-plugin
  PRIVATE
  ${GLIB_INCLUDE_DIRS}
)
target_link_libraries(printing-plugin
  Qt5::Core
  Qt5::Qml
  LomiriSystemSettings
  ${GLIB_LDFLAGS})

install(TARGETS printing-plugin DESTINATION ${PLUGIN_MODULE_DIR})
