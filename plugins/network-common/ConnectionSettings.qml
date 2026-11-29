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
import Lomiri.Components.ListItems 1.3 as ListItems
import SystemSettings 1.0
import SystemSettings.ListItems 1.0 as SettingsListItems
import Lomiri.SystemSettings.Network 1.0

/* A network's settings, as Android's network details: its status while in
 * use, the password (Wi-Fi), connect automatically, metered, MAC address
 * privacy (Wi-Fi), IP settings, DNS servers and proxy. The switches and
 * choices take effect at once; IP, DNS and proxy settings when saved. */
Column {
    id: root

    property alias uuid: conn.uuid
    readonly property alias network: conn
    // Off where the page shows the device's status itself.
    property bool showStatus: true

    signal forgotten()

    readonly property bool isWifi: conn.type === "wifi"
    readonly property bool isGsm: conn.type === "gsm"
    readonly property var status: conn.status

    // The IP, DNS and proxy fields as edited, saved with Save.
    property bool editStatic: false
    property bool editCustomDns: false
    property string editProxy: "none"
    property bool edited: false
    property bool loading: false

    function load() {
        var s = conn.settings;
        if (s.ipMethod === undefined)
            return;
        loading = true;
        autoconnectSwitch.checked = s.autoconnect;
        meteredSelector.selectedIndex = Math.max(0, ["auto", "yes", "no"].indexOf(s.metered));
        macSelector.selectedIndex = s.mac === "random" ? 0 : 1;
        if (!edited) {
            editStatic = s.ipMethod === "static";
            editCustomDns = s.dnsMode === "custom";
            ipSelector.selectedIndex = editStatic ? 1 : 0;
            dnsSelector.selectedIndex = editCustomDns ? 1 : 0;
            addressField.text = s.address;
            prefixField.text = s.address !== "" ? String(s.prefix) : "24";
            gatewayField.text = s.gateway;
            dns1Field.text = s.dns.length > 0 ? s.dns[0] : "";
            dns2Field.text = s.dns.length > 1 ? s.dns[1] : "";
            editProxy = s.proxyMode;
            proxySelector.selectedIndex = Math.max(0, ["none", "manual", "auto"].indexOf(s.proxyMode));
            proxyHostField.text = s.proxyHost;
            proxyPortField.text = s.proxyPort;
            proxyExcludeField.text = s.proxyExclude.split(",").join(", ");
            proxyPacField.text = s.proxyPac;
        }
        loading = false;
    }

    function saveAddresses() {
        var values = {};
        if (!isGsm) {
            values.ipMethod = editStatic ? "static" : "dhcp";
            values.address = addressField.text;
            values.prefix = prefixField.text;
            values.gateway = gatewayField.text;
        }
        values.dnsMode = (editStatic || editCustomDns) ? "custom" : "auto";
        values.dns = [dns1Field.text, dns2Field.text];
        values.proxyMode = editProxy;
        values.proxyHost = proxyHostField.text;
        values.proxyPort = proxyPortField.text;
        values.proxyExclude = proxyExcludeField.text;
        values.proxyPac = proxyPacField.text;
        conn.apply(values);
    }

    function stateText(state) {
        if (state === "connected")
            return i18n.tr("Connected");
        if (state === "connecting")
            return i18n.tr("Connecting…");
        if (state === "deactivating")
            return i18n.tr("Disconnecting…");
        return "";
    }

    function strengthText(strength) {
        var word = strength >= 80 ? i18n.tr("Excellent")
                 : strength >= 60 ? i18n.tr("Good")
                 : strength >= 40 ? i18n.tr("Fair") : i18n.tr("Weak");
        // TRANSLATORS: a signal strength word and its percentage, as "Good (65%)"
        return i18n.tr("%1 (%2%)").arg(word).arg(strength);
    }

    function frequencyText(mhz) {
        return mhz < 3000 ? i18n.tr("2.4 GHz") : mhz < 5925 ? i18n.tr("5 GHz") : i18n.tr("6 GHz");
    }

    function securityText(key) {
        var names = {
            "open": i18n.tr("None"),
            "owe": i18n.tr("Enhanced Open"),
            "wep": "WEP",
            "wpa": "WPA-Personal",
            "wpa2": "WPA2-Personal",
            "wpa3": "WPA3-Personal",
            "wpa2-wpa3": "WPA2/WPA3-Personal",
            "wpa-enterprise": "WPA-Enterprise",
            "wpa2-enterprise": "WPA2-Enterprise",
            "wpa3-enterprise": "WPA3-Enterprise"
        };
        return names[key] || key;
    }

    function errorText(error) {
        switch (error) {
        case "":
        case "busy":
            return "";
        case "gone":
            return i18n.tr("This network is no longer saved.");
        case "address":
            return i18n.tr("Enter a valid IPv4 address.");
        case "prefix":
            return i18n.tr("Enter a network prefix length from 1 to 32.");
        case "gateway":
            return i18n.tr("Enter a valid gateway address.");
        case "dns":
            return i18n.tr("Enter a valid DNS server address.");
        case "ipv6off":
            return i18n.tr("IPv6 is off for this network. Use IPv4 DNS servers.");
        case "proxyHost":
            return i18n.tr("Enter the proxy's host name or IP address, without http:// or a port.");
        case "proxyPort":
            return i18n.tr("Enter a proxy port from 1 to 65535.");
        case "proxyExclude":
            return i18n.tr("Enter the bypass list as example.com, *.example.com or 192.168.0.0/16, separated by commas.");
        case "proxyPac":
            return i18n.tr("Enter the PAC URL as http:// or https:// address.");
        case "proxyCredentials":
            return i18n.tr("Proxies with a user name and password are not supported.");
        default:
            return error;
        }
    }

    NetworkConnection {
        id: conn
        onSettingsChanged: root.load()
        onApplied: function(ok, error) {
            if (ok) {
                root.edited = false;
                root.load();
            }
        }
        onForgotten: function(ok, error) {
            if (ok)
                root.forgotten();
        }
    }

    Component.onCompleted: load()

    /* Status */

    Column {
        width: parent.width
        visible: root.showStatus && conn.state !== ""

        SettingsListItems.SingleValue {
            text: i18n.tr("Status")
            value: root.stateText(conn.state)
        }
        SettingsListItems.SingleValue {
            visible: root.isWifi && root.status.strength !== undefined
            text: i18n.tr("Signal strength")
            value: root.status.strength !== undefined ? root.strengthText(root.status.strength) : ""
        }
        SettingsListItems.SingleValue {
            visible: root.isWifi && root.status.bitrate > 0
            text: i18n.tr("Link speed")
            // TRANSLATORS: a link speed in megabits per second
            value: i18n.tr("%1 Mbps").arg(root.status.bitrate)
        }
        SettingsListItems.SingleValue {
            visible: root.isWifi && root.status.frequency > 0
            text: i18n.tr("Frequency")
            value: root.status.frequency > 0 ? root.frequencyText(root.status.frequency) : ""
        }
        SettingsListItems.SingleValue {
            visible: root.isWifi && root.status.security !== undefined
            text: i18n.tr("Security")
            value: root.status.security !== undefined ? root.securityText(root.status.security) : ""
        }
        Repeater {
            model: root.status.ipv4 || []
            delegate: SettingsListItems.SingleValue {
                text: i18n.tr("IP address")
                value: modelData
            }
        }
        SettingsListItems.SingleValue {
            visible: !!root.status.gateway
            text: i18n.tr("Gateway")
            value: root.status.gateway || ""
        }
        Repeater {
            model: root.status.ipv6 || []
            delegate: SettingsListItems.SingleValue {
                text: i18n.tr("IPv6 address")
                value: modelData
            }
        }
        SettingsListItems.SingleValue {
            visible: (root.status.dns || []).length > 0
            text: i18n.tr("DNS servers")
            value: (root.status.dns || []).join(", ")
        }
        SettingsListItems.SingleValue {
            visible: !root.isGsm && !!root.status.hwAddress
            text: i18n.tr("MAC address")
            value: root.status.hwAddress || ""
        }
    }

    SettingsListItems.SingleValue {
        visible: root.isWifi && conn.state === ""
        text: i18n.tr("Last connected")
        value: conn.lastUsed > 0
               ? Qt.formatDateTime(new Date(conn.lastUsed * 1000), Qt.DefaultLocaleShortDate)
               : i18n.ctr("a network's last use", "Never")
    }

    SettingsListItems.SingleControl {
        visible: root.isWifi && conn.state === "" && conn.available
        Button {
            objectName: "connectNetwork"
            text: i18n.tr("Connect")
            color: theme.palette.normal.positive
            anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
            onClicked: conn.connectNow()
        }
    }

    SettingsListItems.SingleControl {
        visible: root.isWifi && conn.state !== ""
        Button {
            objectName: "disconnectNetwork"
            text: i18n.tr("Disconnect")
            anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
            onClicked: conn.disconnectNow()
        }
    }

    /* Password */

    SettingsListItems.Standard {
        visible: root.isWifi && conn.secured
        text: i18n.tr("Show password")
        Switch {
            id: showPassword
            objectName: "showPassword"
            onCheckedChanged: {
                if (checked && conn.password === "")
                    conn.loadPassword();
            }
        }
    }

    SettingsListItems.SingleValue {
        visible: showPassword.checked && conn.password !== ""
        text: i18n.tr("Password")
        value: conn.password
    }

    /* Connection */

    SettingsListItems.Standard {
        visible: !root.isGsm
        text: i18n.tr("Connect automatically")
        Switch {
            id: autoconnectSwitch
            objectName: "autoconnect"
            onTriggered: conn.apply({ autoconnect: checked })
        }
    }

    ListItems.ItemSelector {
        id: meteredSelector
        objectName: "metered"
        text: i18n.tr("Metered")
        model: [i18n.tr("Detect automatically"), i18n.tr("Treat as metered"), i18n.tr("Treat as unmetered")]
        delegate: OptionSelectorDelegate { text: modelData }
        onDelegateClicked: function(index) {
            conn.apply({ metered: ["auto", "yes", "no"][index] });
        }
    }

    ListItems.ItemSelector {
        id: macSelector
        objectName: "macPrivacy"
        visible: root.isWifi
        text: i18n.tr("Privacy")
        model: [i18n.tr("Use randomized MAC"), i18n.tr("Use device MAC")]
        delegate: OptionSelectorDelegate { text: modelData }
        onDelegateClicked: function(index) {
            conn.apply({ mac: index === 0 ? "random" : "device" });
        }
    }

    /* IP and DNS */

    ListItems.ItemSelector {
        id: ipSelector
        objectName: "ipSettings"
        visible: !root.isGsm
        text: i18n.tr("IP settings")
        model: [i18n.tr("DHCP"), i18n.tr("Static")]
        delegate: OptionSelectorDelegate { text: modelData }
        onDelegateClicked: function(index) {
            root.editStatic = index === 1;
            root.edited = true;
        }
    }

    ListItems.ItemSelector {
        id: dnsSelector
        objectName: "dnsSettings"
        visible: !root.editStatic || root.isGsm
        text: i18n.tr("DNS")
        model: [i18n.tr("Automatic"), i18n.tr("Custom")]
        delegate: OptionSelectorDelegate { text: modelData }
        onDelegateClicked: function(index) {
            root.editCustomDns = index === 1;
            root.edited = true;
        }
    }

    Column {
        id: fields
        anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
        spacing: units.gu(1)
        topPadding: units.gu(1)
        bottomPadding: units.gu(1)
        visible: root.editStatic || root.editCustomDns

        Label {
            visible: root.editStatic && !root.isGsm
            text: i18n.tr("IP address")
        }
        TextField {
            id: addressField
            objectName: "addressField"
            visible: root.editStatic && !root.isGsm
            width: parent.width
            placeholderText: "192.168.1.128"
            inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText | Qt.ImhPreferNumbers
            onTextChanged: if (!root.loading) root.edited = true
        }
        Label {
            visible: root.editStatic && !root.isGsm
            text: i18n.tr("Network prefix length")
        }
        TextField {
            id: prefixField
            objectName: "prefixField"
            visible: root.editStatic && !root.isGsm
            width: parent.width
            placeholderText: "24"
            inputMethodHints: Qt.ImhDigitsOnly
            onTextChanged: if (!root.loading) root.edited = true
        }
        Label {
            visible: root.editStatic && !root.isGsm
            text: i18n.tr("Gateway")
        }
        TextField {
            id: gatewayField
            objectName: "gatewayField"
            visible: root.editStatic && !root.isGsm
            width: parent.width
            placeholderText: "192.168.1.1"
            inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText | Qt.ImhPreferNumbers
            onTextChanged: if (!root.loading) root.edited = true
        }
        Label {
            text: i18n.tr("DNS 1")
        }
        TextField {
            id: dns1Field
            objectName: "dns1Field"
            width: parent.width
            placeholderText: "1.1.1.1"
            inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText | Qt.ImhPreferNumbers
            onTextChanged: if (!root.loading) root.edited = true
        }
        Label {
            text: i18n.tr("DNS 2")
        }
        TextField {
            id: dns2Field
            objectName: "dns2Field"
            width: parent.width
            placeholderText: "2606:4700:4700::1111"
            inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText | Qt.ImhPreferNumbers
            onTextChanged: if (!root.loading) root.edited = true
        }
    }

    /* Proxy, as Android's: none, manual (host, port, bypass list) or a PAC
       URL; lomiri-system-settings-extras' proxy service applies the one of
       the network in use to apps. */

    ListItems.ItemSelector {
        id: proxySelector
        objectName: "proxySettings"
        text: i18n.tr("Proxy")
        model: [i18n.ctr("proxy", "None"), i18n.tr("Manual"), i18n.tr("Proxy Auto-Config")]
        delegate: OptionSelectorDelegate { text: modelData }
        onDelegateClicked: function(index) {
            root.editProxy = ["none", "manual", "auto"][index];
            root.edited = true;
        }
    }

    Column {
        anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
        spacing: units.gu(1)
        topPadding: units.gu(1)
        bottomPadding: units.gu(1)
        visible: root.editProxy !== "none"

        Label {
            visible: root.editProxy === "manual"
            text: i18n.tr("Proxy hostname")
        }
        TextField {
            id: proxyHostField
            objectName: "proxyHostField"
            visible: root.editProxy === "manual"
            width: parent.width
            placeholderText: "proxy.example.com"
            inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText | Qt.ImhUrlCharactersOnly
            onTextChanged: if (!root.loading) root.edited = true
        }
        Label {
            visible: root.editProxy === "manual"
            text: i18n.tr("Proxy port")
        }
        TextField {
            id: proxyPortField
            objectName: "proxyPortField"
            visible: root.editProxy === "manual"
            width: parent.width
            placeholderText: "8080"
            inputMethodHints: Qt.ImhDigitsOnly
            onTextChanged: if (!root.loading) root.edited = true
        }
        Label {
            visible: root.editProxy === "manual"
            text: i18n.tr("Bypass proxy for")
        }
        TextField {
            id: proxyExcludeField
            objectName: "proxyExcludeField"
            visible: root.editProxy === "manual"
            width: parent.width
            placeholderText: "example.com, *.example.com, 192.168.0.0/16"
            inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText | Qt.ImhUrlCharactersOnly
            onTextChanged: if (!root.loading) root.edited = true
        }
        Label {
            visible: root.editProxy === "auto"
            text: i18n.tr("PAC URL")
        }
        TextField {
            id: proxyPacField
            objectName: "proxyPacField"
            visible: root.editProxy === "auto"
            width: parent.width
            placeholderText: "http://wpad.example.com/proxy.pac"
            inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText | Qt.ImhUrlCharactersOnly
            onTextChanged: if (!root.loading) root.edited = true
        }
    }

    Label {
        anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
        visible: text !== ""
        text: root.errorText(conn.error)
        color: theme.palette.normal.negative
        wrapMode: Text.WordWrap
    }

    SettingsListItems.SingleControl {
        visible: root.edited
        Row {
            anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
            spacing: units.gu(2)
            Button {
                objectName: "cancelAddresses"
                width: (parent.width - parent.spacing) / 2
                text: i18n.tr("Cancel")
                onClicked: {
                    root.edited = false;
                    root.load();
                }
            }
            Button {
                objectName: "saveAddresses"
                width: (parent.width - parent.spacing) / 2
                text: i18n.tr("Save")
                color: theme.palette.normal.positive
                enabled: !conn.busy
                onClicked: root.saveAddresses()
            }
        }
    }

    SettingsListItems.SingleControl {
        visible: root.isWifi && conn.valid
        Button {
            objectName: "forgetNetwork"
            text: i18n.tr("Forget this network")
            color: theme.palette.normal.negative
            anchors { left: parent.left; right: parent.right; margins: units.gu(2) }
            enabled: !conn.busy
            onClicked: conn.forget()
        }
    }
}
