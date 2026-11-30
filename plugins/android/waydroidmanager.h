/*
 * Settings > Android: Waydroid's state and settings.
 *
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
 */

#ifndef WAYDROID_MANAGER_H
#define WAYDROID_MANAGER_H

#include <QObject>
#include <QProcess>
#include <QQueue>
#include <QSettings>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <functional>

class QNetworkAccessManager;

/* User-level steps run "waydroid" (session, props, app list) as the user;
 * the few that need root go through pkexec waydroid-manager-helper
 * (waydroid-packaging, polkit org.t70pro.waydroid.*). Steps run one after
 * the other; the first failure stops the rest and sets lastError. */
class WaydroidManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool installed READ installed NOTIFY changed)
    Q_PROPERTY(QString sessionState READ sessionState NOTIFY changed)
    Q_PROPERTY(bool running READ running NOTIFY changed)
    Q_PROPERTY(bool multiWindow READ multiWindow NOTIFY changed)
    Q_PROPERTY(QString navigationMode READ navigationMode NOTIFY changed)
    Q_PROPERTY(int density READ density NOTIFY changed)
    Q_PROPERTY(bool sharedFolders READ sharedFolders NOTIFY changed)
    Q_PROPERTY(bool usbHost READ usbHost NOTIFY changed)
    Q_PROPERTY(bool location READ location NOTIFY changed)
    Q_PROPERTY(bool appLaunchers READ appLaunchers NOTIFY changed)
    Q_PROPERTY(bool bluetoothAllowed READ bluetoothAllowed NOTIFY changed)
    Q_PROPERTY(QString bluetoothStatus READ bluetoothStatus NOTIFY changed)
    Q_PROPERTY(QString systemVersion READ systemVersion NOTIFY changed)
    Q_PROPERTY(QString vendorVersion READ vendorVersion NOTIFY changed)
    Q_PROPERTY(QString updateState READ updateState NOTIFY changed)
    Q_PROPERTY(qint64 updateSize READ updateSize NOTIFY changed)
    Q_PROPERTY(bool restartPending READ restartPending NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString busyText READ busyText NOTIFY changed)
    Q_PROPERTY(QString lastMessage READ lastMessage NOTIFY changed)
    Q_PROPERTY(QString lastError READ lastError NOTIFY changed)
    Q_PROPERTY(QVariantList apps READ apps NOTIFY appsChanged)
    Q_PROPERTY(bool navigationBarAvailable READ navigationBarAvailable CONSTANT)

public:
    explicit WaydroidManager(QObject *parent = nullptr);
    ~WaydroidManager() override;

    bool installed() const { return m_installed; }
    QString sessionState() const { return m_sessionState; }
    bool running() const { return m_sessionState == QLatin1String("RUNNING"); }
    bool multiWindow() const { return m_multiWindow; }
    QString navigationMode() const;
    int density() const;
    bool sharedFolders() const { return cfgBool("shared_folders"); }
    bool usbHost() const { return cfgBool("usb_host"); }
    bool location() const { return cfgBool("location"); }
    bool appLaunchers() const { return cfgBool("app_launchers"); }
    bool bluetoothAllowed() const { return m_bluetoothAllowed; }
    QString bluetoothStatus() const { return m_bluetoothStatus; }
    QString systemVersion() const { return m_systemVersion; }
    QString vendorVersion() const { return m_vendorVersion; }
    QString updateState() const { return m_updateState; }
    qint64 updateSize() const { return m_updateSize; }
    bool restartPending() const { return m_restartPending || m_lxcPending; }
    bool busy() const { return m_current != nullptr || !m_steps.isEmpty(); }
    QString busyText() const { return m_busyText; }
    QString lastMessage() const { return m_lastMessage; }
    QString lastError() const { return m_lastError; }
    QVariantList apps() const { return m_apps; }
    bool navigationBarAvailable() const;

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void startAndroid();
    Q_INVOKABLE void stopAndroid();
    Q_INVOKABLE void restartAndroid();
    Q_INVOKABLE void setMultiWindow(bool on);
    Q_INVOKABLE void setNavigationMode(const QString &mode);
    Q_INVOKABLE void setDensity(int dpi);
    Q_INVOKABLE void setSharedFolders(bool on) { setCfg("shared_folders", on, true); }
    Q_INVOKABLE void setUsbHost(bool on) { setCfg("usb_host", on, true); }
    Q_INVOKABLE void setLocation(bool on) { setCfg("location", on, false); }
    Q_INVOKABLE void setAppLaunchers(bool on) { setCfg("app_launchers", on, false); }
    Q_INVOKABLE void setBluetoothAllowed(bool on);
    Q_INVOKABLE void checkUpdate();
    Q_INVOKABLE void upgrade();
    Q_INVOKABLE void loadApps();
    Q_INVOKABLE void clearAppData(const QString &package);
    Q_INVOKABLE void resetAndroid();
    Q_INVOKABLE void exportLogs();
    Q_INVOKABLE void clearMessages();

    /* Parsers, public for the tests. */
    static QString parseSessionState(const QString &statusOutput);
    static QVariantList parseAppList(const QString &appListOutput);
    static QMap<QString, QString> parseCfg(const QString &cfgText, const QString &section);
    static bool parseBluetoothAllowed(const QString &statusOutput);
    static qint64 parseOtaDatetime(const QByteArray &json, qint64 *size);
    static bool validPackage(const QString &package);

Q_SIGNALS:
    void changed();
    void appsChanged();

private:
    struct Step {
        QString description;          // shown while it runs
        QString program;              // empty: a function step
        QStringList arguments;
        bool detached = false;        // started, not waited for
        int timeoutMs = 120000;
        std::function<bool(int, const QString &)> done; // false stops the queue
        std::function<void()> action; // function step
    };

    void enqueue(const Step &step);
    void runNext();
    void finishCurrent(int code, const QString &output);
    void failQueue(const QString &error);
    Step waydroid(const QString &description, const QStringList &args,
                  std::function<bool(int, const QString &)> done = nullptr);
    Step helper(const QString &description, const QStringList &args,
                std::function<bool(int, const QString &)> done = nullptr);
    Step waitForSession(bool running);
    void enqueueStart();
    void enqueueStop();
    void setCfg(const QString &key, bool on, bool lxc);
    bool cfgBool(const QString &key) const;
    void readCfg();
    void readStatus();
    static QString formatDatetime(const QString &epoch);

    bool m_installed = false;
    QString m_sessionState;
    bool m_multiWindow = true;
    QMap<QString, QString> m_cfg;
    bool m_bluetoothAllowed = true;
    QString m_bluetoothStatus;
    QString m_systemVersion;
    QString m_vendorVersion;
    QString m_updateState;
    qint64 m_updateSize = 0;
    bool m_restartPending = false; // session restart wanted (location, launchers)
    bool m_lxcPending = false;     // lxc config change wanted (usb, shared folders)
    QString m_busyText;
    QString m_lastMessage;
    QString m_lastError;
    QVariantList m_apps;

    QQueue<Step> m_steps;
    QProcess *m_current = nullptr;
    Step m_currentStep;
    QTimer m_pollTimer;
    int m_pollLeft = 0;
    QSettings m_settings;
    QNetworkAccessManager *m_network = nullptr;
};

#endif // WAYDROID_MANAGER_H
