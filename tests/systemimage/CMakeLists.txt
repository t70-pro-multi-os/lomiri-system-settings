add_executable(tst_systemimage
    tst_systemimage.cpp
    ${CMAKE_SOURCE_DIR}/tests/mocks/system-image-dbus/fakesystemimagedbus.cpp
)
target_compile_definitions(tst_systemimage PRIVATE
    SYSTEM_IMAGE_DBUS_TEMPLATE="${CMAKE_SOURCE_DIR}/tests/autopilot/lomiri_system_settings/tests/systemimage.py")
add_test(tst_systemimage tst_systemimage)
target_link_libraries(tst_systemimage
    Qt::Core Qt::DBus Qt::Test
    LomiriSystemSettingsPrivate
    ${QTDBUSMOCK_LIBRARIES}
    ${QTDBUSTEST_LIBRARIES}
)
