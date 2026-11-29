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
#include "wireguard.h"
#include "ziparchive.h"

#include <sys/socket.h>

#include <openssl/evp.h>

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QPointer>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUrl>

#include <memory>

namespace {

QString message(GError *error)
{
    return QString::fromUtf8(error && error->message ? error->message : "unknown error");
}

// A base64 WireGuard key (32 bytes), or empty.
QByteArray decodeKey(const QString &text)
{
    const QByteArray encoded = text.trimmed().toLatin1();
    if (encoded.size() != 44)
        return QByteArray();
    auto result = QByteArray::fromBase64Encoding(encoded, QByteArray::AbortOnBase64DecodingErrors);
    if (!result || result.decoded.size() != 32)
        return QByteArray();
    return result.decoded;
}

QByteArray x25519Public(const QByteArray &secret)
{
    QByteArray out;
    if (secret.size() != 32)
        return out;
    EVP_PKEY *key = EVP_PKEY_new_raw_private_key(EVP_PKEY_X25519, nullptr,
                                                 reinterpret_cast<const unsigned char *>(secret.constData()), 32);
    if (!key)
        return out;
    unsigned char pub[32];
    size_t len = sizeof pub;
    if (EVP_PKEY_get_raw_public_key(key, pub, &len) == 1 && len == 32)
        out = QByteArray(reinterpret_cast<const char *>(pub), 32);
    EVP_PKEY_free(key);
    return out;
}

QStringList splitList(const QString &text)
{
    return text.split(QRegularExpression(QStringLiteral("[,\\s]+")), Qt::SkipEmptyParts);
}

// "address[/prefix]" of either family: (family, address, prefix) or family 0.
struct Cidr {
    int family = 0;
    QString address;
    int prefix = 0;
};

Cidr parseCidr(const QString &text)
{
    Cidr cidr;
    const QStringList parts = text.split(QLatin1Char('/'));
    if (parts.size() > 2)
        return cidr;
    const QByteArray ip = parts.at(0).toUtf8();
    const int family = nm_utils_ipaddr_valid(AF_INET, ip.constData()) ? AF_INET
                     : nm_utils_ipaddr_valid(AF_INET6, ip.constData()) ? AF_INET6 : 0;
    if (!family)
        return cidr;
    const int max = family == AF_INET ? 32 : 128;
    int prefix = max;
    if (parts.size() == 2) {
        bool ok = false;
        prefix = parts.at(1).toInt(&ok);
        if (!ok || prefix < 0 || prefix > max)
            return cidr;
    }
    cidr.family = family;
    cidr.address = parts.at(0);
    cidr.prefix = prefix;
    return cidr;
}

QString secretString(GVariant *wireguard, const char *key)
{
    const char *value = nullptr;
    if (wireguard && g_variant_lookup(wireguard, key, "&s", &value))
        return QString::fromUtf8(value);
    return QString();
}

// The saved preshared key of a peer, from the secrets.
QString savedPresharedKey(GVariant *wireguard, const QString &publicKey)
{
    QString psk;
    GVariant *peers = wireguard ? g_variant_lookup_value(wireguard, "peers", G_VARIANT_TYPE("aa{sv}")) : nullptr;
    if (!peers)
        return psk;
    GVariantIter iter;
    GVariant *peer;
    g_variant_iter_init(&iter, peers);
    while ((peer = g_variant_iter_next_value(&iter))) {
        if (secretString(peer, "public-key") == publicKey)
            psk = secretString(peer, "preshared-key");
        g_variant_unref(peer);
    }
    g_variant_unref(peers);
    return psk;
}

NMSettingWireGuard *wireguardSetting(NMConnection *c)
{
    return NM_SETTING_WIREGUARD(nm_connection_get_setting(c, NM_TYPE_SETTING_WIREGUARD));
}

} // namespace

struct WireGuardEditor::Pending {
    QPointer<WireGuardEditor> self;
    QString uuid;
};

WireGuardEditor::WireGuardEditor(QObject *parent)
    : QObject(parent)
{
}

WireGuardEditor::~WireGuardEditor()
{
    if (m_secrets)
        g_variant_unref(m_secrets);
}

void WireGuardEditor::setUuid(const QString &uuid)
{
    if (uuid == m_uuid)
        return;
    m_uuid = uuid;
    Q_EMIT uuidChanged();
    load();
}

void WireGuardEditor::setBusy(bool busy)
{
    if (busy != m_busy) {
        m_busy = busy;
        Q_EMIT busyChanged();
    }
}

void WireGuardEditor::setError(const QString &error)
{
    if (error != m_error) {
        m_error = error;
        Q_EMIT errorChanged();
    }
}

QVariantMap WireGuardEditor::generateKeyPair() const
{
    QVariantMap pair;
    EVP_PKEY_CTX *ctx = EVP_PKEY_CTX_new_id(EVP_PKEY_X25519, nullptr);
    EVP_PKEY *key = nullptr;
    if (ctx && EVP_PKEY_keygen_init(ctx) == 1 && EVP_PKEY_keygen(ctx, &key) == 1) {
        unsigned char secret[32];
        size_t len = sizeof secret;
        if (EVP_PKEY_get_raw_private_key(key, secret, &len) == 1 && len == 32) {
            // Clamped, as wg genkey writes it.
            secret[0] &= 248;
            secret[31] = (secret[31] & 127) | 64;
            const QByteArray raw(reinterpret_cast<const char *>(secret), 32);
            pair[QStringLiteral("privateKey")] = QString::fromLatin1(raw.toBase64());
            pair[QStringLiteral("publicKey")] = QString::fromLatin1(x25519Public(raw).toBase64());
        }
        OPENSSL_cleanse(secret, sizeof secret);
    }
    EVP_PKEY_free(key);
    EVP_PKEY_CTX_free(ctx);
    return pair;
}

