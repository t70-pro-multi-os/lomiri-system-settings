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
#include "networkconnection.h"

#include <sys/socket.h>

#include <QDebug>
#include <QPointer>

#include <memory>

namespace {

enum Follow { Nothing = 0, Reapply = 1, Reconnect = 2 };

QString message(GError *error)
{
    return QString::fromUtf8(error && error->message ? error->message : "unknown error");
}

} // namespace

struct NetworkConnection::Pending {
    QPointer<NetworkConnection> self;
    int follow = Nothing;
    bool reportApplied = true;
};

NetworkConnection::NetworkConnection(QObject *parent)
    : QObject(parent)
{
    QObject::connect(NetworkClient::instance(), &NetworkClient::changed, this, &NetworkConnection::refresh);
}

void NetworkConnection::setUuid(const QString &uuid)
{
    if (uuid == m_uuid)
        return;
    m_uuid = uuid;
    if (!m_password.isEmpty()) {
        m_password.clear();
        Q_EMIT passwordChanged();
    }
    Q_EMIT uuidChanged();
    refresh();
}

void NetworkConnection::refresh()
{
    const QVariantMap settings = readSettings();
    if (settings != m_settings) {
        m_settings = settings;
        Q_EMIT settingsChanged();
    }
    Q_EMIT changed();
}

static NMRemoteConnection *profile(const QString &uuid)
{
    return NetworkClient::instance()->connectionByUuid(uuid);
}

bool NetworkConnection::valid() const
{
    return profile(m_uuid) != nullptr;
}

QString NetworkConnection::name() const
{
    NMRemoteConnection *c = profile(m_uuid);
    return c ? NetworkClient::displayName(NM_CONNECTION(c)) : QString();
}

QString NetworkConnection::type() const
{
    NMRemoteConnection *c = profile(m_uuid);
    return c ? NetworkClient::kind(NM_CONNECTION(c)) : QString();
}

QString NetworkConnection::state() const
{
    NMActiveConnection *ac = NetworkClient::instance()->activeConnection(m_uuid);
    switch (ac ? nm_active_connection_get_state(ac) : NM_ACTIVE_CONNECTION_STATE_UNKNOWN) {
    case NM_ACTIVE_CONNECTION_STATE_ACTIVATED:
        return QStringLiteral("connected");
    case NM_ACTIVE_CONNECTION_STATE_ACTIVATING:
        return QStringLiteral("connecting");
    case NM_ACTIVE_CONNECTION_STATE_DEACTIVATING:
        return QStringLiteral("deactivating");
    default:
        return QString();
    }
}

bool NetworkConnection::active() const
{
    return state() == QLatin1String("connected");
}

bool NetworkConnection::available() const
{
    return NetworkClient::instance()->isAvailable(m_uuid);
}

qint64 NetworkConnection::lastUsed() const
{
    NMRemoteConnection *c = profile(m_uuid);
    NMSettingConnection *s_con = c ? nm_connection_get_setting_connection(NM_CONNECTION(c)) : nullptr;
    return s_con ? qint64(nm_setting_connection_get_timestamp(s_con)) : 0;
}

bool NetworkConnection::secured() const
{
    NMRemoteConnection *c = profile(m_uuid);
    return c && nm_connection_get_setting_wireless_security(NM_CONNECTION(c));
}

QVariantMap NetworkConnection::status() const
{
    if (state().isEmpty())
        return QVariantMap();
    return NetworkClient::deviceStatus(NetworkClient::instance()->deviceOf(m_uuid));
}

static QStringList dnsServers(NMSettingIPConfig *ip)
{
    QStringList servers;
    for (guint i = 0; ip && i < nm_setting_ip_config_get_num_dns(ip); i++)
        servers << QString::fromUtf8(nm_setting_ip_config_get_dns(ip, int(i)));
    return servers;
}

