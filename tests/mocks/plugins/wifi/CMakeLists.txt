add_library(fakenetworkmanager STATIC
    fakenetworkmanager.cpp
    fakenetworkmanager.h
)
target_include_directories(fakenetworkmanager PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${QTDBUSMOCK_INCLUDE_DIRS}
    ${QTDBUSTEST_INCLUDE_DIRS}
)
target_link_libraries(fakenetworkmanager PUBLIC
    Qt::Core Qt::DBus
    ${QTDBUSMOCK_LIBRARIES}
    ${QTDBUSTEST_LIBRARIES}
)
target_compile_definitions(fakenetworkmanager PRIVATE
    NETWORK_MANAGER_TEMPLATE="${CMAKE_SOURCE_DIR}/tests/autopilot/lomiri_system_settings/tests/networkmanager.py")