QString WireGuardEditor::publicKey(const QString &privateKey) const
{
    const QByteArray pub = x25519Public(decodeKey(privateKey));
    return pub.isEmpty() ? QString() : QString::fromLatin1(pub.toBase64());
}

void WireGuardEditor::load()
{
    if (m_secrets) {
        g_variant_unref(m_secrets);
        m_secrets = nullptr;
    }
    QVariantMap values;
    NMRemoteConnection *remote = NetworkClient::instance()->connectionByUuid(m_uuid);
    NMSettingWireGuard *s_wg = remote ? wireguardSetting(NM_CONNECTION(remote)) : nullptr;
    if (s_wg) {
        NMConnection *c = NM_CONNECTION(remote);
        values[QStringLiteral("name")] = QString::fromUtf8(nm_connection_get_id(c));
        values[QStringLiteral("iface")] = QString::fromUtf8(nm_connection_get_interface_name(c));
        values[QStringLiteral("listenPort")] = int(nm_setting_wireguard_get_listen_port(s_wg));
        values[QStringLiteral("mtu")] = int(nm_setting_wireguard_get_mtu(s_wg));
        values[QStringLiteral("autoconnect")] =
            bool(nm_setting_connection_get_autoconnect(nm_connection_get_setting_connection(c)));
        values[QStringLiteral("publicKey")] = QString();
        values[QStringLiteral("hasPrivateKey")] = false;
        QStringList addresses, dns, search;
        for (NMSettingIPConfig *ip : {nm_connection_get_setting_ip4_config(c), nm_connection_get_setting_ip6_config(c)}) {
            for (guint i = 0; ip && i < nm_setting_ip_config_get_num_dns_searches(ip); i++) {
                const QString domain = QString::fromUtf8(nm_setting_ip_config_get_dns_search(ip, int(i)));
                if (domain != QLatin1String("~") && !search.contains(domain))
                    search << domain;
            }
            for (guint i = 0; ip && i < nm_setting_ip_config_get_num_addresses(ip); i++) {
                NMIPAddress *a = nm_setting_ip_config_get_address(ip, int(i));
                addresses << QStringLiteral("%1/%2").arg(QString::fromUtf8(nm_ip_address_get_address(a)))
                                                    .arg(nm_ip_address_get_prefix(a));
            }
            for (guint i = 0; ip && i < nm_setting_ip_config_get_num_dns(ip); i++)
                dns << QString::fromUtf8(nm_setting_ip_config_get_dns(ip, int(i)));
        }
        values[QStringLiteral("addresses")] = addresses.join(QStringLiteral(", "));
        values[QStringLiteral("dns")] = dns.join(QStringLiteral(", "));
        values[QStringLiteral("dnsSearch")] = search.join(QStringLiteral(", "));
        QVariantList peers;
        for (guint i = 0; i < nm_setting_wireguard_get_peers_len(s_wg); i++) {
            NMWireGuardPeer *peer = nm_setting_wireguard_get_peer(s_wg, i);
            QStringList allowed;
            for (guint j = 0; j < nm_wireguard_peer_get_allowed_ips_len(peer); j++)
                allowed << QString::fromUtf8(nm_wireguard_peer_get_allowed_ip(peer, j, nullptr));
            QVariantMap p;
            p[QStringLiteral("publicKey")] = QString::fromUtf8(nm_wireguard_peer_get_public_key(peer));
            p[QStringLiteral("endpoint")] = QString::fromUtf8(nm_wireguard_peer_get_endpoint(peer));
            p[QStringLiteral("allowedIps")] = allowed.join(QStringLiteral(", "));
            p[QStringLiteral("keepalive")] = int(nm_wireguard_peer_get_persistent_keepalive(peer));
            p[QStringLiteral("hasPresharedKey")] = false;
            peers << p;
        }
        values[QStringLiteral("peers")] = peers;
    }
    m_values = values;
    Q_EMIT valuesChanged();
    if (s_wg)
        loadSecrets();
}

void WireGuardEditor::loadSecrets()
{
    NMRemoteConnection *remote = NetworkClient::instance()->connectionByUuid(m_uuid);
    if (!remote)
        return;
    nm_remote_connection_get_secrets_async(
        remote, NM_SETTING_WIREGUARD_SETTING_NAME, nullptr,
        [](GObject *source, GAsyncResult *result, gpointer data) {
            std::unique_ptr<Pending> p(static_cast<Pending *>(data));
            GError *error = nullptr;
            GVariant *secrets = nm_remote_connection_get_secrets_finish(NM_REMOTE_CONNECTION(source), result, &error);
            if (p->self && p->self->m_uuid == p->uuid && secrets) {
                WireGuardEditor *self = p->self;
                GVariant *wg = g_variant_lookup_value(secrets, NM_SETTING_WIREGUARD_SETTING_NAME, G_VARIANT_TYPE_VARDICT);
                if (self->m_secrets)
                    g_variant_unref(self->m_secrets);
                self->m_secrets = wg; // owns the reference
                const QString pub = self->publicKey(secretString(wg, NM_SETTING_WIREGUARD_PRIVATE_KEY));
                self->m_values[QStringLiteral("publicKey")] = pub;
                self->m_values[QStringLiteral("hasPrivateKey")] = !pub.isEmpty();
                QVariantList peers = self->m_values.value(QStringLiteral("peers")).toList();
                for (QVariant &v : peers) {
                    QVariantMap peer = v.toMap();
                    peer[QStringLiteral("hasPresharedKey")] =
                        !savedPresharedKey(wg, peer.value(QStringLiteral("publicKey")).toString()).isEmpty();
                    v = peer;
                }
                self->m_values[QStringLiteral("peers")] = peers;
                Q_EMIT self->valuesChanged();
            } else if (p->self && !secrets) {
                p->self->setError(message(error));
            }
            if (secrets)
                g_variant_unref(secrets);
            g_clear_error(&error);
        },
        new Pending{this, m_uuid});
}