QVariantMap NetworkConnection::readSettings() const
{
    QVariantMap settings;
    NMRemoteConnection *remote = profile(m_uuid);
    if (!remote)
        return settings;
    NMConnection *c = NM_CONNECTION(remote);

    NMSettingConnection *s_con = nm_connection_get_setting_connection(c);
    settings[QStringLiteral("autoconnect")] = bool(s_con && nm_setting_connection_get_autoconnect(s_con));
    switch (s_con ? nm_setting_connection_get_metered(s_con) : NM_METERED_UNKNOWN) {
    case NM_METERED_YES:
        settings[QStringLiteral("metered")] = QStringLiteral("yes");
        break;
    case NM_METERED_NO:
        settings[QStringLiteral("metered")] = QStringLiteral("no");
        break;
    default:
        settings[QStringLiteral("metered")] = QStringLiteral("auto");
    }

    NMSettingWireless *s_wifi = nm_connection_get_setting_wireless(c);
    if (s_wifi) {
        const char *cloned = nm_setting_wireless_get_cloned_mac_address(s_wifi);
        settings[QStringLiteral("mac")] = (g_strcmp0(cloned, "stable") == 0 || g_strcmp0(cloned, "random") == 0)
                                              ? QStringLiteral("random") : QStringLiteral("device");
    }

    NMSettingIPConfig *s_ip4 = nm_connection_get_setting_ip4_config(c);
    NMSettingIPConfig *s_ip6 = nm_connection_get_setting_ip6_config(c);
    const char *method = s_ip4 ? nm_setting_ip_config_get_method(s_ip4) : nullptr;
    if (g_strcmp0(method, NM_SETTING_IP4_CONFIG_METHOD_AUTO) == 0)
        settings[QStringLiteral("ipMethod")] = QStringLiteral("dhcp");
    else if (g_strcmp0(method, NM_SETTING_IP4_CONFIG_METHOD_MANUAL) == 0)
        settings[QStringLiteral("ipMethod")] = QStringLiteral("static");
    else
        settings[QStringLiteral("ipMethod")] = QStringLiteral("other");
    NMIPAddress *address = (s_ip4 && nm_setting_ip_config_get_num_addresses(s_ip4))
                               ? nm_setting_ip_config_get_address(s_ip4, 0) : nullptr;
    settings[QStringLiteral("address")] = address ? QString::fromUtf8(nm_ip_address_get_address(address)) : QString();
    settings[QStringLiteral("prefix")] = address ? int(nm_ip_address_get_prefix(address)) : 24;
    settings[QStringLiteral("gateway")] = s_ip4 ? QString::fromUtf8(nm_setting_ip_config_get_gateway(s_ip4)) : QString();

    const QStringList servers = dnsServers(s_ip4) + dnsServers(s_ip6);
    settings[QStringLiteral("dns")] = servers;
    const bool ignoreAuto = s_ip4 && nm_setting_ip_config_get_ignore_auto_dns(s_ip4);
    settings[QStringLiteral("dnsMode")] = (ignoreAuto || g_strcmp0(method, NM_SETTING_IP4_CONFIG_METHOD_MANUAL) == 0)
                                              && !servers.isEmpty()
                                              ? QStringLiteral("custom") : QStringLiteral("auto");
    return settings;
}

bool NetworkConnection::isAddress(const QString &text, int family) const
{
    const QByteArray ip = text.trimmed().toUtf8();
    if (ip.isEmpty())
        return false;
    const int af = family == 4 ? AF_INET : family == 6 ? AF_INET6 : AF_UNSPEC;
    return nm_utils_ipaddr_valid(af, ip.constData());
}

void NetworkConnection::setBusy(bool busy)
{
    if (busy != m_busy) {
        m_busy = busy;
        Q_EMIT busyChanged();
    }
}

void NetworkConnection::setError(const QString &error)
{
    if (error != m_error) {
        m_error = error;
        Q_EMIT errorChanged();
    }
}

void NetworkConnection::finish(bool ok, const QString &error)
{
    setBusy(false);
    setError(ok ? QString() : error);
    Q_EMIT applied(ok, error);
}

static NMSettingIPConfig *ipSetting(NMConnection *c, bool v4)
{
    NMSettingIPConfig *s = v4 ? nm_connection_get_setting_ip4_config(c) : nm_connection_get_setting_ip6_config(c);
    if (!s && v4) {
        s = NM_SETTING_IP_CONFIG(nm_setting_ip4_config_new());
        nm_connection_add_setting(c, NM_SETTING(s));
    }
    return s;
}

