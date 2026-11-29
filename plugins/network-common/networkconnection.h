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

#ifndef LSS_NETWORK_CONNECTION_H
#define LSS_NETWORK_CONNECTION_H

#include <QObject>
#include <QString>
#include <QVariantMap>

/* One NetworkManager connection profile (a saved Wi-Fi network, an Ethernet
 * profile, a mobile data connection) with the settings Android offers for a
 * network: connect automatically, metered, MAC address privacy (Wi-Fi), IP
 * settings (DHCP or static), DNS servers (automatic or custom) and the proxy
 * (none, manual, or a PAC URL). Changes go
 * to NetworkManager (Settings.Connection.Update2, saved to disk); a network
 * in use takes them with Device.Reapply, or reconnects when Reapply cannot
 * take them (a new MAC address). */
class NetworkConnection : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString uuid READ uuid WRITE setUuid NOTIFY uuidChanged)
    Q_PROPERTY(bool valid READ valid NOTIFY changed)
    Q_PROPERTY(QString name READ name NOTIFY changed)
    // "wifi", "ethernet", "gsm" or "other".
    Q_PROPERTY(QString type READ type NOTIFY changed)
    // "connected", "connecting", "deactivating" or "" (not in use).
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(bool active READ active NOTIFY changed)
    // A device can use it now (a saved Wi-Fi network in range).
    Q_PROPERTY(bool available READ available NOTIFY changed)
    // Seconds since 1970 of its last use, 0 for never.
    Q_PROPERTY(qint64 lastUsed READ lastUsed NOTIFY changed)
    // A Wi-Fi network with a password.
    Q_PROPERTY(bool secured READ secured NOTIFY changed)
    // {autoconnect (bool), metered ("auto", "yes", "no"), mac ("random",
    // "device"; Wi-Fi), ipMethod ("dhcp", "static", "other"), address,
    // prefix (int), gateway, dnsMode ("auto", "custom"), dns [servers],
    // proxyMode ("none", "manual", "auto"), proxyHost, proxyPort,
    // proxyExclude ("a.com,*.b.com"), proxyPac}
    Q_PROPERTY(QVariantMap settings READ settings NOTIFY settingsChanged)
    // The device's status while in use (NetworkClient::deviceStatus), else
    // empty.
    Q_PROPERTY(QVariantMap status READ status NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    // After loadPassword(): a Wi-Fi network's password.
    Q_PROPERTY(QString password READ password NOTIFY passwordChanged)

public:
    explicit NetworkConnection(QObject *parent = nullptr);

    QString uuid() const { return m_uuid; }
    void setUuid(const QString &uuid);
    bool valid() const;
    QString name() const;
    QString type() const;
    QString state() const;
    bool active() const;
    bool available() const;
    qint64 lastUsed() const;
    bool secured() const;
    QVariantMap settings() const { return m_settings; }
    QVariantMap status() const;
    bool busy() const { return m_busy; }
    QString error() const { return m_error; }
    QString password() const { return m_password; }

    // Saves the given settings keys (as in settings); false, with error set,
    // when a value is not valid. applied() follows.
    Q_INVOKABLE bool apply(const QVariantMap &values);
    Q_INVOKABLE void forget();
    Q_INVOKABLE void connectNow();
    Q_INVOKABLE void disconnectNow();
    Q_INVOKABLE void loadPassword();
    // An IPv4 (4), IPv6 (6) or either (0) address.
    Q_INVOKABLE bool isAddress(const QString &text, int family = 0) const;

Q_SIGNALS:
    void uuidChanged();
    void changed();
    void settingsChanged();
    void busyChanged();
    void errorChanged();
    void passwordChanged();
    void applied(bool ok, const QString &error);
    void forgotten(bool ok, const QString &error);

private:
    struct Pending;
    friend struct Pending;

    void refresh();
    QVariantMap readSettings() const;
    void setBusy(bool busy);
    void setError(const QString &error);
    void finish(bool ok, const QString &error);
    void afterUpdate(int follow);
    // Activates the profile; applied() follows when report is set.
    void activate(bool report);

    QString m_uuid;
    bool m_busy = false;
    QString m_error;
    QString m_password;
    QVariantMap m_settings;
};

#endif
