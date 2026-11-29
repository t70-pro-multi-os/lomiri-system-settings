/*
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

import QtQuick 2.12
import Lomiri.Components 1.3
import Lomiri.Components.Popups 1.3
import Lomiri.Content 1.3
import SystemSettings 1.0
import SystemSettings.ListItems 1.0 as SettingsListItems
import Lomiri.SystemSettings.Network 1.0

/* Adding WireGuard VPNs, as the WireGuard apps' "Import from file or
 * archive" and "Scan from QR code": a configuration file (wg-quick .conf)
 * or a zip archive of them, from Downloads, Documents and the home folder or
 * from another app (Content Hub); a QR code from the camera or from a
 * picture. A QR code's VPN is named before it is saved. */
ItemPage {
    id: page
    objectName: "wireGuardImportPage"
    title: i18n.tr("Import WireGuard configuration")
    flickable: flick

    property var files: editor.configFiles()
    property var activeTransfer: null
    // What the transfer brings: "file" or "qr".
    property string transferKind: ""
    property string message: ""

    function importedText(ok, error, count) {
        if (ok)
            return count > 1 ? i18n.tr("Imported %1 VPN.", "Imported %1 VPNs.", count).arg(count) : "";
        return error === "file" ? i18n.tr("Could not read the file.")
             : error === "noConfig" ? i18n.tr("This is not a WireGuard configuration.")
             : i18n.tr("Could not import: %1").arg(error);
    }

    // A QR code's text: a configuration to name and save.
    function fromQr(text) {
        if (text === "") {
            page.message = i18n.tr("No QR code found in the picture.");
            return;
        }
        if (!editor.isConfig(text)) {
            page.message = i18n.tr("The QR code is not a WireGuard configuration.");
            return;
        }
        PopupUtils.open(nameDialog, page, { config: text });
    }

    function pick(kind) {
        page.transferKind = kind;
        pageStack.addPageToNextColumn(page, pickerPage, { contentType: kind === "qr" ? ContentType.Pictures : ContentType.All });
    }

    WireGuardEditor {
        id: editor
        onImported: function(ok, error, uuid, count) {
            page.message = page.importedText(ok, error, count);
            if (ok && count <= 1)
                pageStack.removePages(page);
            else
                page.files = editor.configFiles();
        }
    }

    QrDecoder {
        id: decoder
    }

    Connections {
        target: page.activeTransfer
        function onStateChanged() {
            var t = page.activeTransfer;
            if (t.state !== ContentTransfer.Charged)
                return;
            if (t.items.length > 0) {
                var url = String(t.items[0].url);
                if (page.transferKind === "qr")
                    page.fromQr(decoder.decode(url));
                else
                    editor.importFile(url);
            }
            t.state = ContentTransfer.Finalized;
            page.activeTransfer = null;
        }
    }

    Flickable {
        id: flick
        anchors.fill: parent
        contentHeight: column.height + units.gu(4)
        boundsBehavior: (contentHeight > page.height) ? Flickable.DragAndOvershootBounds : Flickable.StopAtBounds

        Column {
            id: column
            width: flick.width

            SettingsListItems.StandardProgression {
                objectName: "wgScanQr"
                text: i18n.tr("Scan a QR Code")
                layout.subtitle.text: i18n.tr("With the camera")
                Icon {
                    SlotsLayout.position: SlotsLayout.Leading
                    width: units.gu(3)
                    height: width
                    name: "camera-app-symbolic"
                }
                onClicked: pageStack.addPageToNextColumn(page, Qt.resolvedUrl("WireGuardQrScanPage.qml"),
                                                         { onFound: page.fromQr })
            }

            SettingsListItems.StandardProgression {
                objectName: "wgQrPicture"
                text: i18n.tr("QR Code in a Picture…")
                layout.subtitle.text: i18n.tr("From the gallery or another app")
                Icon {
                    SlotsLayout.position: SlotsLayout.Leading
                    width: units.gu(3)
                    height: width
                    name: "image-x-generic-symbolic"
                }
                onClicked: page.pick("qr")
            }

            SettingsListItems.StandardProgression {
                objectName: "wgPickFile"
                text: i18n.tr("Choose a File…")
                layout.subtitle.text: i18n.tr("A .conf file or a .zip archive, from another app")
                Icon {
                    SlotsLayout.position: SlotsLayout.Leading
                    width: units.gu(3)
                    height: width
                    name: "document-open"
                }
                onClicked: page.pick("file")
            }

            Label {
                anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
                visible: text !== ""
                text: page.message !== "" ? page.message : ""
                color: theme.palette.normal.negative
                wrapMode: Text.WordWrap
                height: visible ? implicitHeight + units.gu(1) + units.gu(1) : 0
                verticalAlignment: Text.AlignVCenter
            }

            SettingsItemTitle {
                text: i18n.tr("Files on this device")
            }

            Label {
                anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
                visible: page.files.length === 0
                text: i18n.tr("No WireGuard configuration files (.conf) or archives (.zip) in Downloads or Documents. Download the file your VPN provider or server gave you, or add the VPN by hand.")
                wrapMode: Text.WordWrap
                height: visible ? implicitHeight + units.gu(1) : 0
                verticalAlignment: Text.AlignVCenter
            }

            Repeater {
                model: page.files
                delegate: SettingsListItems.StandardProgression {
                    objectName: "wgFile_" + index
                    text: modelData.replace(/^.*\//, "")
                    layout.subtitle.text: modelData.replace(/\/[^\/]*$/, "")
                    enabled: !editor.busy
                    onClicked: {
                        page.message = "";
                        editor.importFile(modelData);
                    }
                }
            }
        }
    }

    Component {
        id: pickerPage
        Page {
            id: picker
            property var contentType: ContentType.All
            header: PageHeader {
                title: i18n.tr("Choose from")
            }
            ContentStore {
                id: store
                scope: ContentScope.App
            }
            ContentPeerPicker {
                anchors { fill: parent; topMargin: picker.header.height }
                handler: ContentHandler.Source
                contentType: picker.contentType
                onPeerSelected: {
                    peer.selectionType = ContentTransfer.Single;
                    page.activeTransfer = peer.request(store);
                    pageStack.removePages(picker);
                }
                onCancelPressed: pageStack.removePages(picker)
            }
        }
    }

    Component {
        id: nameDialog
        Dialog {
            id: dialog
            property string config
            title: i18n.tr("Name the VPN")
            TextField {
                id: nameField
                text: "wg-qr"
                inputMethodHints: Qt.ImhNoPredictiveText
            }
            Button {
                text: i18n.tr("Save")
                color: theme.palette.normal.positive
                enabled: nameField.text.trim() !== ""
                onClicked: {
                    editor.importText(dialog.config, nameField.text);
                    PopupUtils.close(dialog);
                }
            }
            Button {
                text: i18n.tr("Cancel")
                onClicked: PopupUtils.close(dialog)
            }
        }
    }
}