QString WireGuardEditor::freeInterfaceName() const
{
    QSet<QString> used;
    NetworkClient *nc = NetworkClient::instance();
    if (nc->client()) {
        const GPtrArray *connections = nm_client_get_connections(nc->client());
        for (guint i = 0; i < connections->len; i++)
            used.insert(QString::fromUtf8(nm_connection_get_interface_name(NM_CONNECTION(connections->pdata[i]))));
        const GPtrArray *devices = nm_client_get_devices(nc->client());
        for (guint i = 0; i < devices->len; i++)
            used.insert(QString::fromUtf8(nm_device_get_iface(NM_DEVICE(devices->pdata[i]))));
    }
    for (int i = 0;; i++) {
        const QString name = QStringLiteral("wg%1").arg(i);
        if (!used.contains(name))
            return name;
    }
}

bool WireGuardEditor::save(const QVariantMap &values)
{
    NetworkClient *nc = NetworkClient::instance();
    NMRemoteConnection *remote = nc->connectionByUuid(m_uuid);
    if (!nc->client() || m_busy || (!m_uuid.isEmpty() && !remote)) {
        setError(QStringLiteral("gone"));
        return false;
    }
    auto fail = [this](const char *key) {
        setError(QString::fromLatin1(key));
        return false;
    };

    const QString name = values.value(QStringLiteral("name")).toString().trimmed();
    if (name.isEmpty())
        return fail("name");
    const QString newKey = values.value(QStringLiteral("privateKey")).toString().trimmed();
    if (!newKey.isEmpty() && decodeKey(newKey).isEmpty())
        return fail("privateKey");
    if (newKey.isEmpty() && !remote)
        return fail("privateKey");

    QList<Cidr> addresses;
    for (const QString &a : splitList(values.value(QStringLiteral("addresses")).toString())) {
        const Cidr cidr = parseCidr(a);
        if (!cidr.family)
            return fail("address");
        addresses << cidr;
    }
    QStringList dns = splitList(values.value(QStringLiteral("dns")).toString());
    for (const QString &d : dns) {
        if (!nm_utils_ipaddr_valid(AF_UNSPEC, d.toUtf8().constData()))
            return fail("dns");
    }
    const QStringList search = splitList(values.value(QStringLiteral("dnsSearch")).toString());
    static const QRegularExpression domainRe(QStringLiteral("^[A-Za-z0-9_]([A-Za-z0-9_-]*[A-Za-z0-9_])?"
                                                            "(\\.[A-Za-z0-9_]([A-Za-z0-9_-]*[A-Za-z0-9_])?)*\\.?$"));
    for (const QString &d : search) {
        if (!domainRe.match(d).hasMatch())
            return fail("dnsSearch");
    }
    bool portOk = true;
    const QString portText = values.value(QStringLiteral("listenPort")).toString().trimmed();
    const int port = portText.isEmpty() ? 0 : portText.toInt(&portOk);
    if (!portOk || port < 0 || port > 65535)
        return fail("listenPort");
    bool mtuOk = true;
    const QString mtuText = values.value(QStringLiteral("mtu")).toString().trimmed();
    const int mtu = mtuText.isEmpty() || mtuText == QLatin1String("0") ? 0 : mtuText.toInt(&mtuOk);
    // WireGuard's own limits: IPv6 needs 1280; the kernel takes at most
    // 65456 (64 KiB less the overhead).
    if (!mtuOk || (mtu != 0 && (mtu < 576 || mtu > 65456)))
        return fail("mtu");
    const bool autoconnect = values.value(QStringLiteral("autoconnect")).toBool();

    const QVariantList peerValues = values.value(QStringLiteral("peers")).toList();
    if (peerValues.isEmpty())
        return fail("noPeer");
    // Secrets can be sent only all together: with a new key, the saved ones
    // that stay are carried over from m_secrets.
    bool secretsChange = !newKey.isEmpty();
    for (const QVariant &v : peerValues)
        secretsChange |= !v.toMap().value(QStringLiteral("presharedKey")).toString().trimmed().isEmpty();
    if (remote && secretsChange && !m_secrets)
        return fail("secrets");
    const bool withSecrets = !remote || secretsChange;

    QList<NMWireGuardPeer *> peers;
    auto freePeers = [&peers]() {
        for (NMWireGuardPeer *p : peers)
            nm_wireguard_peer_unref(p);
    };
    bool defaultRoute4 = false, defaultRoute6 = false;
    for (const QVariant &v : peerValues) {
        const QVariantMap pv = v.toMap();
        NMWireGuardPeer *peer = nm_wireguard_peer_new();
        peers << peer;
        const QString key = pv.value(QStringLiteral("publicKey")).toString().trimmed();
        if (!nm_wireguard_peer_set_public_key(peer, key.toLatin1().constData(), FALSE)) {
            freePeers();
            return fail("peerKey");
        }
        const QString endpoint = pv.value(QStringLiteral("endpoint")).toString().trimmed();
        if (!endpoint.isEmpty() && !nm_wireguard_peer_set_endpoint(peer, endpoint.toUtf8().constData(), FALSE)) {
            freePeers();
            return fail("endpoint");
        }
        const QStringList allowed = splitList(pv.value(QStringLiteral("allowedIps")).toString());
        if (allowed.isEmpty()) {
            freePeers();
            return fail("allowedIps");
        }
        for (const QString &a : allowed) {
            if (!nm_wireguard_peer_append_allowed_ip(peer, a.toUtf8().constData(), FALSE)) {
                freePeers();
                return fail("allowedIps");
            }
            const Cidr cidr = parseCidr(a);
            defaultRoute4 |= cidr.family == AF_INET && cidr.prefix == 0;
            defaultRoute6 |= cidr.family == AF_INET6 && cidr.prefix == 0;
        }
        bool keepOk = true;
        const QString keepText = pv.value(QStringLiteral("keepalive")).toString().trimmed();
        const int keepalive = keepText.isEmpty() ? 0 : keepText.toInt(&keepOk);
        if (!keepOk || keepalive < 0 || keepalive > 65535) {
            freePeers();
            return fail("keepalive");
        }
        nm_wireguard_peer_set_persistent_keepalive(peer, guint16(keepalive));
        // A peer kept keeps its key's flags (saved with the profile or not),
        // so that NetworkManager keeps saving its preshared key.
        NMSettingWireGuard *saved = remote ? wireguardSetting(NM_CONNECTION(remote)) : nullptr;
        NMWireGuardPeer *before = saved ? nm_setting_wireguard_get_peer_by_public_key(saved, key.toLatin1().constData(), nullptr)
                                        : nullptr;
        if (before)
            nm_wireguard_peer_set_preshared_key_flags(peer, nm_wireguard_peer_get_preshared_key_flags(before));
        QString psk = pv.value(QStringLiteral("presharedKey")).toString().trimmed();
        if (psk.isEmpty() && withSecrets)
            psk = savedPresharedKey(m_secrets, key);
        if (!psk.isEmpty()) {
            if (!nm_wireguard_peer_set_preshared_key(peer, psk.toLatin1().constData(), FALSE)) {
                freePeers();
                return fail("presharedKey");
            }
            // Saved with the profile, as NetworkManager's import does: a new
            // peer's key is "not required" (and not saved) otherwise.
            nm_wireguard_peer_set_preshared_key_flags(peer, NM_SETTING_SECRET_FLAG_NONE);
        }
    }

    NMConnection *c = remote ? nm_simple_connection_new_clone(NM_CONNECTION(remote)) : nm_simple_connection_new();
    std::unique_ptr<NMConnection, decltype(&g_object_unref)> owner(c, g_object_unref);
    NMSettingConnection *s_con = nm_connection_get_setting_connection(c);
    if (!s_con) {
        s_con = NM_SETTING_CONNECTION(nm_setting_connection_new());
        nm_connection_add_setting(c, NM_SETTING(s_con));
        char *uuid = nm_utils_uuid_generate();
        g_object_set(s_con,
                     NM_SETTING_CONNECTION_UUID, uuid,
                     NM_SETTING_CONNECTION_TYPE, NM_SETTING_WIREGUARD_SETTING_NAME,
                     NM_SETTING_CONNECTION_INTERFACE_NAME, freeInterfaceName().toUtf8().constData(),
                     // A VPN is turned on when wanted, as on Android.
                     NM_SETTING_CONNECTION_AUTOCONNECT, FALSE,
                     nullptr);
        g_free(uuid);
    }
    g_object_set(s_con, NM_SETTING_CONNECTION_ID, name.toUtf8().constData(),
                 NM_SETTING_CONNECTION_AUTOCONNECT, autoconnect, nullptr);

    NMSettingWireGuard *s_wg = wireguardSetting(c);
    if (!s_wg) {
        s_wg = NM_SETTING_WIREGUARD(nm_setting_wireguard_new());
        nm_connection_add_setting(c, NM_SETTING(s_wg));
    }
    QString key = newKey;
    if (key.isEmpty() && withSecrets)
        key = secretString(m_secrets, NM_SETTING_WIREGUARD_PRIVATE_KEY);
    if (!key.isEmpty())
        g_object_set(s_wg, NM_SETTING_WIREGUARD_PRIVATE_KEY, key.toLatin1().constData(), nullptr);
    g_object_set(s_wg, NM_SETTING_WIREGUARD_LISTEN_PORT, guint(port), NM_SETTING_WIREGUARD_MTU, guint(mtu), nullptr);
    nm_setting_wireguard_clear_peers(s_wg);
    for (NMWireGuardPeer *peer : peers)
        nm_setting_wireguard_append_peer(s_wg, peer);
    freePeers();

    for (int v4 = 0; v4 < 2; v4++) {
        const int family = v4 ? AF_INET : AF_INET6;
        NMSettingIPConfig *s_ip = v4 ? nm_connection_get_setting_ip4_config(c) : nm_connection_get_setting_ip6_config(c);
        if (!s_ip) {
            s_ip = NM_SETTING_IP_CONFIG(v4 ? nm_setting_ip4_config_new() : nm_setting_ip6_config_new());
            nm_connection_add_setting(c, NM_SETTING(s_ip));
        }
        nm_setting_ip_config_clear_addresses(s_ip);
        nm_setting_ip_config_clear_dns(s_ip);
        nm_setting_ip_config_clear_dns_searches(s_ip);
        bool any = false;
        for (const Cidr &a : addresses) {
            if (a.family != family)
                continue;
            NMIPAddress *ip = nm_ip_address_new(family, a.address.toUtf8().constData(), guint(a.prefix), nullptr);
            if (ip) {
                nm_setting_ip_config_add_address(s_ip, ip);
                nm_ip_address_unref(ip);
                any = true;
            }
        }
        g_object_set(s_ip, NM_SETTING_IP_CONFIG_METHOD,
                     any ? (v4 ? NM_SETTING_IP4_CONFIG_METHOD_MANUAL : NM_SETTING_IP6_CONFIG_METHOD_MANUAL)
                         : (v4 ? NM_SETTING_IP4_CONFIG_METHOD_DISABLED : NM_SETTING_IP6_CONFIG_METHOD_DISABLED),
                     nullptr);
        // As NetworkManager's import: DNS servers need an address of their
        // family, and then answer all lookups ("~").
        bool anyDns = false;
        for (const QString &d : dns) {
            if (any && nm_utils_ipaddr_valid(family, d.toUtf8().constData())) {
                nm_setting_ip_config_add_dns(s_ip, d.toUtf8().constData());
                anyDns = true;
            }
        }
        if (any) {
            for (const QString &d : search)
                nm_setting_ip_config_add_dns_search(s_ip, d.toUtf8().constData());
        }
        if (anyDns)
            nm_setting_ip_config_add_dns_search(s_ip, "~");
        Q_UNUSED(defaultRoute4);
        Q_UNUSED(defaultRoute6);
    }

    GError *error = nullptr;
    if (!nm_connection_normalize(c, nullptr, nullptr, &error)) {
        setError(message(error));
        g_clear_error(&error);
        return false;
    }
    GVariant *dict = nm_connection_to_dbus(c, withSecrets ? NM_CONNECTION_SERIALIZE_ALL
                                                          : NM_CONNECTION_SERIALIZE_NO_SECRETS);
    setBusy(true);
    setError(QString());
    if (!remote) {
        nm_client_add_connection2(
            nc->client(), dict, NM_SETTINGS_ADD_CONNECTION2_FLAG_TO_DISK, nullptr, TRUE, nullptr,
            [](GObject *source, GAsyncResult *result, gpointer data) {
                std::unique_ptr<Pending> p(static_cast<Pending *>(data));
                GError *error = nullptr;
                NMRemoteConnection *added = nm_client_add_connection2_finish(NM_CLIENT(source), result, nullptr, &error);
                const QString uuid = added ? QString::fromUtf8(nm_connection_get_uuid(NM_CONNECTION(added))) : QString();
                if (added)
                    g_object_unref(added);
                if (p->self) {
                    p->self->setBusy(false);
                    p->self->setError(uuid.isEmpty() ? message(error) : QString());
                    if (!uuid.isEmpty())
                        p->self->setUuid(uuid);
                    Q_EMIT p->self->saved(!uuid.isEmpty(), uuid.isEmpty() ? message(error) : QString(), uuid);
                }
                g_clear_error(&error);
            },
            new Pending{this, QString()});
        return true;
    }
    nm_remote_connection_update2(
        remote, dict, NM_SETTINGS_UPDATE2_FLAG_TO_DISK, nullptr, nullptr,
        [](GObject *source, GAsyncResult *result, gpointer data) {
            std::unique_ptr<Pending> p(static_cast<Pending *>(data));
            GError *error = nullptr;
            GVariant *ret = nm_remote_connection_update2_finish(NM_REMOTE_CONNECTION(source), result, &error);
            if (ret)
                g_variant_unref(ret);
            if (p->self) {
                // In use: it takes the new settings when turned on again.
                NMDevice *device = NetworkClient::instance()->deviceOf(p->uuid);
                if (ret && device)
                    nm_device_reapply_async(device, nullptr, 0, 0, nullptr, nullptr, nullptr);
                p->self->setBusy(false);
                p->self->setError(ret ? QString() : message(error));
                p->self->load();
                Q_EMIT p->self->saved(ret != nullptr, ret ? QString() : message(error), p->uuid);
            }
            g_clear_error(&error);
        },
        new Pending{this, m_uuid});
    return true;
}

