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
import Lomiri.SystemSettings.DefaultApps 1.0

ItemPage {
    id: root
    objectName: "defaultAppsPage"

    title: i18n.tr("Default apps")
    flickable: scrollWidget

    /* Each kind of app and the URL schemes it opens */
    readonly property var kinds: [
        { key: "browser", title: i18n.tr("Browser"), schemes: ["http", "https"], icon: "stock_website" },
        { key: "email", title: i18n.tr("Email"), schemes: ["mailto"], icon: "email" },
        { key: "phone", title: i18n.tr("Phone calls"), schemes: ["tel"], icon: "call-start" },
        { key: "messages", title: i18n.tr("Messages"), schemes: ["sms"], icon: "message" },
        { key: "maps", title: i18n.tr("Maps"), schemes: ["geo"], icon: "location" }
    ]

    /* Bumped whenever a choice may have changed, to read them again */
    property int revision: 0

    DefaultApps {
        id: backend
        onChanged: root.revision++
    }

    onActiveChanged: if (active) backend.refresh()

    Flickable {
        id: scrollWidget
        anchors.fill: parent
        contentWidth: parent.width
        contentHeight: column.height
        boundsBehavior: (contentHeight > height) ? Flickable.DragAndOvershootBounds : Flickable.StopAtBounds
        flickableDirection: Flickable.VerticalFlick

        Column {
            id: column
            width: parent.width

            Item {
                width: parent.width
                height: intro.height + units.gu(3)

                Label {
                    id: intro
                    objectName: "defaultAppsIntro"
                    anchors {
                        left: parent.left
                        right: parent.right
                        top: parent.top
                        leftMargin: units.gu(2)
                        rightMargin: units.gu(2)
                        topMargin: units.gu(2)
                    }
                    wrapMode: Text.WordWrap
                    color: theme.palette.normal.backgroundSecondaryText
                    text: backend.available
                          ? i18n.tr("Links and other addresses open with the app chosen here, from every app.")
                          : i18n.tr("The URL dispatcher does not offer default apps.")
                }
            }

            Repeater {
                model: backend.available ? root.kinds : []

                delegate: ListItem {
                    id: kindItem
                    objectName: "defaultApp_" + modelData.key

                    readonly property var info: {
                        root.revision;
                        return backend.current(modelData.schemes[0]);
                    }

                    height: layout.height + (divider.visible ? divider.height : 0)

                    ListItemLayout {
                        id: layout
                        title.text: modelData.title
                        subtitle.text: kindItem.info.desktopId !== ""
                                       ? kindItem.info.name
                                       : i18n.tr("None")

                        Icon {
                            SlotsLayout.position: SlotsLayout.Leading
                            width: units.gu(4)
                            height: width
                            source: kindItem.info.icon !== ""
                                    ? kindItem.info.icon
                                    : "image://theme/" + modelData.icon
                        }
                        ProgressionSlot {}
                    }

                    onClicked: pageStack.addPageToNextColumn(root, Qt.resolvedUrl("ChooseApp.qml"),
                                                             { kind: modelData, backend: backend })
                }
            }
        }
    }
}
