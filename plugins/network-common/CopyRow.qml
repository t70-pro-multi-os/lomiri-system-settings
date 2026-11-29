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
import SystemSettings.ListItems 1.0 as SettingsListItems

/* A value to copy: an address, a name, a key. Tapping the row or its copy
 * button puts the value on the clipboard, as the Tailscale app's
 * "Copy to clipboard". */
SettingsListItems.Standard {
    id: row

    property string value
    property bool copied: false

    visible: value !== ""
    layout.subtitle.text: copied ? i18n.tr("Copied") : value
    layout.subtitle.maximumLineCount: 3
    layout.subtitle.wrapMode: Text.WrapAnywhere

    function copy() {
        Clipboard.push(value);
        copied = true;
        copiedTimer.restart();
    }

    onClicked: copy()

    readonly property Timer copiedTimer: Timer {
        interval: 1500
        onTriggered: row.copied = false
    }

    AbstractButton {
        SlotsLayout.position: SlotsLayout.Trailing
        width: units.gu(4)
        height: units.gu(4)
        onClicked: row.copy()
        Icon {
            anchors.centerIn: parent
            width: units.gu(2.5)
            height: width
            name: "edit-copy"
        }
    }
}