// Profiles to add one after another (an archive holds several).
struct WireGuardEditor::Import {
    QList<QPair<QString, QByteArray>> configs; // (name, wg-quick text)
    QSet<QString> usedNames;                   // interface names taken meanwhile
    int added = 0;
    QString lastUuid;
    QString error;
};

bool WireGuardEditor::isConfig(const QString &text) const
{
    return text.contains(QLatin1String("[Interface]")) && text.contains(QLatin1String("PrivateKey"));
}

void WireGuardEditor::importFile(const QString &pathOrUrl)
{
    const QString path = pathOrUrl.startsWith(QLatin1String("file:")) ? QUrl(pathOrUrl).toLocalFile() : pathOrUrl;
    QFile file(path);
    if (!NetworkClient::instance()->client() || !file.open(QIODevice::ReadOnly) || file.size() > (8 << 20)) {
        setError(QStringLiteral("file"));
        Q_EMIT imported(false, error(), QString(), 0);
        return;
    }
    const QByteArray data = file.readAll();
    auto job = std::make_shared<Import>();
    if (data.startsWith("PK\x03\x04")) {
        bool ok = false;
        for (const ZipArchive::Entry &e : ZipArchive::read(data, &ok)) {
            if (e.first.endsWith(QLatin1String(".conf"), Qt::CaseInsensitive) && isConfig(QString::fromUtf8(e.second)))
                job->configs << qMakePair(QFileInfo(e.first).completeBaseName(), e.second);
        }
        if (job->configs.isEmpty()) {
            setError(QStringLiteral("noConfig"));
            Q_EMIT imported(false, error(), QString(), 0);
            return;
        }
    } else {
        job->configs << qMakePair(QFileInfo(path).completeBaseName(), data);
    }
    importNext(job);
}

