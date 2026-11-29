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

#include <QDebug>

NetworkClient *NetworkClient::instance()
{
    static NetworkClient *client = new NetworkClient();
    return client;
}

NetworkClient::NetworkClient()
{
    m_changed.setSingleShot(true);
    m_changed.setInterval(0);
    QObject::connect(&m_changed, &QTimer::timeout, this, &NetworkClient::changed);

    GError *error = nullptr;
    m_client = nm_client_new(nullptr, &error);
    if (!m_client) {
        m_error = QString::fromUtf8(error ? error->message : "NetworkManager is not available");
        qWarning() << "network settings:" << m_error;
        g_clear_error(&error);
        return;
    }

    for (const char *signal : {"connection-added", "device-added", "active-connection-added"})
        g_signal_connect(m_client, signal, G_CALLBACK(onObjectAdded), this);
    for (const char *signal : {"connection-removed", "device-removed", "active-connection-removed"})
        g_signal_connect_swapped(m_client, signal, G_CALLBACK(onAnySignal), this);
    g_signal_connect(m_client, "notify", G_CALLBACK(onNotify), this);

    const GPtrArray *connections = nm_client_get_connections(m_client);
    for (guint i = 0; i < connections->len; i++)
        watchConnection(NM_REMOTE_CONNECTION(connections->pdata[i]));
    const GPtrArray *devices = nm_client_get_devices(m_client);
    for (guint i = 0; i < devices->len; i++)
        watchDevice(NM_DEVICE(devices->pdata[i]));
    const GPtrArray *active = nm_client_get_active_connections(m_client);
    for (guint i = 0; i < active->len; i++)
        watch(active->pdata[i]);
}

void NetworkClient::queueChanged()
{
    if (!m_changed.isActive())
        m_changed.start();
}

void NetworkClient::onAnySignal(gpointer self, gpointer)
{
    static_cast<NetworkClient *>(self)->queueChanged();
}

void NetworkClient::onNotify(GObject *object, GParamSpec *, gpointer self)
{
    auto client = static_cast<NetworkClient *>(self);
    // A device's IP configurations and access point are objects of their own
    // that change in place.
    if (NM_IS_DEVICE(object))
        client->watchDevice(NM_DEVICE(object));
    client->queueChanged();
}

void NetworkClient::onObjectAdded(GObject *, GObject *object, gpointer self)
{
    auto client = static_cast<NetworkClient *>(self);
    if (NM_IS_REMOTE_CONNECTION(object))
        client->watchConnection(NM_REMOTE_CONNECTION(object));
    else if (NM_IS_DEVICE(object))
        client->watchDevice(NM_DEVICE(object));
    else
        client->watch(object);
    client->queueChanged();
}

void NetworkClient::onWatchedGone(gpointer self, GObject *gone)
{
    static_cast<NetworkClient *>(self)->m_watched.remove(gone);
}

void NetworkClient::watch(gpointer object)
{
    if (!object || m_watched.contains(object))
        return;
    m_watched.insert(object);
    g_object_weak_ref(G_OBJECT(object), onWatchedGone, this);
    g_signal_connect(object, "notify", G_CALLBACK(onNotify), this);
}

void NetworkClient::watchConnection(NMRemoteConnection *connection)
{
    if (!connection || m_watched.contains(connection))
        return;
    watch(connection);
    // NMConnection::changed: the profile's settings were replaced.
    g_signal_connect_swapped(connection, "changed", G_CALLBACK(onAnySignal), this);
}

void NetworkClient::watchDevice(NMDevice *device)
{
    if (!device)
        return;
    watch(device);
    watch(nm_device_get_ip4_config(device));
    watch(nm_device_get_ip6_config(device));
    if (NM_IS_DEVICE_WIFI(device))
        watch(nm_device_wifi_get_active_access_point(NM_DEVICE_WIFI(device)));
}

NMRemoteConnection *NetworkClient::connectionByUuid(const QString &uuid) const
{
    if (!m_client || uuid.isEmpty())
        return nullptr;
    return nm_client_get_connection_by_uuid(m_client, uuid.toUtf8().constData());
}

NMActiveConnection *NetworkClient::activeConnection(const QString &uuid) const
{
    if (!m_client || uuid.isEmpty())
        return nullptr;
    const QByteArray id = uuid.toUtf8();
    const GPtrArray *active = nm_client_get_active_connections(m_client);
    for (guint i = 0; i < active->len; i++) {
        NMActiveConnection *ac = NM_ACTIVE_CONNECTION(active->pdata[i]);
        if (g_strcmp0(nm_active_connection_get_uuid(ac), id.constData()) == 0)
            return ac;
    }
    return nullptr;
}

