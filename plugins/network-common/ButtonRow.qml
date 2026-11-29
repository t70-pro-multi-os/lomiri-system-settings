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

/* A button across the page, in a column of settings. */
Item {
    id: row

    property alias text: button.text
    property alias color: button.color
    signal clicked()

    width: parent ? parent.width : 0
    height: visible ? units.gu(6) : 0

    Button {
        id: button
        x: units.gu(2)
        width: row.width - units.gu(4)
        anchors.verticalCenter: parent.verticalCenter
        onClicked: row.clicked()
    }
}