void WireGuardEditor::importText(const QString &text, const QString &name)
{
    if (!NetworkClient::instance()->client() || !isConfig(text)) {
        setError(QStringLiteral("noConfig"));
        Q_EMIT imported(false, error(), QString(), 0);
        return;
    }
    auto job = std::make_shared<Import>();
    job->configs << qMakePair(name.trimmed(), text.toUtf8());
    importNext(job);
}

void WireGuardEditor::importNext(std::shared_ptr<Import> job)
{
    NetworkClient *nc = NetworkClient::instance();
    if (job->configs.isEmpty() || !nc->client()) {
        setBusy(false);
        const bool ok = job->added > 0 && job->error.isEmpty();
        setError(job->error);
        Q_EMIT imported(ok, job->error, job->lastUuid, job->added);
        return;
    }
    const auto config = job->configs.takeFirst();
    // NetworkManager's importer names the interface after the file: a copy
    // named after a free interface name, whatever the file's own name.
    QTemporaryDir dir;
    QString ifname = freeInterfaceName();
    for (int n = 0; job->usedNames.contains(ifname); n++)
        ifname = QStringLiteral("wg%1").arg(n);
    job->usedNames.insert(ifname);
    const QString copy = dir.path() + QLatin1Char('/') + ifname + QStringLiteral(".conf");
    QFile out(copy);
    if (!dir.isValid() || !out.open(QIODevice::WriteOnly)) {
        job->error = QStringLiteral("file");
        importNext(job);
        return;
    }
    out.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    out.write(config.second);
    out.close();
    GError *gerror = nullptr;
    NMConnection *c = nm_conn_wireguard_import(copy.toUtf8().constData(), &gerror);
    QFile::remove(copy);
    if (!c) {
        job->error = message(gerror);
        g_clear_error(&gerror);
        importNext(job);
        return;
    }
    std::unique_ptr<NMConnection, decltype(&g_object_unref)> owner(c, g_object_unref);
    const QString name = config.first.isEmpty() ? ifname : config.first;
    g_object_set(nm_connection_get_setting_connection(c),
                 NM_SETTING_CONNECTION_ID, name.toUtf8().constData(),
                 NM_SETTING_CONNECTION_AUTOCONNECT, FALSE,
                 nullptr);
    setBusy(true);
    setError(QString());
    struct Step {
        QPointer<WireGuardEditor> self;
        std::shared_ptr<Import> job;
    };
    nm_client_add_connection2(
        nc->client(), nm_connection_to_dbus(c, NM_CONNECTION_SERIALIZE_ALL), NM_SETTINGS_ADD_CONNECTION2_FLAG_TO_DISK,
        nullptr, TRUE, nullptr,
        [](GObject *source, GAsyncResult *result, gpointer data) {
            std::unique_ptr<Step> step(static_cast<Step *>(data));
            GError *error = nullptr;
            NMRemoteConnection *added = nm_client_add_connection2_finish(NM_CLIENT(source), result, nullptr, &error);
            if (added) {
                step->job->added++;
                step->job->lastUuid = QString::fromUtf8(nm_connection_get_uuid(NM_CONNECTION(added)));
                g_object_unref(added);
            } else {
                step->job->error = message(error);
            }
            g_clear_error(&error);
            if (step->self)
                step->self->importNext(step->job);
        },
        new Step{this, job});
}

