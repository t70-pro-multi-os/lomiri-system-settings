add_library(fakesystemimagedbus STATIC
    fakesystemimagedbus.cpp
    fakesystemimagedbus.h
)
target_include_directories(fakesystemimagedbus PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${QTDBUSMOCK_INCLUDE_DIRS}
    ${QTDBUSTEST_INCLUDE_DIRS}
)
target_link_libraries(fakesystemimagedbus PUBLIC
    Qt::Core Qt::DBus
    ${QTDBUSMOCK_LIBRARIES}
    ${QTDBUSTEST_LIBRARIES}
)
target_compile_definitions(fakesystemimagedbus PRIVATE
    SYSTEM_IMAGE_DBUS_TEMPLATE="${CMAKE_SOURCE_DIR}/tests/autopilot/lomiri_system_settings/tests/systemimage.py")
