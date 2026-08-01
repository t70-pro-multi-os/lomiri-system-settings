add_executable(tst_systemimage
    tst_systemimage.cpp
)
add_test(tst_systemimage tst_systemimage)
target_link_libraries(tst_systemimage
    Qt::Core Qt::DBus Qt::Test
    LomiriSystemSettingsPrivate
    fakesystemimagedbus
)