QStringList WireGuardEditor::configFiles() const
{
    QStringList found;
    const QString home = QDir::homePath();
    for (const QString &dir : {home + QStringLiteral("/Downloads"), home + QStringLiteral("/Documents"), home}) {
        const QFileInfoList files = QDir(dir).entryInfoList({QStringLiteral("*.conf"), QStringLiteral("*.zip")},
                                                            QDir::Files | QDir::Readable, QDir::Time);
        for (const QFileInfo &info : files) {
            const bool zip = info.suffix().compare(QLatin1String("zip"), Qt::CaseInsensitive) == 0;
            if (info.size() > (zip ? (8 << 20) : 65536))
                continue;
            QFile f(info.filePath());
            if (!f.open(QIODevice::ReadOnly))
                continue;
            if (zip) {
                bool ok = false;
                for (const ZipArchive::Entry &e : ZipArchive::read(f.readAll(), &ok)) {
                    if (e.first.endsWith(QLatin1String(".conf"), Qt::CaseInsensitive)
                        && isConfig(QString::fromUtf8(e.second))) {
                        found << info.filePath();
                        break;
                    }
                }
            } else if (isConfig(QString::fromUtf8(f.read(65536)))) {
                found << info.filePath();
            }
        }
    }
    return found;
}

namespace {

QString downloadsDir()
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (dir.isEmpty())
        dir = QDir::homePath() + QStringLiteral("/Downloads");
    QDir().mkpath(dir);
    return dir;
}

// A file name of a profile's name: no slashes or leading dots.
QString safeName(const QString &name)
{
    QString n = name;
    n.replace(QRegularExpression(QStringLiteral("[/\\\\\\x00-\\x1f]")), QStringLiteral("_"));
    while (n.startsWith(QLatin1Char('.')))
        n.remove(0, 1);
    return n.isEmpty() ? QStringLiteral("wireguard") : n.left(64);
}

QString freeFile(const QString &dir, const QString &base, const QString &suffix)
{
    QString path = dir + QLatin1Char('/') + base + suffix;
    for (int n = 2; QFileInfo::exists(path); n++)
        path = dir + QLatin1Char('/') + QStringLiteral("%1 (%2)%3").arg(base).arg(n).arg(suffix);
    return path;
}