bool NetworkConnection::apply(const QVariantMap &values)
{
    NMRemoteConnection *remote = profile(m_uuid);
    if (!remote || m_busy) {
        setError(remote ? QStringLiteral("busy") : QStringLiteral("gone"));
        return false;
    }
    std::unique_ptr<NMConnection, decltype(&g_object_unref)> copy(
        nm_simple_connection_new_clone(NM_CONNECTION(remote)), g_object_unref);
    NMConnection *c = copy.get();
    int follow = Nothing;

    NMSettingConnection *s_con = nm_connection_get_setting_connection(c);
    if (values.contains(QStringLiteral("autoconnect")))
        g_object_set(s_con, NM_SETTING_CONNECTION_AUTOCONNECT, gboolean(values.value(QStringLiteral("autoconnect")).toBool()), nullptr);

    if (values.contains(QStringLiteral("metered"))) {
        const QString metered = values.value(QStringLiteral("metered")).toString();
        const NMMetered value = metered == QLatin1String("yes") ? NM_METERED_YES
                              : metered == QLatin1String("no") ? NM_METERED_NO : NM_METERED_UNKNOWN;
        if (value != nm_setting_connection_get_metered(s_con)) {
            g_object_set(s_con, NM_SETTING_CONNECTION_METERED, int(value), nullptr);
            follow = qMax(follow, int(Reapply));
        }
    }

    NMSettingWireless *s_wifi = nm_connection_get_setting_wireless(c);
    if (s_wifi && values.contains(QStringLiteral("mac"))) {
        // As Android: a random address of the network's own, the same each
        // time ("stable"), or the device's address.
        const char *cloned = values.value(QStringLiteral("mac")).toString() == QLatin1String("random")
                                 ? "stable" : "permanent";
        if (g_strcmp0(cloned, nm_setting_wireless_get_cloned_mac_address(s_wifi)) != 0) {
            g_object_set(s_wifi, NM_SETTING_WIRELESS_CLONED_MAC_ADDRESS, cloned, nullptr);
            follow = Reconnect;
        }
    }

    NMSettingIPConfig *s_ip4 = ipSetting(c, true);
    NMSettingIPConfig *s_ip6 = ipSetting(c, false);
    if (values.contains(QStringLiteral("ipMethod"))) {
        if (values.value(QStringLiteral("ipMethod")).toString() == QLatin1String("static")) {
            const QString address = values.value(QStringLiteral("address")).toString().trimmed();
            bool prefixOk = false;
            const int prefix = values.value(QStringLiteral("prefix")).toString().trimmed().toInt(&prefixOk);
            const QString gateway = values.value(QStringLiteral("gateway")).toString().trimmed();
            if (!isAddress(address, 4)) {
                setError(QStringLiteral("address"));
                return false;
            }
            if (!prefixOk || prefix < 1 || prefix > 32) {
                setError(QStringLiteral("prefix"));
                return false;
            }
            if (!gateway.isEmpty() && !isAddress(gateway, 4)) {
                setError(QStringLiteral("gateway"));
                return false;
            }
            GError *error = nullptr;
            NMIPAddress *ip = nm_ip_address_new(AF_INET, address.toUtf8().constData(), guint(prefix), &error);
            if (!ip) {
                setError(QStringLiteral("address"));
                g_clear_error(&error);
                return false;
            }
            nm_setting_ip_config_clear_addresses(s_ip4);
            nm_setting_ip_config_add_address(s_ip4, ip);
            nm_ip_address_unref(ip);
            g_object_set(s_ip4,
                         NM_SETTING_IP_CONFIG_METHOD, NM_SETTING_IP4_CONFIG_METHOD_MANUAL,
                         NM_SETTING_IP_CONFIG_GATEWAY, gateway.isEmpty() ? nullptr : gateway.toUtf8().constData(),
                         nullptr);
        } else {
            nm_setting_ip_config_clear_addresses(s_ip4);
            g_object_set(s_ip4,
                         NM_SETTING_IP_CONFIG_METHOD, NM_SETTING_IP4_CONFIG_METHOD_AUTO,
                         NM_SETTING_IP_CONFIG_GATEWAY, nullptr,
                         nullptr);
        }
        follow = qMax(follow, int(Reapply));
    }

    if (values.contains(QStringLiteral("dnsMode"))) {
        const bool custom = values.value(QStringLiteral("dnsMode")).toString() == QLatin1String("custom");
        const bool isStatic = g_strcmp0(nm_setting_ip_config_get_method(s_ip4), NM_SETTING_IP4_CONFIG_METHOD_MANUAL) == 0;
        QStringList servers;
        for (const QVariant &v : values.value(QStringLiteral("dns")).toList()) {
            const QString server = v.toString().trimmed();
            if (server.isEmpty())
                continue;
            if (!isAddress(server)) {
                setError(QStringLiteral("dns"));
                return false;
            }
            servers << server;
        }
        if (custom && servers.isEmpty() && !isStatic) {
            setError(QStringLiteral("dns"));
            return false;
        }
        const char *method6 = s_ip6 ? nm_setting_ip_config_get_method(s_ip6) : nullptr;
        const bool ipv6Off = !s_ip6 || g_strcmp0(method6, NM_SETTING_IP6_CONFIG_METHOD_IGNORE) == 0
                             || g_strcmp0(method6, NM_SETTING_IP6_CONFIG_METHOD_DISABLED) == 0;
        nm_setting_ip_config_clear_dns(s_ip4);
        if (s_ip6)
            nm_setting_ip_config_clear_dns(s_ip6);
        if (custom) {
            for (const QString &server : servers) {
                const QByteArray s = server.toUtf8();
                if (isAddress(server, 4)) {
                    nm_setting_ip_config_add_dns(s_ip4, s.constData());
                } else if (ipv6Off) {
                    setError(QStringLiteral("ipv6off"));
                    return false;
                } else {
                    nm_setting_ip_config_add_dns(s_ip6, s.constData());
                }
            }
        }
        g_object_set(s_ip4, NM_SETTING_IP_CONFIG_IGNORE_AUTO_DNS, gboolean(custom), nullptr);
        if (s_ip6 && !ipv6Off)
            g_object_set(s_ip6, NM_SETTING_IP_CONFIG_IGNORE_AUTO_DNS, gboolean(custom), nullptr);
        follow = qMax(follow, int(Reapply));
    }

    GError *error = nullptr;
    if (!nm_connection_normalize(c, nullptr, nullptr, &error)) {
        setError(message(error));
        g_clear_error(&error);
        return false;
    }

    // Secrets stay out: NetworkManager keeps the saved ones when an update
    // carries none.
    GVariant *dict = nm_connection_to_dbus(c, NM_CONNECTION_SERIALIZE_NO_SECRETS);
    auto pending = new Pending{this, follow, true};
    setBusy(true);
    setError(QString());
    nm_remote_connection_update2(
        remote, dict, NM_SETTINGS_UPDATE2_FLAG_TO_DISK, nullptr, nullptr,
        [](GObject *source, GAsyncResult *result, gpointer data) {
            std::unique_ptr<Pending> p(static_cast<Pending *>(data));
            GError *error = nullptr;
            GVariant *ret = nm_remote_connection_update2_finish(NM_REMOTE_CONNECTION(source), result, &error);
            if (ret)
                g_variant_unref(ret);
            if (p->self) {
                if (ret)
                    p->self->afterUpdate(p->follow);
                else
                    p->self->finish(false, message(error));
            }
            g_clear_error(&error);
        },
        pending);
    return true;
}

