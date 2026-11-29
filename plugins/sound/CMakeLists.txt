set(QML_SOURCES
    AppVolumes.qml
    PageComponent.qml
    SoundSelector.qml
)

pkg_check_modules(PULSE REQUIRED IMPORTED_TARGET libpulse libpulse-mainloop-glib)

add_library(LomiriSoundPanel MODULE plugin.h sound.h pulsesound.h plugin.cpp sound.cpp pulsesound.cpp
${QML_SOURCES})
target_link_libraries(LomiriSoundPanel LomiriSystemSettingsPrivate Qt5::Qml Qt5::Quick Qt5::DBus
    PkgConfig::PULSE PkgConfig::GLIB PkgConfig::GIO)

set(PLUG_DIR ${PLUGIN_PRIVATE_MODULE_DIR}/Lomiri/SystemSettings/Sound)
install(TARGETS LomiriSoundPanel DESTINATION ${PLUG_DIR})
install(FILES qmldir DESTINATION ${PLUG_DIR})
install(FILES ${QML_SOURCES} DESTINATION ${PLUGIN_QML_DIR}/sound)

install(FILES sound.settings DESTINATION ${PLUGIN_MANIFEST_DIR})
install(FILES utilities.js DESTINATION ${PLUGIN_QML_DIR}/sound)