bool writePrivate(const QString &path, const QByteArray &data)
{
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    f.write(data);
    return f.commit();
}

} // namespace

QString wireGuardConfigText(NMConnection *c, GVariant *secrets)
{
    NMSettingWireGuard *s_wg = wireguardSetting(c);
    if (!s_wg)
        return QString();
    QStringList lines;
    lines << QStringLiteral("[Interface]");
    const QString key = secretString(secrets, NM_SETTING_WIREGUARD_PRIVATE_KEY);
    if (!key.isEmpty())
        lines << QStringLiteral("PrivateKey = %1").arg(key);
    QStringList addresses, dns;
    for (NMSettingIPConfig *ip : {nm_connection_get_setting_ip4_config(c), nm_connection_get_setting_ip6_config(c)}) {
        for (guint i = 0; ip && i < nm_setting_ip_config_get_num_addresses(ip); i++) {
            NMIPAddress *a = nm_setting_ip_config_get_address(ip, int(i));
            addresses << QStringLiteral("%1/%2").arg(QString::fromUtf8(nm_ip_address_get_address(a)))
                                                .arg(nm_ip_address_get_prefix(a));
        }
        for (guint i = 0; ip && i < nm_setting_ip_config_get_num_dns(ip); i++)
            dns << QString::fromUtf8(nm_setting_ip_config_get_dns(ip, int(i)));
        for (guint i = 0; ip && i < nm_setting_ip_config_get_num_dns_searches(ip); i++) {
            const QString d = QString::fromUtf8(nm_setting_ip_config_get_dns_search(ip, int(i)));
            if (d != QLatin1String("~") && !dns.contains(d))
                dns << d;
        }
    }
    if (!addresses.isEmpty())
        lines << QStringLiteral("Address = %1").arg(addresses.join(QStringLiteral(", ")));
    if (!dns.isEmpty())
        lines << QStringLiteral("DNS = %1").arg(dns.join(QStringLiteral(", ")));
    if (nm_setting_wireguard_get_listen_port(s_wg))
        lines << QStringLiteral("ListenPort = %1").arg(nm_setting_wireguard_get_listen_port(s_wg));
    if (nm_setting_wireguard_get_mtu(s_wg))
        lines << QStringLiteral("MTU = %1").arg(nm_setting_wireguard_get_mtu(s_wg));
    for (guint i = 0; i < nm_setting_wireguard_get_peers_len(s_wg); i++) {
        NMWireGuardPeer *peer = nm_setting_wireguard_get_peer(s_wg, i);
        const QString pub = QString::fromUtf8(nm_wireguard_peer_get_public_key(peer));
        lines << QString() << QStringLiteral("[Peer]") << QStringLiteral("PublicKey = %1").arg(pub);
        const QString psk = savedPresharedKey(secrets, pub);
        if (!psk.isEmpty())
            lines << QStringLiteral("PresharedKey = %1").arg(psk);
        QStringList allowed;
        for (guint j = 0; j < nm_wireguard_peer_get_allowed_ips_len(peer); j++)
            allowed << QString::fromUtf8(nm_wireguard_peer_get_allowed_ip(peer, j, nullptr));
        if (!allowed.isEmpty())
            lines << QStringLiteral("AllowedIPs = %1").arg(allowed.join(QStringLiteral(", ")));
        const char *endpoint = nm_wireguard_peer_get_endpoint(peer);
        if (endpoint && *endpoint)
            lines << QStringLiteral("Endpoint = %1").arg(QString::fromUtf8(endpoint));
        if (nm_wireguard_peer_get_persistent_keepalive(peer))
            lines << QStringLiteral("PersistentKeepalive = %1").arg(nm_wireguard_peer_get_persistent_keepalive(peer));
    }
    return lines.join(QLatin1Char('\n')) + QLatin1Char('\n');
}

QString WireGuardEditor::exportConfig()
{
    NMRemoteConnection *remote = NetworkClient::instance()->connectionByUuid(m_uuid);
    if (!remote || !m_secrets) {
        setError(QStringLiteral("secrets"));
        return QString();
    }
    const QString text = wireGuardConfigText(NM_CONNECTION(remote), m_secrets);
    const QString path = freeFile(downloadsDir(), safeName(QString::fromUtf8(nm_connection_get_id(NM_CONNECTION(remote)))),
                                  QStringLiteral(".conf"));
    if (text.isEmpty() || !writePrivate(path, text.toUtf8())) {
        setError(QStringLiteral("file"));
        return QString();
    }
    setError(QString());
    return path;
}

struct WireGuardExporter::Job {
    QPointer<WireGuardExporter> self;
    int pending = 0;
    QList<ZipArchive::Entry> entries;
    QSet<QString> names;
    QString error;
};

WireGuardExporter::WireGuardExporter(QObject *parent)
    : QObject(parent)
{
}

