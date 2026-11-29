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

#include "networkclient.h"
#include "networkmodels.h"

#include <algorithm>

ConnectionsModel::ConnectionsModel(QObject *parent)
    : QAbstractListModel(parent)
{
    QObject::connect(NetworkClient::instance(), &NetworkClient::changed, this, &ConnectionsModel::refresh);
}

void ConnectionsModel::setType(const QString &type)
{
    if (type == m_type)
        return;
    m_type = type;
    Q_EMIT typeChanged();
    refresh();
}

QHash<int, QByteArray> ConnectionsModel::roleNames() const
{
    return {
        {UuidRole, "uuid"},
        {NameRole, "name"},
        {ActiveRole, "active"},
        {AvailableRole, "available"},
        {LastUsedRole, "lastUsed"},
    };
}

int ConnectionsModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant ConnectionsModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size())
        return QVariant();
    const Row &row = m_rows.at(index.row());
    switch (role) {
    case UuidRole:
        return row.uuid;
    case NameRole:
        return row.name;
    case ActiveRole:
        return row.active;
    case AvailableRole:
        return row.available;
    case LastUsedRole:
        return row.lastUsed;
    default:
        return QVariant();
    }
}

QVariantMap ConnectionsModel::get(int row) const
{
    QVariantMap map;
    if (row < 0 || row >= m_rows.size())
        return map;
    const QHash<int, QByteArray> roles = roleNames();
    for (auto it = roles.constBegin(); it != roles.constEnd(); ++it)
        map.insert(QString::fromLatin1(it.value()), data(index(row), it.key()));
    return map;
}

void ConnectionsModel::refresh()
{
    NetworkClient *nc = NetworkClient::instance();
    QVector<Row> rows;
    if (nc->client() && !m_type.isEmpty()) {
        const GPtrArray *connections = nm_client_get_connections(nc->client());
        for (guint i = 0; i < connections->len; i++) {
            NMConnection *c = NM_CONNECTION(connections->pdata[i]);
            if (NetworkClient::kind(c) != m_type)
                continue;
            NMSettingWireless *wifi = nm_connection_get_setting_wireless(c);
            const char *mode = wifi ? nm_setting_wireless_get_mode(wifi) : nullptr;
            if (mode && g_strcmp0(mode, NM_SETTING_WIRELESS_MODE_INFRA) != 0)
                continue; // the hotspot and ad-hoc networks are not saved networks
            const QString uuid = QString::fromUtf8(nm_connection_get_uuid(c));
            NMSettingConnection *s_con = nm_connection_get_setting_connection(c);
            NMActiveConnection *ac = nc->activeConnection(uuid);
            rows.append(Row{uuid, NetworkClient::displayName(c),
                            ac && nm_active_connection_get_state(ac) == NM_ACTIVE_CONNECTION_STATE_ACTIVATED,
                            nc->isAvailable(uuid),
                            s_con ? qint64(nm_setting_connection_get_timestamp(s_con)) : 0});
        }
        std::stable_sort(rows.begin(), rows.end(), [](const Row &a, const Row &b) {
            if (a.active != b.active)
                return a.active;
            if (a.available != b.available)
                return a.available;
            if (a.lastUsed != b.lastUsed)
                return a.lastUsed > b.lastUsed;
            return a.name.localeAwareCompare(b.name) < 0;
        });
    }
    if (rows == m_rows)
        return;
    bool sameOrder = rows.size() == m_rows.size();
    for (int i = 0; sameOrder && i < rows.size(); i++)
        sameOrder = rows.at(i).uuid == m_rows.at(i).uuid;
    if (sameOrder) {
        m_rows = rows;
        Q_EMIT dataChanged(index(0), index(m_rows.size() - 1));
        return;
    }
    const int before = m_rows.size();
    beginResetModel();
    m_rows = rows;
    endResetModel();
    if (before != m_rows.size())
        Q_EMIT countChanged();
}

NetworkDevices::NetworkDevices(QObject *parent)
    : QObject(parent)
{
    QObject::connect(NetworkClient::instance(), &NetworkClient::changed, this, &NetworkDevices::refresh);
}

QString NetworkDevices::error() const
{
    return NetworkClient::instance()->error();
}

void NetworkDevices::setType(const QString &type)
{
    if (type == m_type)
        return;
    m_type = type;
    Q_EMIT typeChanged();
    refresh();
}

void NetworkDevices::refresh()
{
    NetworkClient *nc = NetworkClient::instance();
    QVariantList devices;
    if (nc->client() && !m_type.isEmpty()) {
        const GPtrArray *list = nm_client_get_devices(nc->client());
        for (guint i = 0; i < list->len; i++) {
            NMDevice *device = NM_DEVICE(list->pdata[i]);
            // Devices NetworkManager leaves alone (the USB gadget's usb0)
            // are not network connections of the tablet's.
            if (NetworkClient::kind(device) != m_type || !nm_device_get_managed(device)
                || nm_device_get_state(device) == NM_DEVICE_STATE_UNMANAGED)
                continue;
            devices << NetworkClient::deviceStatus(device);
        }
    }
    if (devices != m_devices) {
        m_devices = devices;
        Q_EMIT devicesChanged();
    }
}
