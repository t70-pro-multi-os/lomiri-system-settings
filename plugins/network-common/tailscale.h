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

#ifndef LSS_NETWORK_TAILSCALE_H
#define LSS_NETWORK_TAILSCALE_H

#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include <functional>

/* Tailscale, when installed (the tailscale snap's /snap/bin/tailscale, or a
 * deb's), with what its apps offer: accounts (profiles: switch, add, also
 * on a custom coordination server such as Headscale or with an auth key,
 * rename, log out, remove), the connection, the exit node (none, the best
 * available, any node, Mullvad's by location; LAN access; running as one),
 * DNS, subnets (using them and advertising routes), the device's name,
 * incoming connections, Tailscale SSH, the web client, Taildrop (sending,
 * and receiving into Downloads through a user service), the devices of the
 * tailnet, ping, tailnet lock, network check, health and bug reports.
 *
 * Everything goes through the tailscale CLI, asynchronously. Settings are
 * changed with `tailscale set`, and read back from `tailscale debug prefs`
 * and `tailscale status --json`. tailscaled lets its operator do this
 * without root; the first time, polkit's pkexec runs lomiri-system-settings'
 * tailscale-set-operator to make the user the operator. */
class Tailscale : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available CONSTANT)
    // Installed as a snap: snapd keeps it up to date.
    Q_PROPERTY(bool snap READ snap CONSTANT)
    // tailscaled's BackendState: "Running", "Stopped", "NeedsLogin",
    // "NeedsMachineAuth", "Starting", "NoState"; "" when tailscaled does not
    // answer.
    Q_PROPERTY(QString state READ state NOTIFY changed)
    // This device, as a peer of TailscaleParse::status().
    Q_PROPERTY(QVariantMap self READ self NOTIFY changed)
    // The other devices, sorted by name.
    Q_PROPERTY(QVariantList peers READ peers NOTIFY changed)
    // {version, tailnet, magicDNSSuffix, magicDNSEnabled, health (tailscaled's
    // warnings), authUrl, offeredRoutes [{route, via [peer names], local
    // (a network this device is on already)}]}.
    Q_PROPERTY(QVariantMap info READ info NOTIFY changed)
    // TailscaleParse::prefs().
    Q_PROPERTY(QVariantMap prefs READ prefs NOTIFY prefsChanged)
    // TailscaleParse::profiles().
    Q_PROPERTY(QVariantList profiles READ profiles NOTIFY profilesChanged)
    // The exit node `tailscale exit-node suggest` names, after
    // suggestExitNode().
    Q_PROPERTY(QString suggestedExitNode READ suggestedExitNode NOTIFY suggestedExitNodeChanged)
    // Whether the Taildrop receiver (a user service) runs.
    Q_PROPERTY(bool taildropReceive READ taildropReceive NOTIFY taildropReceiveChanged)
    // The page a login waits on, while it waits.
    Q_PROPERTY(QString loginUrl READ loginUrl NOTIFY loginUrlChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    // "daemon" (tailscaled does not answer), "operator" (could not become
    // its operator), or tailscale's own message.
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)