NMDevice *NetworkClient::deviceOf(const QString &uuid) const
{
    NMActiveConnection *ac = activeConnection(uuid);
    if (!ac)
        return nullptr;
    const GPtrArray *devices = nm_active_connection_get_devices(ac);
    return devices && devices->len ? NM_DEVICE(devices->pdata[0]) : nullptr;
}

bool NetworkClient::isAvailable(const QString &uuid) const
{
    if (!m_client || uuid.isEmpty())
        return false;
    const QByteArray id = uuid.toUtf8();
    const GPtrArray *devices = nm_client_get_devices(m_client);
    for (guint i = 0; i < devices->len; i++) {
        const GPtrArray *available = nm_device_get_available_connections(NM_DEVICE(devices->pdata[i]));
        for (guint j = 0; available && j < available->len; j++) {
            if (g_strcmp0(nm_connection_get_uuid(NM_CONNECTION(available->pdata[j])), id.constData()) == 0)
                return true;
        }
    }
    return false;
}

QString NetworkClient::kind(NMConnection *connection)
{
    const char *type = connection ? nm_connection_get_connection_type(connection) : nullptr;
    if (g_strcmp0(type, NM_SETTING_WIRELESS_SETTING_NAME) == 0)
        return QStringLiteral("wifi");
    if (g_strcmp0(type, NM_SETTING_WIRED_SETTING_NAME) == 0)
        return QStringLiteral("ethernet");
    if (g_strcmp0(type, NM_SETTING_GSM_SETTING_NAME) == 0)
        return QStringLiteral("gsm");
    if (g_strcmp0(type, NM_SETTING_WIREGUARD_SETTING_NAME) == 0)
        return QStringLiteral("wireguard");
    return QStringLiteral("other");
}

QString NetworkClient::kind(NMDevice *device)
{
    switch (device ? nm_device_get_device_type(device) : NM_DEVICE_TYPE_UNKNOWN) {
    case NM_DEVICE_TYPE_WIFI:
        return QStringLiteral("wifi");
    case NM_DEVICE_TYPE_ETHERNET:
        return QStringLiteral("ethernet");
    case NM_DEVICE_TYPE_MODEM:
        return QStringLiteral("gsm");
    default:
        return QStringLiteral("other");
    }
}

QString NetworkClient::displayName(NMConnection *connection)
{
    if (!connection)
        return QString();
    NMSettingWireless *wifi = nm_connection_get_setting_wireless(connection);
    if (wifi) {
        GBytes *ssid = nm_setting_wireless_get_ssid(wifi);
        if (ssid) {
            gsize len = 0;
            auto data = static_cast<const guint8 *>(g_bytes_get_data(ssid, &len));
            char *utf8 = nm_utils_ssid_to_utf8(data, len);
            QString name = QString::fromUtf8(utf8);
            g_free(utf8);
            if (!name.isEmpty())
                return name;
        }
    }
    return QString::fromUtf8(nm_connection_get_id(connection));
}

static QString stateName(NMDeviceState state)
{
    switch (state) {
    case NM_DEVICE_STATE_ACTIVATED:
        return QStringLiteral("connected");
    case NM_DEVICE_STATE_PREPARE:
    case NM_DEVICE_STATE_CONFIG:
    case NM_DEVICE_STATE_NEED_AUTH:
    case NM_DEVICE_STATE_IP_CONFIG:
    case NM_DEVICE_STATE_IP_CHECK:
    case NM_DEVICE_STATE_SECONDARIES:
        return QStringLiteral("connecting");
    case NM_DEVICE_STATE_DEACTIVATING:
        return QStringLiteral("deactivating");
    case NM_DEVICE_STATE_FAILED:
        return QStringLiteral("failed");
    case NM_DEVICE_STATE_DISCONNECTED:
        return QStringLiteral("disconnected");
    case NM_DEVICE_STATE_UNMANAGED:
        return QStringLiteral("unmanaged");
    default:
        return QStringLiteral("unavailable");
    }
}

static QString security(NMAccessPoint *ap)
{
    const NM80211ApSecurityFlags rsn = nm_access_point_get_rsn_flags(ap);
    const NM80211ApSecurityFlags wpa = nm_access_point_get_wpa_flags(ap);
    if (rsn & NM_802_11_AP_SEC_KEY_MGMT_EAP_SUITE_B_192)
        return QStringLiteral("wpa3-enterprise");
    if (rsn & NM_802_11_AP_SEC_KEY_MGMT_SAE)
        return (rsn & NM_802_11_AP_SEC_KEY_MGMT_PSK) ? QStringLiteral("wpa2-wpa3") : QStringLiteral("wpa3");
    if (rsn & NM_802_11_AP_SEC_KEY_MGMT_802_1X)
        return QStringLiteral("wpa2-enterprise");
    if (rsn & NM_802_11_AP_SEC_KEY_MGMT_PSK)
        return QStringLiteral("wpa2");
    if (rsn & NM_802_11_AP_SEC_KEY_MGMT_OWE)
        return QStringLiteral("owe");
    if (wpa & NM_802_11_AP_SEC_KEY_MGMT_802_1X)
        return QStringLiteral("wpa-enterprise");
    if (wpa & NM_802_11_AP_SEC_KEY_MGMT_PSK)
        return QStringLiteral("wpa");
    if (nm_access_point_get_flags(ap) & NM_802_11_AP_FLAGS_PRIVACY)
        return QStringLiteral("wep");
    return QStringLiteral("open");
}