void NetworkConnection::afterUpdate(int follow)
{
    NMDevice *device = NetworkClient::instance()->deviceOf(m_uuid);
    if (follow == Nothing || !device) {
        finish(true, QString());
        return;
    }
    if (follow == Reconnect) {
        activate(true);
        return;
    }
    // Reapply with no connection: the device takes the profile's current
    // settings without reconnecting.
    nm_device_reapply_async(
        device, nullptr, 0, 0, nullptr,
        [](GObject *source, GAsyncResult *result, gpointer data) {
            std::unique_ptr<Pending> p(static_cast<Pending *>(data));
            GError *error = nullptr;
            const bool ok = nm_device_reapply_finish(NM_DEVICE(source), result, &error);
            if (p->self) {
                if (ok) {
                    p->self->finish(true, QString());
                } else {
                    qInfo() << "network settings: reapply refused, reconnecting:" << message(error);
                    p->self->activate(true);
                }
            }
            g_clear_error(&error);
        },
        new Pending{this, Nothing, true});
}

void NetworkConnection::activate(bool report)
{
    NetworkClient *nc = NetworkClient::instance();
    NMRemoteConnection *remote = profile(m_uuid);
    if (!nc->client() || !remote) {
        if (report)
            finish(false, QStringLiteral("gone"));
        return;
    }
    // On the device it is in use on, or any device that can take it.
    NMDevice *device = nc->deviceOf(m_uuid);
    nm_client_activate_connection_async(
        nc->client(), NM_CONNECTION(remote), device, nullptr, nullptr,
        [](GObject *source, GAsyncResult *result, gpointer data) {
            std::unique_ptr<Pending> p(static_cast<Pending *>(data));
            GError *error = nullptr;
            NMActiveConnection *ac = nm_client_activate_connection_finish(NM_CLIENT(source), result, &error);
            if (ac)
                g_object_unref(ac);
            if (p->self) {
                if (p->reportApplied)
                    p->self->finish(ac != nullptr, message(error));
                else if (!ac)
                    p->self->setError(message(error));
            }
            g_clear_error(&error);
        },
        new Pending{this, Nothing, report});
}

