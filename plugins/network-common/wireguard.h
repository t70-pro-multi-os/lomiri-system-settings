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
#include <QPointer>
#include <QProcess>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include <functional>

typedef struct _GVariant GVariant;
typedef struct _NMConnection NMConnection;

/* A wg-quick configuration file of a NetworkManager WireGuard profile and
 * its secrets (the "wireguard" setting's secrets, as GetSecrets returns
 * them). */
QString wireGuardConfigText(NMConnection *connection, GVariant *secrets);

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
    // addresses ("10.0.0.2/32, fd00::2/128"), dns ("10.0.0.1"), dnsSearch
    // ("example.com"), listenPort, mtu (0: automatic), autoconnect,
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
    // "privateKey", "address", "dns", "dnsSearch", "listenPort", "mtu",
    // "noPeer", "peerKey", "endpoint", "allowedIps", "keepalive",
    // "presharedKey") when a value is not valid; saved() follows.
    Q_INVOKABLE bool save(const QVariantMap &values);
    // A wg-quick configuration file, or a zip archive of them (as the
    // WireGuard apps export), as new profiles; imported() follows, once.
    Q_INVOKABLE void importFile(const QString &path);
    // A configuration as text (a QR code's) as a new profile named name.
    Q_INVOKABLE void importText(const QString &text, const QString &name);
    // Whether text is a WireGuard configuration ([Interface], PrivateKey).
    Q_INVOKABLE bool isConfig(const QString &text) const;
    // The *.conf files that are WireGuard configurations, and the *.zip
    // archives that hold some, in Downloads, Documents and the home folder.
    Q_INVOKABLE QStringList configFiles() const;
    // The profile edited as a wg-quick file in Downloads ("<name>.conf",
    // private, 0600); its path, or "" with error set ("secrets", "file").
    Q_INVOKABLE QString exportConfig();

Q_SIGNALS:
    void uuidChanged();
    void valuesChanged();
    void busyChanged();
    void errorChanged();
    void saved(bool ok, const QString &error, const QString &uuid);
    // count: the profiles added (an archive can hold several).
    void imported(bool ok, const QString &error, const QString &uuid, int count);

private:
    struct Pending;
    friend struct Pending;
    struct Import;

    void importNext(std::shared_ptr<Import> job);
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

/* All WireGuard profiles as a zip archive of wg-quick files in Downloads
 * (wireguard-export.zip), as the WireGuard apps' "Export tunnels to zip
 * file". */
class WireGuardExporter : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    explicit WireGuardExporter(QObject *parent = nullptr);

    bool busy() const { return m_busy; }
    Q_INVOKABLE void exportAll();

Q_SIGNALS:
    void busyChanged();
    void exported(bool ok, const QString &path, const QString &error);

private:
    struct Job;
    void finish(std::shared_ptr<Job> job);
    bool m_busy = false;
};

/* A WireGuard interface's traffic and, per peer, the latest handshake and
 * the bytes received and sent, as the WireGuard apps show them. The
 * interface totals come from sysfs; the per-peer figures from the kernel
 * through `wg show <iface> dump`, which needs root: polkit's pkexec runs
 * lomiri-system-settings' wireguard-peer-status (administrators of the
 * device without a password), which prints no keys but the peers'
 * public ones. */
class WireGuardStatus : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString iface READ iface WRITE setIface NOTIFY ifaceChanged)
    // [{publicKey, endpoint, latestHandshake (seconds since the epoch, 0:
    // never), rxBytes, txBytes}]
    Q_PROPERTY(QVariantList peers READ peers NOTIFY changed)
    Q_PROPERTY(double rxBytes READ rxBytes NOTIFY changed)
    Q_PROPERTY(double txBytes READ txBytes NOTIFY changed)
    // Whether the per-peer figures could be read.
    Q_PROPERTY(bool detailed READ detailed NOTIFY changed)

public:
    explicit WireGuardStatus(QObject *parent = nullptr);

    QString iface() const { return m_iface; }
    void setIface(const QString &iface);
    QVariantList peers() const { return m_peers; }
    double rxBytes() const { return m_rx; }
    double txBytes() const { return m_tx; }
    bool detailed() const { return m_detailed; }

    Q_INVOKABLE void refresh();

Q_SIGNALS:
    void ifaceChanged();
    void changed();

private:
    QString m_iface;
    QVariantList m_peers;
    double m_rx = 0;
    double m_tx = 0;
    bool m_detailed = false;
    bool m_helperFailed = false;
    QPointer<QProcess> m_process;
};

#endif
