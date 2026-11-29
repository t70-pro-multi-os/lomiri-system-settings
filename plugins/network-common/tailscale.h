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
#include <QProcess>
#include <QString>
#include <QStringList>

/* Tailscale, when installed (the tailscale snap's /snap/bin/tailscale, or a
 * deb's): its state from `tailscale status --json`, on and off with
 * `tailscale up` and `tailscale down`, and logging in, whose page opens in
 * the browser. tailscaled lets its operator do these without root; the first
 * time, polkit's pkexec runs lomiri-system-settings' tailscale-set-operator
 * to make the user the operator (`tailscale set --operator=<user>`). */
class Tailscale : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available CONSTANT)
    // tailscaled's BackendState: "Running", "Stopped", "NeedsLogin",
    // "NeedsMachineAuth", "Starting", "NoState"; "" when tailscaled does not
    // answer.
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(QString hostName READ hostName NOTIFY changed)
    Q_PROPERTY(QString tailnet READ tailnet NOTIFY changed)
    Q_PROPERTY(QStringList addresses READ addresses NOTIFY changed)
    Q_PROPERTY(int peersOnline READ peersOnline NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    // "daemon" (tailscaled does not answer), "operator" (could not become
    // its operator), or tailscale's own message.
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)

public:
    explicit Tailscale(QObject *parent = nullptr);

    bool available() const { return !m_cli.isEmpty(); }
    QString state() const { return m_state; }
    QString hostName() const { return m_hostName; }
    QString tailnet() const { return m_tailnet; }
    QStringList addresses() const { return m_addresses; }
    int peersOnline() const { return m_peersOnline; }
    bool busy() const { return m_busy; }
    QString error() const { return m_error; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void setRunning(bool running);
    Q_INVOKABLE void login();

Q_SIGNALS:
    void changed();
    void busyChanged();
    void errorChanged();
    // A login page to open in the browser.
    void loginUrl(const QString &url);

private:
    void run(const QStringList &args, bool mayBecomeOperator);
    void finished(const QStringList &args, bool mayBecomeOperator, int code, const QString &output);
    void becomeOperator(const QStringList &retry);
    void setBusy(bool busy);
    void setError(const QString &error);

    QString m_cli;
    QString m_state;
    QString m_hostName;
    QString m_tailnet;
    QStringList m_addresses;
    int m_peersOnline = 0;
    bool m_busy = false;
    bool m_refreshing = false;
    QString m_error;
    QString m_lastUrl;
};

#endif
