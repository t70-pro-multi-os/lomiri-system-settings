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

#ifndef LSS_NETWORK_ZIPARCHIVE_H
#define LSS_NETWORK_ZIPARCHIVE_H

#include <QByteArray>
#include <QList>
#include <QPair>
#include <QString>

/* Zip archives of WireGuard configurations, as the WireGuard apps import
 * and export them: reading stored and deflated entries (zlib), writing
 * stored ones. Entries are small text files; anything over maxEntrySize is
 * skipped. */
namespace ZipArchive {

using Entry = QPair<QString, QByteArray>;

constexpr int maxEntrySize = 1 << 20;

// The entries of a zip archive (directories left out); ok false if it is
// not one.
QList<Entry> read(const QByteArray &zip, bool *ok);

// A zip archive of the entries, stored (not compressed).
QByteArray write(const QList<Entry> &entries);

}

#endif
