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
import QtMultimedia 5.12
import Lomiri.Components 1.3
import SystemSettings 1.0
import Lomiri.SystemSettings.Network 1.0

/* A WireGuard configuration's QR code from the camera, as the WireGuard
 * apps' "Scan from QR code": the viewfinder's frames (and, now and then, a
 * still picture, for cameras whose frames cannot be read back) go to zbar
 * until one holds a QR code; onFound(text) then gets its text. */
ItemPage {
    id: page
    objectName: "wireGuardQrScanPage"
    title: i18n.tr("Scan a QR Code")

    property var onFound
    property bool working: false
    property int tick: 0
    property bool found: false

    function finish(text) {
        if (found || text === "")
            return;
        found = true;
        camera.stop();
        var callback = onFound;
        pageStack.removePages(page);
        if (callback)
            callback(text);
    }

    QrDecoder {
        id: decoder
    }

    Camera {
        id: camera
        captureMode: Camera.CaptureStillImage
        flash.mode: Camera.FlashOff
        focus.focusMode: Camera.FocusContinuous
        imageCapture.onImageSaved: function(requestId, path) {
            page.working = false;
            page.finish(decoder.decode(path, true));
        }
        imageCapture.onCaptureFailed: function(requestId, message) {
            page.working = false;
        }
    }

    VideoOutput {
        id: viewfinder
        anchors { left: parent.left; right: parent.right; top: page.header.bottom; bottom: hint.top }
        source: camera
        autoOrientation: true
        fillMode: VideoOutput.PreserveAspectCrop
        clip: true

        Rectangle {
            anchors.centerIn: parent
            width: Math.min(parent.width, parent.height) * 0.7
            height: width
            color: "transparent"
            border.color: "white"
            border.width: units.dp(2)
            radius: units.gu(1)
        }
    }

    Timer {
        interval: 700
        repeat: true
        running: page.visible && !page.found && camera.cameraStatus === Camera.ActiveStatus
        onTriggered: {
            if (page.working)
                return;
            page.tick++;
            if (page.tick % 4 === 0 && camera.imageCapture.ready) {
                page.working = true;
                camera.imageCapture.captureToLocation(decoder.capturePath());
            } else {
                page.working = true;
                viewfinder.grabToImage(function(result) {
                    page.working = false;
                    page.finish(decoder.decodeGrab(result.image));
                });
            }
        }
    }

    Label {
        id: hint
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: units.gu(2) }
        text: camera.availability !== Camera.Available && camera.cameraStatus !== Camera.ActiveStatus
              ? i18n.tr("The camera is not available.")
              : i18n.tr("Point the camera at the QR code of the configuration. Tip: generate one with “qrencode -t ansiutf8 < tunnel.conf”.")
        wrapMode: Text.WordWrap
    }
}
