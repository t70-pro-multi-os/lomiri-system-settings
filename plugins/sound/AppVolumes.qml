/*
 * This file is part of system-settings
 *
 * Copyright (C) 2026 lexia lim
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

// The apps playing sound now, each with its own volume and a mute button,
// as a desktop's sound mixer has them. With the sound menu keeping apps'
// own volumes, an app's slider is its share of the volume of its kind of
// sound (media, or notifications for event sounds), kept for the app's
// next streams too; else it is the stream's volume.
import QtQuick 2.12
import Lomiri.Components 1.3
import SystemSettings 1.0
import SystemSettings.ListItems 1.0 as SettingsListItems

Column {
    id: mixer
    objectName: "appVolumes"

    property var pulse

    anchors.left: parent.left
    anchors.right: parent.right

    SettingsItemTitle {
        text: i18n.tr("Apps playing sound:")
    }

    Repeater {
        objectName: "appVolumesRepeater"
        model: mixer.pulse ? mixer.pulse.apps : null

        delegate: Column {
            anchors.left: parent.left
            anchors.right: parent.right

            SettingsListItems.Standard {
                objectName: "appVolume_" + model.streamIndex
                text: model.name
                layout.subtitle.text: model.paused ? i18n.tr("Paused") : model.detail
                showDivider: false
                highlightWhenPressed: false

                Image {
                    SlotsLayout.position: SlotsLayout.Leading
                    width: units.gu(4)
                    height: width
                    sourceSize.width: width
                    sourceSize.height: height
                    fillMode: Image.PreserveAspectFit
                    source: model.icon
                }

                AbstractButton {
                    objectName: "appMute_" + model.streamIndex
                    SlotsLayout.position: SlotsLayout.Trailing
                    width: units.gu(4)
                    height: width
                    onClicked: mixer.pulse.setStreamMuted(model.streamIndex, !model.muted)

                    Icon {
                        anchors.centerIn: parent
                        width: units.gu(2.5)
                        height: width
                        name: model.muted ? "audio-volume-muted-symbolic" : "audio-volume-high-symbolic"
                        color: model.muted ? theme.palette.normal.negative : theme.palette.normal.baseText
                    }
                }
            }

            Item {
                anchors.left: parent.left
                anchors.right: parent.right
                height: appSlider.height + units.gu(2)

                Slider {
                    id: appSlider
                    objectName: "appSlider_" + model.streamIndex
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.margins: units.gu(2)
                    anchors.verticalCenter: parent.verticalCenter
                    minimumValue: 0
                    maximumValue: 100
                    live: true
                    enabled: model.adjustable && !model.muted
                    function formatValue(v) { return v.toFixed(0) + "%" }
                    readonly property bool kept: mixer.pulse.appVolumesKept && model.appKey !== ""
                    property real keptValue: kept ? mixer.pulse.appVolume(model.appKey) * 100 : 0
                    Connections {
                        target: mixer.pulse
                        function onAppVolumesChanged() {
                            appSlider.keptValue = appSlider.kept ? mixer.pulse.appVolume(model.appKey) * 100 : 0
                        }
                    }
                    onValueChanged: {
                        if (!pressed)
                            return;
                        if (kept)
                            mixer.pulse.setAppVolume(model.appKey, value / 100);
                        else
                            mixer.pulse.setStreamVolume(model.streamIndex, value / 100);
                    }
                    Binding {
                        target: appSlider
                        property: "value"
                        value: appSlider.kept ? appSlider.keptValue : model.volume * 100
                        when: !appSlider.pressed
                    }
                }
            }

            SettingsListItems.ThinDivider {}
        }
    }

    SettingsListItems.Standard {
        visible: mixer.pulse && mixer.pulse.ready && mixer.pulse.apps.count === 0
        text: i18n.tr("No app is playing sound.")
        highlightWhenPressed: false
        layout.title.color: theme.palette.normal.backgroundTertiaryText
    }

    SettingsListItems.Standard {
        visible: mixer.pulse && mixer.pulse.appVolumesKept
        text: i18n.tr("An app's volume is its share of the volume of its kind of sound above, and stays for the app's next sounds.")
        layout.title.maximumLineCount: 3
        layout.title.wrapMode: Text.WordWrap
        layout.title.color: theme.palette.normal.backgroundTertiaryText
        highlightWhenPressed: false
    }
}
