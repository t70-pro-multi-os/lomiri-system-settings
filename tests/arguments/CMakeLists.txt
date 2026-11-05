add_executable(tst_arguments
    tst_arguments.cpp
    ${CMAKE_SOURCE_DIR}/src/utils.cpp
)
target_include_directories(tst_arguments PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${GLIB_INCLUDE_DIRS}
)
target_compile_definitions(tst_arguments PRIVATE PLUGIN_MANIFEST_DIR="${CMAKE_SOURCE_DIR}/src")
target_link_libraries(tst_arguments Qt::Core Qt::Test ${GLIB_LDFLAGS})
add_test(tst_arguments tst_arguments)
