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

#ifndef LSS_NETWORK_LOGREADER_H
#define LSS_NETWORK_LOGREADER_H

#include <QObject>
#include <QString>
#include <QStringList>

/* A service's log since boot, as the WireGuard apps' log viewer: the
 * journal's lines of a systemd unit (NetworkManager, which runs WireGuard),
 * optionally only those naming one of some words, to read, copy and save to
 * Downloads. The user reads the journal as a member of systemd-journal or
 * adm, as phablet is. */
class LogReader : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString unit READ unit WRITE setUnit NOTIFY unitChanged)
    // Lines to keep: those naming one of these (case-insensitive); all if
    // empty.
    Q_PROPERTY(QStringList matches READ matches WRITE setMatches NOTIFY matchesChanged)
    Q_PROPERTY(QString text READ text NOTIFY textChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    explicit LogReader(QObject *parent = nullptr);

    QString unit() const { return m_unit; }
    void setUnit(const QString &unit);
    QStringList matches() const { return m_matches; }
    void setMatches(const QStringList &matches);
    QString text() const { return m_text; }
    bool busy() const { return m_busy; }

    Q_INVOKABLE void read();
    // The log as a text file in Downloads (name-YYYYMMDD-HHMMSS.txt); its
    // path, "" if it could not be written.
    Q_INVOKABLE QString save(const QString &name) const;

Q_SIGNALS:
    void unitChanged();
    void matchesChanged();
    void textChanged();
    void busyChanged();

private:
    QString m_unit = QStringLiteral("NetworkManager.service");
    QStringList m_matches;
    QString m_text;
    bool m_busy = false;
};

#endif
