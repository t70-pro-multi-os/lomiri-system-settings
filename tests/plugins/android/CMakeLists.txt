include_directories(${CMAKE_CURRENT_BINARY_DIR} ${CMAKE_SOURCE_DIR}/plugins/android)
add_executable(tst-android
    tst_waydroidmanager.cpp
    ${CMAKE_SOURCE_DIR}/plugins/android/waydroidmanager.cpp
)
target_link_libraries(tst-android Qt5::Core Qt5::Network Qt5::Test)
add_test(NAME tst-android COMMAND tst-android)
set_tests_properties(tst-android PROPERTIES ENVIRONMENT "HOME=${CMAKE_CURRENT_BINARY_DIR};XDG_CONFIG_HOME=${CMAKE_CURRENT_BINARY_DIR}/config")