static void addIpConfig(QVariantMap &status, NMIPConfig *config, bool v4)
{
    QStringList addresses;
    QStringList dns;
    if (config) {
        const GPtrArray *list = nm_ip_config_get_addresses(config);
        for (guint i = 0; list && i < list->len; i++) {
            NMIPAddress *address = static_cast<NMIPAddress *>(list->pdata[i]);
            addresses << QStringLiteral("%1/%2").arg(QString::fromUtf8(nm_ip_address_get_address(address)))
                                                .arg(nm_ip_address_get_prefix(address));
        }
        const char *const *servers = nm_ip_config_get_nameservers(config);
        for (int i = 0; servers && servers[i]; i++)
            dns << QString::fromUtf8(servers[i]);
    }
    status[v4 ? QStringLiteral("ipv4") : QStringLiteral("ipv6")] = addresses;
    status[v4 ? QStringLiteral("gateway") : QStringLiteral("gateway6")] =
        config ? QString::fromUtf8(nm_ip_config_get_gateway(config)) : QString();
    QStringList all = status.value(QStringLiteral("dns")).toStringList();
    all << dns;
    status[QStringLiteral("dns")] = all;
}

QVariantMap NetworkClient::deviceStatus(NMDevice *device)
{
    QVariantMap status;
    if (!device)
        return status;
    const NMDeviceState state = nm_device_get_state(device);
    status[QStringLiteral("path")] = QString::fromUtf8(nm_object_get_path(NM_OBJECT(device)));
    status[QStringLiteral("iface")] = QString::fromUtf8(nm_device_get_iface(device));
    status[QStringLiteral("state")] = stateName(state);
    status[QStringLiteral("hwAddress")] = QString::fromUtf8(nm_device_get_hw_address(device));
    status[QStringLiteral("dns")] = QStringList();
    const bool up = state == NM_DEVICE_STATE_ACTIVATED;
    addIpConfig(status, up ? nm_device_get_ip4_config(device) : nullptr, true);
    addIpConfig(status, up ? nm_device_get_ip6_config(device) : nullptr, false);

    NMActiveConnection *ac = nm_device_get_active_connection(device);
    status[QStringLiteral("connectionUuid")] = ac ? QString::fromUtf8(nm_active_connection_get_uuid(ac)) : QString();
    NMRemoteConnection *profile = ac ? nm_active_connection_get_connection(ac) : nullptr;
    status[QStringLiteral("connectionName")] = profile ? displayName(NM_CONNECTION(profile))
                                                       : (ac ? QString::fromUtf8(nm_active_connection_get_id(ac)) : QString());
    QStringList available;
    const GPtrArray *list = nm_device_get_available_connections(device);
    for (guint i = 0; list && i < list->len; i++)
        available << QString::fromUtf8(nm_connection_get_uuid(NM_CONNECTION(list->pdata[i])));
    status[QStringLiteral("availableUuids")] = available;

    if (NM_IS_DEVICE_ETHERNET(device)) {
        NMDeviceEthernet *ethernet = NM_DEVICE_ETHERNET(device);
        status[QStringLiteral("carrier")] = bool(nm_device_ethernet_get_carrier(ethernet));
        status[QStringLiteral("speed")] = uint(nm_device_ethernet_get_speed(ethernet));
    } else if (NM_IS_DEVICE_WIFI(device)) {
        NMDeviceWifi *wifi = NM_DEVICE_WIFI(device);
        status[QStringLiteral("bitrate")] = uint(nm_device_wifi_get_bitrate(wifi) / 1000);
        NMAccessPoint *ap = nm_device_wifi_get_active_access_point(wifi);
        if (ap) {
            GBytes *ssid = nm_access_point_get_ssid(ap);
            if (ssid) {
                gsize len = 0;
                auto data = static_cast<const guint8 *>(g_bytes_get_data(ssid, &len));
                char *utf8 = nm_utils_ssid_to_utf8(data, len);
                status[QStringLiteral("ssid")] = QString::fromUtf8(utf8);
                g_free(utf8);
            }
            status[QStringLiteral("strength")] = uint(nm_access_point_get_strength(ap));
            status[QStringLiteral("frequency")] = uint(nm_access_point_get_frequency(ap));
            status[QStringLiteral("security")] = security(ap);
        }
    }
    return status;
}
