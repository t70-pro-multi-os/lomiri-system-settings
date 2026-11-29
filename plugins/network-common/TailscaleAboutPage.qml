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
import SystemSettings 1.0
import SystemSettings.ListItems 1.0 as SettingsListItems
import Lomiri.SystemSettings.Network 1.0
import "TailscaleTime.js" as T

/* About Tailscale and diagnostics, as the apps' about, health, tailnet lock
 * and bug report views: version, this device, the tailnet and its server,
 * health warnings, tailnet lock, a network check, a bug report ID. */
ItemPage {
    id: page
    objectName: "tailscaleAboutPage"
    title: i18n.tr("About and diagnostics")
    flickable: flick

    property Tailscale tailscale
    property var lock: ({})
    property string netcheckText: ""
    property bool checking: false
    property string bugReport: ""
    property bool reporting: false

    readonly property var self: tailscale.self
    readonly property var health: tailscale.info.health || []

    Component.onCompleted: tailscale.lockStatus()

    Connections {
        target: tailscale
        function onLockStatusFinished(status) { page.lock = status }
        function onNetcheckFinished(ok, text) {
            page.checking = false;
            page.netcheckText = text;
        }
        function onBugReportFinished(ok, id) {
            page.reporting = false;
            page.bugReport = id;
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

            SettingsListItems.SingleValue {
                text: i18n.tr("Version")
                value: tailscale.info.version || ""
                layout.subtitle.text: tailscale.snap ? i18n.tr("Kept up to date by the Snap Store") : ""
            }

            SettingsItemTitle {
                text: i18n.tr("This device")
            }
            SettingsListItems.SingleValue {
                text: i18n.tr("Name")
                value: page.self.name || ""
            }
            CopyRow {
                text: i18n.tr("MagicDNS name")
                value: page.self.dnsName || ""
            }
            CopyRow {
                text: i18n.tr("Tailscale IPv4 address")
                value: page.self.ipv4 || ""
            }
            CopyRow {
                text: i18n.tr("Tailscale IPv6 address")
                value: page.self.ipv6 || ""
            }
            SettingsListItems.SingleValue {
                text: i18n.tr("Key expiry")
                value: (page.self.keyExpiry || "") !== "" ? T.until(page.self.keyExpiry) : i18n.tr("Does not expire")
                layout.subtitle.text: T.date(page.self.keyExpiry || "")
            }
            SettingsListItems.SingleValue {
                visible: value !== ""
                text: i18n.tr("Tailnet")
                value: tailscale.info.tailnet || ""
            }
            CopyRow {
                text: i18n.tr("Control server")
                value: tailscale.prefs.controlURL || ""
            }

            SettingsItemTitle {
                text: i18n.tr("Health")
            }
            SettingsListItems.Standard {
                visible: page.health.length === 0
                text: i18n.tr("No issues found")
                layout.subtitle.text: i18n.tr("Tailscale is operating normally.")
            }
            Repeater {
                model: page.health
                delegate: SettingsListItems.Standard {
                    text: i18n.tr("Warning")
                    layout.subtitle.text: modelData
                    layout.subtitle.maximumLineCount: 6
                    layout.subtitle.wrapMode: Text.WordWrap
                }
            }

            SettingsItemTitle {
                text: i18n.tr("Tailnet lock")
            }
            SettingsListItems.Standard {
                text: page.lock.valid === true
                      ? (page.lock.enabled ? i18n.tr("Tailnet lock is enabled.") : i18n.tr("Tailnet lock is not enabled."))
                      : i18n.tr("Checking…")
                layout.subtitle.text: page.lock.enabled
                    ? [page.lock.nodeKeySigned ? i18n.tr("This node has been signed by another device.")
                                               : i18n.tr("This node has not been signed by another device."),
                       page.lock.trusted ? i18n.tr("This node is trusted to change the tailnet lock configuration.")
                                         : i18n.tr("This node is not trusted to change the tailnet lock configuration.")].join(" ")
                    : ""
                layout.subtitle.maximumLineCount: 4
                layout.subtitle.wrapMode: Text.WordWrap
            }
            CopyRow {
                text: i18n.tr("Node key")
                value: page.lock.nodeKey || ""
            }
            CopyRow {
                text: i18n.tr("Tailnet lock key")
                value: page.lock.publicKey || ""
            }

            SettingsItemTitle {
                text: i18n.tr("Network check")
            }
            ButtonRow {
                objectName: "tailscaleNetcheck"
                text: page.checking ? i18n.tr("Checking…") : i18n.tr("Check the Network")
                enabled: !page.checking
                onClicked: {
                    page.checking = true;
                    page.netcheckText = "";
                    tailscale.netcheck();
                }
            }
            Label {
                anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
                visible: text !== ""
                text: page.netcheckText
                font.family: "Ubuntu Mono"
                textSize: Label.Small
                wrapMode: Text.WrapAnywhere
                height: visible ? implicitHeight + units.gu(1) : 0
                verticalAlignment: Text.AlignVCenter
            }
            ButtonRow {
                visible: page.netcheckText !== ""
                text: i18n.tr("Copy")
                onClicked: Clipboard.push(page.netcheckText)
            }

            SettingsItemTitle {
                text: i18n.tr("Bug report")
            }
            Label {
                anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
                text: i18n.tr("To report a problem, give this identifier to the support of your tailnet. It helps find the event in the diagnostic logs, and shares no personal information.")
                wrapMode: Text.WordWrap
                height: visible ? implicitHeight + units.gu(1) : 0
                verticalAlignment: Text.AlignVCenter
            }
            ButtonRow {
                objectName: "tailscaleBugReport"
                text: page.reporting ? i18n.tr("Creating…") : i18n.tr("Create a Bug Report ID")
                enabled: !page.reporting
                onClicked: {
                    page.reporting = true;
                    page.bugReport = "";
                    tailscale.bugReport();
                }
            }
            CopyRow {
                text: i18n.tr("Bug report ID")
                value: page.bugReport
            }
        }
    }
}
