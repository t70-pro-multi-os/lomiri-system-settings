/*
 * Copyright (C) 2026 lexia lim
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

import QtQuick 2.12
import Lomiri.Components 1.3
import SystemSettings 1.0

ItemPage {
    id: chooser
    objectName: "defaultAppChooser"

    property var kind
    property var backend

    title: kind ? kind.title : ""
    flickable: list

    property int revision: 0
    readonly property var apps: {
        revision;
        return backend && kind ? backend.handlers(kind.schemes) : [];
    }
    readonly property var info: {
        revision;
        return backend && kind ? backend.current(kind.schemes[0])
                               : { desktopId: "", name: "", icon: "", userSet: false };
    }

    function choose(desktopId) {
        backend.setDefault(kind.schemes, desktopId);
    }

    /* The backend answers from what it knows and tells when the dispatcher
       has answered the rest */
    Connections {
        target: chooser.backend
        function onChanged() { chooser.revision++; }
    }

    ListView {
        id: list
        anchors.fill: parent
        model: chooser.apps

        header: ListItem {
            objectName: "defaultAppAutomatic"
            width: list.width
            height: autoLayout.height + (divider.visible ? divider.height : 0)

            ListItemLayout {
                id: autoLayout
                title.text: i18n.tr("Automatic")
                subtitle.text: !chooser.info.userSet && chooser.info.desktopId !== ""
                               ? chooser.info.name
                               : i18n.tr("Chosen by the system")

                Icon {
                    objectName: "defaultAppAutomaticTick"
                    SlotsLayout.position: SlotsLayout.Trailing
                    width: units.gu(2)
                    height: width
                    name: "tick"
                    visible: !chooser.info.userSet
                }
            }

            onClicked: chooser.choose("")
        }

        delegate: ListItem {
            objectName: "defaultAppChoice_" + modelData.desktopId
            width: list.width
            height: appLayout.height + (divider.visible ? divider.height : 0)

            ListItemLayout {
                id: appLayout
                title.text: modelData.name

                Icon {
                    SlotsLayout.position: SlotsLayout.Leading
                    width: units.gu(4)
                    height: width
                    source: modelData.icon !== "" ? modelData.icon : "image://theme/stock_application"
                }
                Icon {
                    objectName: "defaultAppChoiceTick"
                    SlotsLayout.position: SlotsLayout.Trailing
                    width: units.gu(2)
                    height: width
                    name: "tick"
                    visible: chooser.info.userSet && chooser.info.desktopId === modelData.desktopId
                }
            }

            onClicked: chooser.choose(modelData.desktopId)
        }

        footer: Item {
            width: list.width
            height: noneLabel.visible ? noneLabel.height + units.gu(4) : 0

            Label {
                id: noneLabel
                objectName: "defaultAppNone"
                anchors {
                    left: parent.left
                    right: parent.right
                    verticalCenter: parent.verticalCenter
                    leftMargin: units.gu(2)
                    rightMargin: units.gu(2)
                }
                visible: chooser.apps.length === 0
                wrapMode: Text.WordWrap
                color: theme.palette.normal.backgroundSecondaryText
                text: i18n.tr("No app can open these yet.")
            }
        }
    }
}