void NetworkConnection::connectNow()
{
    setError(QString());
    activate(false);
}

void NetworkConnection::disconnectNow()
{
    NetworkClient *nc = NetworkClient::instance();
    NMActiveConnection *ac = nc->activeConnection(m_uuid);
    if (!nc->client() || !ac)
        return;
    setError(QString());
    nm_client_deactivate_connection_async(
        nc->client(), ac, nullptr,
        [](GObject *source, GAsyncResult *result, gpointer data) {
            std::unique_ptr<Pending> p(static_cast<Pending *>(data));
            GError *error = nullptr;
            if (!nm_client_deactivate_connection_finish(NM_CLIENT(source), result, &error) && p->self)
                p->self->setError(message(error));
            g_clear_error(&error);
        },
        new Pending{this, Nothing, false});
}

void NetworkConnection::forget()
{
    NMRemoteConnection *remote = profile(m_uuid);
    if (!remote)
        return;
    setBusy(true);
    nm_remote_connection_delete_async(
        remote, nullptr,
        [](GObject *source, GAsyncResult *result, gpointer data) {
            std::unique_ptr<Pending> p(static_cast<Pending *>(data));
            GError *error = nullptr;
            const bool ok = nm_remote_connection_delete_finish(NM_REMOTE_CONNECTION(source), result, &error);
            if (p->self) {
                p->self->setBusy(false);
                p->self->setError(ok ? QString() : message(error));
                Q_EMIT p->self->forgotten(ok, ok ? QString() : message(error));
            }
            g_clear_error(&error);
        },
        new Pending{this, Nothing, false});
}

void NetworkConnection::loadPassword()
{
    NMRemoteConnection *remote = profile(m_uuid);
    if (!remote || !nm_connection_get_setting_wireless_security(NM_CONNECTION(remote)))
        return;
    nm_remote_connection_get_secrets_async(
        remote, NM_SETTING_WIRELESS_SECURITY_SETTING_NAME, nullptr,
        [](GObject *source, GAsyncResult *result, gpointer data) {
            std::unique_ptr<Pending> p(static_cast<Pending *>(data));
            GError *error = nullptr;
            GVariant *secrets = nm_remote_connection_get_secrets_finish(NM_REMOTE_CONNECTION(source), result, &error);
            if (p->self && secrets) {
                GVariant *setting = g_variant_lookup_value(secrets, NM_SETTING_WIRELESS_SECURITY_SETTING_NAME,
                                                           G_VARIANT_TYPE_VARDICT);
                const char *key = nullptr;
                if (setting) {
                    if (!g_variant_lookup(setting, NM_SETTING_WIRELESS_SECURITY_PSK, "&s", &key))
                        g_variant_lookup(setting, NM_SETTING_WIRELESS_SECURITY_WEP_KEY0, "&s", &key);
                }
                p->self->m_password = QString::fromUtf8(key);
                Q_EMIT p->self->passwordChanged();
                if (setting)
                    g_variant_unref(setting);
            } else if (p->self) {
                p->self->setError(message(error));
            }
            if (secrets)
                g_variant_unref(secrets);
            g_clear_error(&error);
        },
        new Pending{this, Nothing, false});
}