public:
    explicit Tailscale(QObject *parent = nullptr);
    ~Tailscale();

    bool available() const { return !m_cli.isEmpty(); }
    bool snap() const { return m_cli.startsWith(QLatin1String("/snap/")); }
    QString state() const { return m_state; }
    QVariantMap self() const { return m_self; }
    QVariantList peers() const { return m_peers; }
    QVariantMap info() const { return m_info; }
    QVariantMap prefs() const { return m_prefs; }
    QVariantList profiles() const { return m_profiles; }
    QString suggestedExitNode() const { return m_suggested; }
    bool taildropReceive() const { return m_taildrop; }
    QString loginUrl() const { return m_loginUrl; }
    bool busy() const { return m_busy > 0; }
    QString error() const { return m_error; }

    // Status, preferences and accounts again.
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void setRunning(bool running);
    // `tailscale set --<flag>=<value>`: accept-dns, accept-routes,
    // advertise-exit-node, advertise-routes (a list), exit-node,
    // exit-node-allow-lan-access, hostname, nickname, shields-up, ssh,
    // webclient, update-check, auto-update.
    Q_INVOKABLE void set(const QString &flag, const QVariant &value);
    // "" for none, "auto:any" for the best available, or a node's IP.
    Q_INVOKABLE void setExitNode(const QString &node);
    // A new account (profile): `tailscale login`, on the given control
    // server ("" for Tailscale's) and with an auth key ("" to log in in the
    // browser), named nickname ("" for none), using the tailnet's subnets or
    // not (on by default, as in the Android app). loginUrl then holds the
    // page to visit.
    Q_INVOKABLE void login(const QString &server, const QString &authKey, const QString &nickname,
                           bool acceptRoutes = true);
    // The current account again (`tailscale up --force-reauth`).
    Q_INVOKABLE void reauthenticate();
    // Stops waiting on a login.
    Q_INVOKABLE void cancelLogin();
    Q_INVOKABLE void logout();
    Q_INVOKABLE void switchProfile(const QString &id);
    Q_INVOKABLE void removeProfile(const QString &id);
    Q_INVOKABLE void suggestExitNode();
    // `tailscale ping`: pingResult() for each pong, pingFinished() at the end.
    Q_INVOKABLE void ping(const QString &target);
    Q_INVOKABLE void stopPing();
    // Taildrop: `tailscale file cp <path> <target>:`; fileSent() follows.
    Q_INVOKABLE void sendFile(const QString &path, const QString &target);
    Q_INVOKABLE void setTaildropReceive(bool on);
    // Diagnostics, each answered by its signal.
    Q_INVOKABLE void netcheck();
    Q_INVOKABLE void dnsStatus();
    Q_INVOKABLE void lockStatus();
    Q_INVOKABLE void bugReport();

Q_SIGNALS:
    void changed();
    void prefsChanged();
    void profilesChanged();
    void suggestedExitNodeChanged();
    void taildropReceiveChanged();
    void loginUrlChanged();
    void busyChanged();
    void errorChanged();
    // TailscaleParse::pingLine() of each pong, or {ok: false, text} for
    // another line (a timeout).
    void pingResult(const QVariantMap &result);
    void pingFinished(bool ok);
    void fileSent(bool ok, const QString &message);
    void netcheckFinished(bool ok, const QString &text);
    void dnsStatusFinished(const QVariantMap &status);
    void lockStatusFinished(const QVariantMap &status);
    void bugReportFinished(bool ok, const QString &id);
    // A change through set(), login() and the like has finished.
    void done(const QString &what, bool ok);

private:
    using Callback = std::function<void(int code, const QString &output)>;
    // Runs the CLI. mutating: counts towards busy, clears and sets error,
    // and makes the user the operator when tailscaled refuses.
    QProcess *run(const QStringList &args, bool mutating, Callback callback, bool mayBecomeOperator = true);
    void finished(const QStringList &args, bool mutating, int code, const QString &output, Callback callback,
                  bool mayBecomeOperator);
    void change(const QStringList &args, const QString &what);
    void becomeOperator(const QStringList &retry, Callback callback);
    void readTaildrop();
    void setLoginUrl(const QString &url);
    void addBusy(int delta);
    void setError(const QString &error);

    QString m_cli;
    QString m_state;
    QVariantMap m_self;
    QVariantList m_peers;
    QVariantMap m_info;
    QVariantMap m_prefs;
    QVariantList m_profiles;
    QString m_suggested;
    bool m_taildrop = false;
    QString m_loginUrl;
    int m_busy = 0;
    int m_refreshing = 0;
    QString m_error;
    QPointer<QProcess> m_login;
    QPointer<QProcess> m_ping;
    QString m_authKeyFile;
};

#endif
