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

#include "qrdecoder.h"

#include <QFile>
#include <QImageReader>
#include <QStandardPaths>
#include <QUrl>
#include <QUuid>

#include <cstring>

#include <zbar.h>

// zbar.h puts its C API in namespace zbar when included from C++.
using namespace zbar;

QrDecoder::QrDecoder(QObject *parent)
    : QObject(parent)
{
}

QString QrDecoder::decodeImage(const QImage &source)
{
    if (source.isNull())
        return QString();
    QImage image = source;
    // Camera pictures are large; a QR code of a WireGuard configuration
    // still has modules of several pixels at this size.
    if (image.width() > 1600 || image.height() > 1600)
        image = image.scaled(1600, 1600, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    image = image.convertToFormat(QImage::Format_Grayscale8);
    const int w = image.width(), h = image.height();
    QByteArray pixels(w * h, Qt::Uninitialized);
    for (int y = 0; y < h; y++)
        memcpy(pixels.data() + y * w, image.constScanLine(y), size_t(w));

    zbar_image_scanner_t *scanner = zbar_image_scanner_create();
    zbar_image_scanner_set_config(scanner, ZBAR_NONE, ZBAR_CFG_ENABLE, 0);
    zbar_image_scanner_set_config(scanner, ZBAR_QRCODE, ZBAR_CFG_ENABLE, 1);
    zbar_image_t *zimage = zbar_image_create();
    zbar_image_set_format(zimage, zbar_fourcc('Y', '8', '0', '0'));
    zbar_image_set_size(zimage, unsigned(w), unsigned(h));
    zbar_image_set_data(zimage, pixels.constData(), unsigned(pixels.size()), nullptr);
    QString text;
    if (zbar_scan_image(scanner, zimage) > 0) {
        for (const zbar_symbol_t *s = zbar_image_first_symbol(zimage); s; s = zbar_symbol_next(s)) {
            if (zbar_symbol_get_type(s) == ZBAR_QRCODE) {
                text = QString::fromUtf8(zbar_symbol_get_data(s), int(zbar_symbol_get_data_length(s)));
                break;
            }
        }
    }
    zbar_image_destroy(zimage);
    zbar_image_scanner_destroy(scanner);
    return text;
}

QString QrDecoder::decode(const QString &path, bool removeAfter) const
{
    const QString file = path.startsWith(QLatin1String("file:")) ? QUrl(path).toLocalFile() : path;
    QImageReader reader(file);
    reader.setAutoTransform(true);
    const QString text = decodeImage(reader.read());
    if (removeAfter)
        QFile::remove(file);
    return text;
}

QString QrDecoder::capturePath() const
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    if (dir.isEmpty())
        dir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    return dir + QStringLiteral("/lss-qr-%1.jpg").arg(QUuid::createUuid().toString(QUuid::Id128));
}
