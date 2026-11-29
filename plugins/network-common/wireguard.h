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

#ifndef LSS_NETWORK_WIREGUARD_H
#define LSS_NETWORK_WIREGUARD_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>

typedef struct _GVariant GVariant;

/* A WireGuard VPN as NetworkManager has it natively (connection type
 * "wireguard"): made from a wg-quick configuration file (as nmcli connection
 * import type wireguard), or entered by hand, and edited. The private key and
 * preshared keys are secrets NetworkManager keeps (root-only keyfile); they
 * reach QML only when generated here for a new key, and are never logged. */
class WireGuardEditor : public QObject
{
    Q_OBJECT
    // The profile edited; empty for a new one.
    Q_PROPERTY(QString uuid READ uuid WRITE setUuid NOTIFY uuidChanged)
    // {name, iface, publicKey (from the private key), hasPrivateKey,
    // addresses ("10.0.0.2/32, fd00::2/128"), dns ("10.0.0.1"), listenPort,
    // peers [{publicKey, endpoint, allowedIps ("0.0.0.0/0, ::/0"),
    // keepalive, hasPresharedKey}]}
    Q_PROPERTY(QVariantMap values READ values NOTIFY valuesChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)

public:
    explicit WireGuardEditor(QObject *parent = nullptr);
    ~WireGuardEditor();

    QString uuid() const { return m_uuid; }
    void setUuid(const QString &uuid);
    QVariantMap values() const { return m_values; }
    bool busy() const { return m_busy; }
    QString error() const { return m_error; }

    // A new key pair: {privateKey, publicKey}, base64.
    Q_INVOKABLE QVariantMap generateKeyPair() const;
    // The public key of a base64 private key, empty if it is not one.
    Q_INVOKABLE QString publicKey(const QString &privateKey) const;
    // Saves the values (as values; privateKey and each peer's presharedKey
    // empty keep the saved ones). False with error set ("name",
    // "privateKey", "address", "dns", "listenPort", "noPeer", "peerKey",
    // "endpoint", "allowedIps", "keepalive", "presharedKey") when a value is
    // not valid; saved() follows.
    Q_INVOKABLE bool save(const QVariantMap &values);
    // A wg-quick configuration file as a new profile; imported() follows.
    Q_INVOKABLE void importFile(const QString &path);
    // The *.conf files in Downloads, Documents and the home folder that are
    // WireGuard configurations ([Interface] and PrivateKey).
    Q_INVOKABLE QStringList configFiles() const;

Q_SIGNALS:
    void uuidChanged();
    void valuesChanged();
    void busyChanged();
    void errorChanged();
    void saved(bool ok, const QString &error, const QString &uuid);
    void imported(bool ok, const QString &error, const QString &uuid);

private:
    struct Pending;
    friend struct Pending;

    void load();
    void loadSecrets();
    void setBusy(bool busy);
    void setError(const QString &error);
    QString freeInterfaceName() const;

    QString m_uuid;
    QVariantMap m_values;
    bool m_busy = false;
    QString m_error;
    // The saved secrets ({private-key, peers [{public-key, preshared-key}]}),
    // kept to carry them over when one of them changes.
    GVariant *m_secrets = nullptr;
};

#endif
