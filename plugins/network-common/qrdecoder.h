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

#ifndef LSS_NETWORK_QRDECODER_H
#define LSS_NETWORK_QRDECODER_H

#include <QImage>
#include <QObject>
#include <QString>

/* QR codes in pictures, with zbar: a WireGuard configuration shown as a QR
 * code (`qrencode -t ansiutf8 < tunnel.conf`), from a picture chosen in
 * another app or one the camera page took. */
class QrDecoder : public QObject
{
    Q_OBJECT

public:
    explicit QrDecoder(QObject *parent = nullptr);

    // The text of the first QR code in the picture at path (a path or a
    // file:// URL), "" if none; removeAfter deletes the picture (the camera
    // page's captures).
    Q_INVOKABLE QString decode(const QString &path, bool removeAfter = false) const;
    // The text of the first QR code in an image (an ItemGrabResult's).
    Q_INVOKABLE QString decodeGrab(const QImage &image) const { return decodeImage(image); }
    // A new file for a camera capture, in the user's runtime directory.
    Q_INVOKABLE QString capturePath() const;

    static QString decodeImage(const QImage &image);
};

#endif