void WireGuardExporter::exportAll()
{
    NetworkClient *nc = NetworkClient::instance();
    if (m_busy || !nc->client())
        return;
    auto job = std::make_shared<Job>();
    job->self = this;
    QList<NMRemoteConnection *> profiles;
    const GPtrArray *connections = nm_client_get_connections(nc->client());
    for (guint i = 0; i < connections->len; i++) {
        auto *remote = NM_REMOTE_CONNECTION(connections->pdata[i]);
        if (wireguardSetting(NM_CONNECTION(remote)))
            profiles << remote;
    }
    if (profiles.isEmpty()) {
        Q_EMIT exported(false, QString(), QStringLiteral("none"));
        return;
    }
    m_busy = true;
    Q_EMIT busyChanged();
    job->pending = profiles.size();
    struct Step {
        std::shared_ptr<Job> job;
        NMRemoteConnection *remote;
    };
    for (NMRemoteConnection *remote : profiles) {
        g_object_ref(remote);
        nm_remote_connection_get_secrets_async(
            remote, NM_SETTING_WIREGUARD_SETTING_NAME, nullptr,
            [](GObject *source, GAsyncResult *result, gpointer data) {
                std::unique_ptr<Step> step(static_cast<Step *>(data));
                GError *error = nullptr;
                GVariant *secrets = nm_remote_connection_get_secrets_finish(NM_REMOTE_CONNECTION(source), result, &error);
                GVariant *wg = secrets ? g_variant_lookup_value(secrets, NM_SETTING_WIREGUARD_SETTING_NAME,
                                                                G_VARIANT_TYPE_VARDICT) : nullptr;
                Job &job = *step->job;
                if (wg) {
                    QString base = safeName(QString::fromUtf8(nm_connection_get_id(NM_CONNECTION(step->remote))));
                    QString name = base;
                    for (int n = 2; job.names.contains(name); n++)
                        name = QStringLiteral("%1 (%2)").arg(base).arg(n);
                    job.names.insert(name);
                    job.entries << ZipArchive::Entry(name + QStringLiteral(".conf"),
                                                     wireGuardConfigText(NM_CONNECTION(step->remote), wg).toUtf8());
                    g_variant_unref(wg);
                } else {
                    job.error = message(error);
                }
                if (secrets)
                    g_variant_unref(secrets);
                g_clear_error(&error);
                g_object_unref(step->remote);
                if (--job.pending == 0 && job.self)
                    job.self->finish(step->job);
            },
            new Step{job, remote});
    }
}

void WireGuardExporter::finish(std::shared_ptr<Job> job)
{
    m_busy = false;
    Q_EMIT busyChanged();
    if (job->entries.isEmpty()) {
        Q_EMIT exported(false, QString(), job->error.isEmpty() ? QStringLiteral("secrets") : job->error);
        return;
    }
    const QString path = freeFile(downloadsDir(), QStringLiteral("wireguard-export"), QStringLiteral(".zip"));
    if (!writePrivate(path, ZipArchive::write(job->entries))) {
        Q_EMIT exported(false, QString(), QStringLiteral("file"));
        return;
    }
    Q_EMIT exported(true, path, job->error);
}

#ifndef WIREGUARD_STATUS_HELPER
#define WIREGUARD_STATUS_HELPER "/usr/libexec/lomiri-system-settings/wireguard-peer-status"
#endif

WireGuardStatus::WireGuardStatus(QObject *parent)
    : QObject(parent)
{
}

void WireGuardStatus::setIface(const QString &iface)
{
    if (iface == m_iface)
        return;
    m_iface = iface;
    m_peers.clear();
    m_rx = m_tx = 0;
    m_detailed = false;
    m_helperFailed = false;
    Q_EMIT ifaceChanged();
    Q_EMIT changed();
}

void WireGuardStatus::refresh()
{
    static const QRegularExpression valid(QStringLiteral("^[A-Za-z0-9_.-]{1,15}$"));
    if (!valid.match(m_iface).hasMatch())
        return;
    auto readCounter = [this](const char *name) {
        QFile f(QStringLiteral("/sys/class/net/%1/statistics/%2").arg(m_iface, QLatin1String(name)));
        return f.open(QIODevice::ReadOnly) ? QString::fromLatin1(f.readAll()).trimmed().toDouble() : 0.0;
    };
    const double rx = readCounter("rx_bytes"), tx = readCounter("tx_bytes");
    if (rx != m_rx || tx != m_tx) {
        m_rx = rx;
        m_tx = tx;
        Q_EMIT changed();
    }
    // Asked for once a page is open; when polkit says no, the totals alone.
    if (m_helperFailed || (m_process && m_process->state() != QProcess::NotRunning))
        return;
    auto process = new QProcess(this);
    m_process = process;
    QObject::connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
                     [this, process](int code, QProcess::ExitStatus status) {
        const QString output = QString::fromUtf8(process->readAllStandardOutput());
        process->deleteLater();
        if (status != QProcess::NormalExit || code != 0) {
            // 126/127: pkexec refused or the helper is missing.
            m_helperFailed = code == 126 || code == 127 || status != QProcess::NormalExit;
            if (m_detailed) {
                m_detailed = false;
                Q_EMIT changed();
            }
            return;
        }
        QVariantList peers;
        for (const QString &line : output.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
            const QStringList f = line.split(QLatin1Char('\t'));
            if (f.size() < 5)
                continue;
            peers << QVariantMap{{QStringLiteral("publicKey"), f.at(0)},
                                 {QStringLiteral("endpoint"), f.at(1) == QLatin1String("(none)") ? QString() : f.at(1)},
                                 {QStringLiteral("latestHandshake"), f.at(2).toDouble()},
                                 {QStringLiteral("rxBytes"), f.at(3).toDouble()},
                                 {QStringLiteral("txBytes"), f.at(4).toDouble()}};
        }
        if (peers != m_peers || !m_detailed) {
            m_peers = peers;
            m_detailed = true;
            Q_EMIT changed();
        }
    });
    QObject::connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        process->deleteLater();
        m_helperFailed = true;
    });
    process->start(QStringLiteral("pkexec"), {QStringLiteral(WIREGUARD_STATUS_HELPER), m_iface});
}
