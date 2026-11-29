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

#include "ziparchive.h"

#include <QDateTime>

#include <zlib.h>

namespace {

quint32 u32(const QByteArray &d, int at)
{
    if (at < 0 || at + 4 > d.size())
        return 0;
    const auto *p = reinterpret_cast<const uchar *>(d.constData() + at);
    return quint32(p[0]) | quint32(p[1]) << 8 | quint32(p[2]) << 16 | quint32(p[3]) << 24;
}

quint16 u16(const QByteArray &d, int at)
{
    if (at < 0 || at + 2 > d.size())
        return 0;
    const auto *p = reinterpret_cast<const uchar *>(d.constData() + at);
    return quint16(p[0] | p[1] << 8);
}

void put16(QByteArray &d, quint16 v)
{
    d.append(char(v & 0xff));
    d.append(char(v >> 8));
}

void put32(QByteArray &d, quint32 v)
{
    put16(d, quint16(v & 0xffff));
    put16(d, quint16(v >> 16));
}

QByteArray inflateRaw(const QByteArray &data, int size)
{
    QByteArray out(size, Qt::Uninitialized);
    z_stream z = {};
    if (inflateInit2(&z, -MAX_WBITS) != Z_OK)
        return QByteArray();
    z.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(data.constData()));
    z.avail_in = uInt(data.size());
    z.next_out = reinterpret_cast<Bytef *>(out.data());
    z.avail_out = uInt(out.size());
    const int ret = inflate(&z, Z_FINISH);
    const bool ok = ret == Z_STREAM_END && int(z.total_out) == size;
    inflateEnd(&z);
    return ok ? out : QByteArray();
}

} // namespace

namespace ZipArchive {

QList<Entry> read(const QByteArray &zip, bool *ok)
{
    QList<Entry> entries;
    *ok = false;
    // The end of central directory record, within the last 64 KiB.
    int eocd = -1;
    for (int at = zip.size() - 22; at >= qMax(0, zip.size() - 22 - 65535); at--) {
        if (u32(zip, at) == 0x06054b50) {
            eocd = at;
            break;
        }
    }
    if (eocd < 0)
        return entries;
    const int count = u16(zip, eocd + 10);
    int at = int(u32(zip, eocd + 16));
    for (int i = 0; i < count && i < 1000; i++) {
        if (u32(zip, at) != 0x02014b50)
            return entries;
        const int method = u16(zip, at + 10);
        const quint32 crc = u32(zip, at + 16);
        const int compressed = int(u32(zip, at + 20));
        const int size = int(u32(zip, at + 24));
        const int nameLen = u16(zip, at + 28);
        const int extraLen = u16(zip, at + 30);
        const int commentLen = u16(zip, at + 32);
        const int local = int(u32(zip, at + 42));
        const QString name = QString::fromUtf8(zip.mid(at + 46, nameLen));
        at += 46 + nameLen + extraLen + commentLen;
        if (name.endsWith(QLatin1Char('/')) || size < 0 || size > maxEntrySize || compressed < 0
            || u32(zip, local) != 0x04034b50)
            continue;
        const int start = local + 30 + u16(zip, local + 26) + u16(zip, local + 28);
        if (start + compressed > zip.size())
            continue;
        const QByteArray raw = zip.mid(start, compressed);
        QByteArray data = method == 0 ? raw : method == 8 ? inflateRaw(raw, size) : QByteArray();
        if (data.size() != size)
            continue;
        if (crc32(0, reinterpret_cast<const Bytef *>(data.constData()), uInt(data.size())) != crc)
            continue;
        entries << Entry(name, data);
    }
    *ok = true;
    return entries;
}

QByteArray write(const QList<Entry> &entries)
{
    const QDateTime now = QDateTime::currentDateTime();
    const quint16 dosTime = quint16(now.time().hour() << 11 | now.time().minute() << 5 | now.time().second() / 2);
    const quint16 dosDate = quint16((qMax(1980, now.date().year()) - 1980) << 9 | now.date().month() << 5
                                    | now.date().day());
    QByteArray out, central;
    for (const Entry &e : entries) {
        const QByteArray name = e.first.toUtf8();
        const quint32 crc = crc32(0, reinterpret_cast<const Bytef *>(e.second.constData()), uInt(e.second.size()));
        const quint32 offset = quint32(out.size());
        put32(out, 0x04034b50);
        put16(out, 20);            // version needed
        put16(out, 0x0800);        // UTF-8 names
        put16(out, 0);             // stored
        put16(out, dosTime);
        put16(out, dosDate);
        put32(out, crc);
        put32(out, quint32(e.second.size()));
        put32(out, quint32(e.second.size()));
        put16(out, quint16(name.size()));
        put16(out, 0);
        out += name;
        out += e.second;

        put32(central, 0x02014b50);
        put16(central, 0x031e);    // made by: Unix, 3.0
        put16(central, 20);
        put16(central, 0x0800);
        put16(central, 0);
        put16(central, dosTime);
        put16(central, dosDate);
        put32(central, crc);
        put32(central, quint32(e.second.size()));
        put32(central, quint32(e.second.size()));
        put16(central, quint16(name.size()));
        put16(central, 0);         // extra
        put16(central, 0);         // comment
        put16(central, 0);         // disk
        put16(central, 0);         // internal attributes
        put32(central, quint32(0100600) << 16); // -rw------- : private keys
        put32(central, offset);
        central += name;
    }
    const quint32 centralOffset = quint32(out.size());
    out += central;
    put32(out, 0x06054b50);
    put16(out, 0);
    put16(out, 0);
    put16(out, quint16(entries.size()));
    put16(out, quint16(entries.size()));
    put32(out, quint32(central.size()));
    put32(out, centralOffset);
    put16(out, 0);
    return out;
}

}
