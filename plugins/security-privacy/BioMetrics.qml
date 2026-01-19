/*
 * This file is part of system-settings
 *
 * Copyright (C) 2026 UBports Foundation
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
import Biometryd 0.0
import GSettings 1.0
import QtQuick 2.4
import QtQuick.Layouts 1.1
import SystemSettings 1.0
import SystemSettings.ListItems 1.0 as SettingsListItems
import Lomiri.Components 1.3
import Lomiri.Components.ListItems 1.3 as ListItems
import Lomiri.Components.Popups 1.3
import Lomiri.Settings.Fingerprint 0.1
import Lomiri.SystemSettings.SecurityPrivacy 1.0

ItemPage {
    id: page
    property LomiriSecurityPrivacyPanel securityPrivacy
    objectName: "lockSecurityPage"
    title: i18n.tr("Biometrics:")

    // The user can still press the main "back" button or other buttons on the
    // page while the "change password" dialog is up.  This is because the
    // dialog is not guaranteed to cover the whole screen; consider the case of
    // turning a device to landscape mode.  We'd rather not have the password
    // changing operation interrupted by destroying the dialog out from under
    // it.  So we make sure the whole page and header back button are disabled
    // while the dialog is working.
    // enabled: dialog === null
    flickable: scrollWidget
    head.backAction: Action {
        iconName: "back"
        enabled: page.enabled
        onTriggered: {
            pageStack.pop();
        }
    }

    property int enrolledFingerprints: 0

    onActiveChanged: {
        if (active) {
            sizeObserver.start();
        } else {
            sizeObserver.stop();
        }
    }

    onEnrolledFingerprintsChanged: {
        // in case user reset its fingerprints and we still have fingerprint unlock set
        if (enrolledFingerprints === 0 && securityPrivacy.enableFingerprintIdentification) {
            securityPrivacy.enableFingerprintIdentification = false
        }
    }

    Flickable {
        id: scrollWidget
        anchors.fill: parent
        contentHeight: contentItem.childrenRect.height
        boundsBehavior: (contentHeight > page.height) ?
                            Flickable.DragAndOvershootBounds :
                            Flickable.StopAtBounds
        /* Set the direction to workaround
           https://bugreports.qt-project.org/browse/QTBUG-31905 otherwise the UI
           might end up in a situation where scrolling doesn't work */
        flickableDirection: Flickable.VerticalFlick

        Column {
            id: lockArea
            anchors.left: parent.left
            anchors.right: parent.right

            SettingsListItems.Standard {
                id: fingerPrintToggle
                text: i18n.tr("Fingerprint")
                layout.subtitle.text: {
                    if (page.enrolledFingerprints === 0) {
                        return i18n.tr("No fingerprints set")
                    }
                    return ""
                }

                enabled: page.enrolledFingerprints > 0 && securityPrivacy.securityType !== LomiriSecurityPrivacyPanel.Swipe
                showDivider: false

                Switch {
                    checked: securityPrivacy.enableFingerprintIdentification
                    onClicked: securityPrivacy.enableFingerprintIdentification = !securityPrivacy.enableFingerprintIdentification
                }
            }

            SettingsListItems.SingleValue {
                id: fingerPrintHint
                visible: securityPrivacy.securityType === LomiriSecurityPrivacyPanel.Swipe
                layout.summary.text: i18n.tr("Fingerprint can only be used with passcode or password unlock method")
            }

            FingerprintsView {
                anchors.left: parent.left
                anchors.right: parent.right
                height: childrenRect.height
                sourcePage: page
                passcodeSet: securityPrivacy.securityType !== LomiriSecurityPrivacyPanel.Swipe
            }

        }
    }

    // This observer is used to decide whether or not to enabled Fingerprint ID
    // to be selected by the user as a security method.
    Observer {
        id: sizeObserver
        onFailed: {
            page.enrolledFingerprints = 0;
            _op = null;
        }
        onSucceeded: {
            page.enrolledFingerprints = result;
            _op = null;
        }
        onCanceled: {
            console.log('onCanceled')
            _op = null
        }

        function start () {
            if (Biometryd.available) {
                _op = Biometryd.defaultDevice.templateStore.size(user);
                _op.start(sizeObserver);
            }
        }

        function stop () {
            if (Biometryd.available && _op) {
                _op.cancel()
            }
        }

        property var _op: null

        Component.onDestruction: stop();
    }

    Connections {
        target: Biometryd
        function onAvailableChanged(available) {
            if (available)
                sizeObserver.start();
        }
    }

    User {
        id: user
        uid: LomiriSettingsFingerprint.uid
    }
}
