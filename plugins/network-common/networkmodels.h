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

#ifndef LSS_NETWORK_MODELS_H
#define LSS_NETWORK_MODELS_H

#include <QAbstractListModel>
#include <QString>
#include <QVariantList>
#include <QVector>

/* The saved connection profiles of one kind ("wifi": saved Wi-Fi networks,
 * not hotspots; "ethernet"; "gsm": mobile data), in use first, then those a
 * device can use now (in range), then by last use. */
class ConnectionsModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QString type READ type WRITE setType NOTIFY typeChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    enum Roles {
        UuidRole = Qt::UserRole + 1,
        NameRole,
        ActiveRole,
        AvailableRole,
        LastUsedRole,
    };

    explicit ConnectionsModel(QObject *parent = nullptr);

    QString type() const { return m_type; }
    void setType(const QString &type);
    int count() const { return m_rows.size(); }

    QHash<int, QByteArray> roleNames() const override;
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    // A row's roles as a map, as ListModel.get().
    Q_INVOKABLE QVariantMap get(int row) const;

Q_SIGNALS:
    void typeChanged();
    void countChanged();

private:
    struct Row {
        QString uuid;
        QString name;
        bool active;
        bool available;
        qint64 lastUsed;
        bool operator==(const Row &o) const
        {
            return uuid == o.uuid && name == o.name && active == o.active && available == o.available
                   && lastUsed == o.lastUsed;
        }
    };

    void refresh();

    QString m_type;
    QVector<Row> m_rows;
};

/* The devices of one kind ("ethernet", "wifi", "gsm") NetworkManager manages,
 * with their status (NetworkClient::deviceStatus). */
class NetworkDevices : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString type READ type WRITE setType NOTIFY typeChanged)
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)
    Q_PROPERTY(bool present READ present NOTIFY devicesChanged)
    // Why there is no data: NetworkManager is not running.
    Q_PROPERTY(QString error READ error CONSTANT)

public:
    explicit NetworkDevices(QObject *parent = nullptr);

    QString type() const { return m_type; }
    void setType(const QString &type);
    QVariantList devices() const { return m_devices; }
    bool present() const { return !m_devices.isEmpty(); }
    QString error() const;

Q_SIGNALS:
    void typeChanged();
    void devicesChanged();

private:
    void refresh();

    QString m_type;
    QVariantList m_devices;
};

#endif
