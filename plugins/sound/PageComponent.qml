/*
 * This file is part of system-settings
 *
 * Copyright (C) 2013-2016 Canonical Ltd.
 *
 * Contact: Sebastien Bacher <sebastien.bacher@canonical.com>
 *
 * This program is free software: you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 3, as published
 * by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranties of
 * MERCHANTABILITY, SATISFACTORY QUALITY, or FITNESS FOR A PARTICULAR
 * PURPOSE.  See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

import GSettings 1.1
import QtQuick 2.12
import Lomiri.Components 1.3
import SystemSettings 1.0
import SystemSettings.ListItems 1.0 as SettingsListItems
import Lomiri.SystemSettings.Sound 1.0
import Lomiri.Settings.Components 0.1 as LSC
import QMenuModel 1.0
import Lomiri.Connectivity 1.0

import "utilities.js" as Utilities

ItemPage {
    id: root

    objectName: "soundPage"

    title: i18n.tr("Sound")
    flickable: scrollWidget

    LomiriSoundPanel { id: backendInfo }

    // Where sound plays, the volume of each kind of sound and of each app
    // playing (PulseAudio).
    PulseSound { id: pulse }

    QDBusActionGroup {
        id: soundActionGroup
        busType: DBus.SessionBus
        busName: "org.ayatana.indicator.sound"
        objectPath: "/org/ayatana/indicator/sound"

        property variant silentMode: action("silent-mode")
        property variant highVolume: action("high-volume")

        Component.onCompleted: start()
    }

    function outputLabel(output) {
        switch (output.kind) {
        case "speaker": return i18n.tr("Speaker");
        case "headphones": return i18n.tr("Headphones");
        case "usb-headphones": return i18n.tr("USB headphones");
        case "usb-speaker": return i18n.tr("USB speaker");
        default: return output.description;
        }
    }

    // Android's volume streams; ringtones and notifications share one in
    // Ubuntu Touch (both play as "alert"), as on Android phones by default.
    readonly property var roleVolumes: [
        { role: "multimedia", label: i18n.tr("Media"), modem: false },
        { role: "phone", label: i18n.tr("Calls"), modem: true },
        { role: "alert", label: i18n.tr("Ringtone and notifications"), modem: false },
        { role: "alarm", label: i18n.tr("Alarms"), modem: false }
    ]

    GSettings {
        id: keyboardSettings

        schema.id: "com.lomiri.keyboard.maliit"
    }

    GSettings {
        id: soundSettings
        schema.id: "com.lomiri.touch.sound"
    }

    GSettings {
        id: calendarSettings
        schema.id: "org.ayatana.indicator.datetime"
    }

    Connections {
        id: networkingStatus
        target: NetworkingStatus
    }

    function openSoundSelector(properties, onSoundSelected) {
        var incubator = pageStack.addPageToNextColumn(
            root, Qt.resolvedUrl("SoundSelector.qml"), properties);
        if (incubator.status === Component.Ready) {
            incubator.object.soundSelected.connect(onSoundSelected);
        } else {
            incubator.onStatusChanged = function(status) {
                if (status === Component.Ready) {
                    incubator.object.soundSelected.connect(onSoundSelected)
                }
            }
        }
    }

    Flickable {
        id: scrollWidget
        anchors.fill: parent
        contentHeight: contentItem.childrenRect.height
        boundsBehavior: (contentHeight > root.height) ?
                            Flickable.DragAndOvershootBounds :
                            Flickable.StopAtBounds
        /* Set the direction to workaround https://bugreports.qt-project.org/browse/QTBUG-31905
           otherwise the UI might end up in a situation where scrolling doesn't work */
        flickableDirection: Flickable.VerticalFlick

        Column {
            anchors.left: parent.left
            anchors.right: parent.right

            SettingsListItems.Standard {
                text: i18n.tr("Silent Mode")

                Switch {
                    id: silentModeSwitch
                    objectName: "silentMode"
                    property bool serverChecked: soundActionGroup.silentMode.state

                    LSC.ServerPropertySynchroniser {
                        userTarget: silentModeSwitch
                        userProperty: "checked"
                        serverTarget: silentModeSwitch
                        serverProperty: "serverChecked"

                        onSyncTriggered: function(arg) { soundActionGroup.silentMode.activate(arg) }
                    }
                }
            }

            SettingsItemTitle {
                text: i18n.tr("Volume:")
            }

            Repeater {
                objectName: "roleVolumes"
                model: root.roleVolumes
                delegate: Column {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    visible: !modelData.modem || NetworkingStatus.modemAvailable
                    readonly property string role: modelData.role

                    SettingsListItems.Standard {
                        text: modelData.label
                        showDivider: false
                        highlightWhenPressed: false
                        Label {
                            text: roleSlider.value.toFixed(0) + " / " + pulse.steps
                        }
                    }
                    Item {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        height: roleSlider.height + units.gu(2)

                        Slider {
                            id: roleSlider
                            objectName: "roleSlider_" + role
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.margins: units.gu(2)
                            anchors.verticalCenter: parent.verticalCenter
                            minimumValue: 0
                            maximumValue: pulse.steps
                            live: false
                            property bool known: false
                            enabled: pulse.ready && known
                            function formatValue(v) { return v.toFixed(0) }
                            function sync() {
                                var step = pulse.roleVolume(role);
                                known = step >= 0;
                                if (known)
                                    value = step;
                            }
                            Component.onCompleted: sync()
                            Connections {
                                target: pulse
                                function onRoleVolumesChanged() { roleSlider.sync() }
                            }
                            onValueChanged: {
                                var step = Math.round(value);
                                if (enabled && step !== pulse.roleVolume(role))
                                    pulse.setRoleVolume(role, step);
                            }
                        }
                    }
                    SettingsListItems.ThinDivider {}
                }
            }

            SettingsListItems.Standard {
                id: highVolumeWarning
                visible: soundActionGroup.highVolume.state == true
                color: theme.palette.normal.negative
                text: i18n.tr("High volume can damage your hearing.")
            }

            SettingsListItems.Standard {
                visible: !pulse.ready
                text: i18n.tr("The sound server is not running.")
                highlightWhenPressed: false
            }

            SettingsItemTitle {
                text: i18n.tr("Play media to:")
            }

            Repeater {
                objectName: "outputs"
                model: pulse.outputs
                delegate: SettingsListItems.Standard {
                    objectName: "output_" + index
                    text: root.outputLabel(modelData)
                    onClicked: pulse.selectOutput(modelData.id)
                    Icon {
                        name: "tick"
                        width: units.gu(2)
                        height: width
                        visible: modelData.id === pulse.activeOutput
                    }
                }
            }

            SettingsListItems.Standard {
                visible: pulse.ready && pulse.outputs.length <= 1
                text: i18n.tr("Connect headphones, a USB audio device or a Bluetooth device to choose where media plays.")
                layout.title.maximumLineCount: 3
                layout.title.wrapMode: Text.WordWrap
                highlightWhenPressed: false
            }

            AppVolumes {
                pulse: pulse
            }

            Column  {
                anchors.left: parent.left
                anchors.right: parent.right
                visible: NetworkingStatus.modemAvailable


                SettingsItemTitle {
                    text: i18n.tr("Phone calls:")
                }

                SettingsListItems.SingleValueProgression {
                    id: ringtone
                    text: i18n.tr("Ringtone")
                    value: Utilities.buildDisplayName(backendInfo.incomingCallSound)
                    divider.visible: false

                    onClicked: {
                        var properties = {
                            title: i18n.tr("Ringtone"),
                            currentSound: backendInfo.incomingCallSound,
                            defaultSound: soundSettings.schema.defaultValue("incomingCallSound"),
                            systemSoundPaths: backendInfo.systemRingtonePaths,
                            customSoundPath: backendInfo.customRingtonePath
                        }
                        openSoundSelector(properties, function(soundFile) {
                            console.log('set Ringtone sound to', soundFile)
                            soundSettings.incomingCallSound = soundFile
                            backendInfo.incomingCallSound = soundFile
                        });
                    }
                }
                SettingsListItems.ThinDivider {}

                SettingsListItems.Standard {
                    CheckBox {
                        objectName: "callVibrate"
                        SlotsLayout.position: SlotsLayout.First
                        property bool serverChecked: backendInfo.incomingCallVibrate
                        onServerCheckedChanged: checked = serverChecked
                        Component.onCompleted: checked = serverChecked
                        onTriggered: backendInfo.incomingCallVibrate = checked
                    }
                    text: i18n.tr("Vibrate on ring")
                    divider.visible: false
                }
                SettingsListItems.ThinDivider {}

                SettingsListItems.Standard {
                    CheckBox {
                        objectName: "callVibrateSilentMode"
                        SlotsLayout.position: SlotsLayout.First
                        property bool serverChecked: backendInfo.incomingCallVibrateSilentMode
                        onServerCheckedChanged: checked = serverChecked
                        Component.onCompleted: checked = serverChecked
                        onTriggered: backendInfo.incomingCallVibrateSilentMode = checked
                    }
                    text: i18n.tr("Vibrate in Silent Mode")
                    divider.visible: false
                }
                SettingsListItems.ThinDivider {}

                SettingsListItems.Standard {
                    Switch {
                        objectName: "dialpadSounds"
                        property bool serverChecked: backendInfo.dialpadSoundsEnabled
                        onServerCheckedChanged: checked = serverChecked
                        Component.onCompleted: checked = serverChecked
                        onTriggered: backendInfo.dialpadSoundsEnabled = checked
                    }
                    text: i18n.tr("Dialpad tones")
                }
            }

            Column  {
                anchors.left: parent.left
                anchors.right: parent.right

                SettingsItemTitle {
                    text: i18n.tr("Messages:")
                }

                visible: !isSnap || showAllUI

                SettingsListItems.SingleValueProgression {
                    id: messageSound
                    text: i18n.tr("Message sound")
                    value:Utilities.buildDisplayName(
                              backendInfo.incomingMessageSound)
                    divider.visible: false

                    onClicked: {
                        var properties = {
                            title: i18n.tr("Message sound"),
                            currentSound: backendInfo.incomingMessageSound,
                            defaultSound: soundSettings.schema.defaultValue("incomingMessageSound"),
                            systemSoundPaths: backendInfo.systemNotificationPaths,
                            customSoundPath: backendInfo.customMessageSoundPath
                        }
                        openSoundSelector(properties, function(soundFile) {
                            console.log('set Message sound sound to', soundFile)
                            soundSettings.incomingMessageSound = soundFile
                            backendInfo.incomingMessageSound = soundFile
                        });
                    }
                }

                SettingsListItems.ThinDivider {}

                SettingsListItems.Standard {
                    CheckBox {
                        objectName: "messageVibrate"
                        SlotsLayout.position: SlotsLayout.First
                        property bool serverChecked: backendInfo.incomingMessageVibrate
                        onServerCheckedChanged: checked = serverChecked
                        Component.onCompleted: checked = serverChecked
                        onTriggered: backendInfo.incomingMessageVibrate = checked
                    }
                    text: i18n.tr("Vibrate with message sound")
                    divider.visible: false
                }
                SettingsListItems.ThinDivider {}

                SettingsListItems.Standard {
                    CheckBox {
                        objectName: "messageVibrateSilentMode"
                        SlotsLayout.position: SlotsLayout.First
                        property bool serverChecked: backendInfo.incomingMessageVibrateSilentMode
                        onServerCheckedChanged: checked = serverChecked
                        Component.onCompleted: checked = serverChecked
                        onTriggered: backendInfo.incomingMessageVibrateSilentMode = checked
                    }
                    text: i18n.tr("Vibrate in Silent Mode")
                }
            }

            SettingsItemTitle {
                text: i18n.tr("Calendar reminder sound:")
            }

            visible: !isSnap || showAllUI

            SettingsListItems.SingleValueProgression {
                id: calendarSound
                text: i18n.tr("Calendar sound")
                value:Utilities.buildDisplayName(
                          calendarSettings.calendarDefaultSound)
                divider.visible: false

                onClicked: {
                    var properties = {
                        title: i18n.tr("Calendar sound"),
                        currentSound: calendarSettings.calendarDefaultSound,
                        defaultSound: calendarSettings.schema.defaultValue("calendarDefaultSound"),
                        systemSoundPaths: backendInfo.systemRingtonePaths,
                        customSoundPath: backendInfo.customCalendarSoundPath
                    }
                    openSoundSelector(properties, function(soundFile) {
                        console.log('set Calendar sound sound to', soundFile)
                        calendarSettings.calendarDefaultSound = soundFile
                    });
                }
            }

            SettingsItemTitle {
                text: i18n.tr("Other sounds:")
            }

            SettingsListItems.Standard {
                text: i18n.tr("Keyboard sound")
                divider.visible: false

                Switch {
                    objectName: "keyboardSoundSwitch"
                    property bool serverChecked: keyboardSettings.keyPressFeedback
                    onServerCheckedChanged: checked = serverChecked
                    Component.onCompleted: checked = serverChecked
                    onTriggered: keyboardSettings.keyPressFeedback = checked
                }
            }
            SettingsListItems.ThinDivider {}

            SettingsListItems.Standard {
                id: lockSound

                Switch {
                    checked: false
                }
                text: i18n.tr("Lock sound")
                visible: showAllUI
                divider.visible: false
            }
            SettingsListItems.ThinDivider {
                visible: showAllUI
            }

            /* Add some artificial spacing here, once we update the QtQuick.Layouts plugin
             * to 1.3 we can replace this with Layout.bottomMargin(units.gu(2))
             */
            Item { height: 1; width: 1 }

            SettingsListItems.Standard {
                text: i18n.tr("Other vibrations")

                Switch {
                    objectName: "otherVibrateSwitch"
                    property bool serverChecked: backendInfo.otherVibrate
                    onServerCheckedChanged: checked = serverChecked
                    Component.onCompleted: checked = serverChecked
                    onTriggered: backendInfo.otherVibrate = checked
                }
            }
        }
    }
}
