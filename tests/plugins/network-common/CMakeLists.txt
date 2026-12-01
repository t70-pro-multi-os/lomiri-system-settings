# The parsing of the tailscale CLI's output, against output captured from a
# device (identifiers replaced), and the WireGuard zip archives.
add_executable(tst-tailscaleparse
    tst_tailscaleparse.cpp
    ${CMAKE_SOURCE_DIR}/plugins/network-common/ziparchive.cpp
)
target_include_directories(tst-tailscaleparse PRIVATE ${CMAKE_SOURCE_DIR}/plugins/network-common)
target_compile_definitions(tst-tailscaleparse PRIVATE DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
target_link_libraries(tst-tailscaleparse TailscaleParse Qt5::Core Qt5::Test PkgConfig::ZLIB)
add_test(tst-tailscaleparse tst-tailscaleparse)

# The manual proxy in a profile's user data, and the keys an earlier version
# wrote under another namespace (libnm's profiles, no NetworkManager).
add_executable(tst-proxydata tst_proxydata.cpp)
target_include_directories(tst-proxydata PRIVATE ${CMAKE_SOURCE_DIR}/plugins/network-common)
target_link_libraries(tst-proxydata ProxyData Qt5::Core Qt5::Test PkgConfig::LIBNM)
add_test(tst-proxydata tst-proxydata)
