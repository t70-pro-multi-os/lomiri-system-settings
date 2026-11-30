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

#include "waydroidmanager.h"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSharedPointer>
#include <QUrl>

namespace {
// Overridable for the tests.
QString env(const char *name, const char *fallback)
{
    const QByteArray v = qgetenv(name);
    return v.isEmpty() ? QString::fromLatin1(fallback) : QString::fromLocal8Bit(v);
}
QString workDir() { return env("WAYDROID_MANAGER_WORK", "/var/lib/waydroid"); }
QString waydroidProgram() { return env("WAYDROID_MANAGER_WAYDROID", "waydroid"); }
QString pkexecProgram() { return env("WAYDROID_MANAGER_PKEXEC", "pkexec"); }
QString helperPath() { return env("WAYDROID_MANAGER_HELPER", "/usr/libexec/waydroid-manager-helper"); }
const char *kNavSchemaFile = "/usr/share/glib-2.0/schemas/com.lomiri.Shell.Android.gschema.xml";
}

WaydroidManager::WaydroidManager(QObject *parent)
    : QObject(parent)
    , m_settings(QStringLiteral("lomiri-system-settings"), QStringLiteral("android"))
{
    m_pollTimer.setSingleShot(true);
    refresh();
}

WaydroidManager::~WaydroidManager()
{
    if (m_current) {
        m_current->disconnect(this);
        if (m_current->state() != QProcess::NotRunning) {
            m_current->kill();
            m_current->waitForFinished(1000);
        }
        delete m_current;
    }
}

/* ---------- parsers ---------- */

QString WaydroidManager::parseSessionState(const QString &out)
{
    static const QRegularExpression re(QStringLiteral("^Session:\\s*(\\S+)"),
                                       QRegularExpression::MultilineOption);
    const auto m = re.match(out);
    return m.hasMatch() ? m.captured(1) : QStringLiteral("UNKNOWN");
}

QVariantList WaydroidManager::parseAppList(const QString &out)
{
    QVariantList apps;
    QString name;
    for (const QString &raw : out.split(QLatin1Char('\n'))) {
        const QString line = raw.trimmed();
        if (line.startsWith(QLatin1String("Name:"))) {
            name = line.mid(5).trimmed();
        } else if (line.startsWith(QLatin1String("packageName:"))) {
            const QString pkg = line.mid(12).trimmed();
            if (validPackage(pkg)) {
                QVariantMap app;
                app[QStringLiteral("name")] = name.isEmpty() ? pkg : name;
                app[QStringLiteral("packageName")] = pkg;
                apps.append(app);
            }
            name.clear();
        }
    }
    std::sort(apps.begin(), apps.end(), [](const QVariant &a, const QVariant &b) {
        return QString::localeAwareCompare(a.toMap().value(QStringLiteral("name")).toString(),
                                           b.toMap().value(QStringLiteral("name")).toString()) < 0;
    });
    return apps;
}

QMap<QString, QString> WaydroidManager::parseCfg(const QString &text, const QString &section)
{
    QMap<QString, QString> values;
    QString current;
    for (const QString &raw : text.split(QLatin1Char('\n'))) {
        const QString line = raw.trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#')) || line.startsWith(QLatin1Char(';')))
            continue;
        if (line.startsWith(QLatin1Char('[')) && line.endsWith(QLatin1Char(']'))) {
            current = line.mid(1, line.size() - 2).trimmed();
            continue;
        }
        if (current != section)
            continue;
        const int eq = line.indexOf(QLatin1Char('='));
        if (eq > 0)
            values.insert(line.left(eq).trimmed(), line.mid(eq + 1).trimmed());
    }
    return values;
}

bool WaydroidManager::parseBluetoothAllowed(const QString &out)
{
    return !out.trimmed().startsWith(QLatin1String("off"));
}

qint64 WaydroidManager::parseOtaDatetime(const QByteArray &json, qint64 *size)
{
    const QJsonObject root = QJsonDocument::fromJson(json).object();
    const QJsonArray response = root.value(QStringLiteral("response")).toArray();
    if (response.isEmpty())
        return -1;
    const QJsonObject first = response.first().toObject();
    if (size)
        *size = static_cast<qint64>(first.value(QStringLiteral("size")).toDouble());
    const QJsonValue dt = first.value(QStringLiteral("datetime"));
    return dt.isString() ? dt.toString().toLongLong() : static_cast<qint64>(dt.toDouble(-1));
}

bool WaydroidManager::validPackage(const QString &package)
{
    static const QRegularExpression re(QStringLiteral("^[A-Za-z][A-Za-z0-9_]*(\\.[A-Za-z0-9_]+)+$"));
    return re.match(package).hasMatch();
}

QString WaydroidManager::formatDatetime(const QString &epoch)
{
    bool ok = false;
    const qint64 secs = epoch.toLongLong(&ok);
    if (!ok || secs <= 0)
        return QString();
    return QLocale().toString(QDateTime::fromSecsSinceEpoch(secs).date(), QLocale::ShortFormat);
}

/* ---------- state ---------- */

QString WaydroidManager::navigationMode() const
{
    return m_settings.value(QStringLiteral("navigationMode")).toString();
}

int WaydroidManager::density() const
{
    return m_settings.value(QStringLiteral("density"), 0).toInt();
}

bool WaydroidManager::navigationBarAvailable() const
{
    return QFileInfo::exists(QString::fromLatin1(kNavSchemaFile));
}

bool WaydroidManager::cfgBool(const QString &key) const
{
    return m_cfg.value(key, QStringLiteral("True")) != QLatin1String("False");
}

void WaydroidManager::readCfg()
{
    QFile f(workDir() + QStringLiteral("/waydroid.cfg"));
    m_installed = f.open(QIODevice::ReadOnly);
    const QString text = m_installed ? QString::fromUtf8(f.readAll()) : QString();
    m_cfg = parseCfg(text, QStringLiteral("waydroid"));
    m_systemVersion = formatDatetime(m_cfg.value(QStringLiteral("system_datetime")));
    m_vendorVersion = formatDatetime(m_cfg.value(QStringLiteral("vendor_datetime")));
    m_bluetoothAllowed = !QFileInfo::exists(workDir() + QStringLiteral("/bluetooth-handover.disabled"));
    m_bluetoothStatus = m_bluetoothAllowed ? QStringLiteral("on") : QStringLiteral("off");

    if (!running()) {
        // What the next start uses: waydroid.cfg [properties], else the base
        // props (0019 makes multi-window the default).
        const auto props = parseCfg(text, QStringLiteral("properties"));
        QString mw = props.value(QStringLiteral("persist.waydroid.multi_windows"));
        if (mw.isEmpty()) {
            QFile base(workDir() + QStringLiteral("/waydroid_base.prop"));
            if (base.open(QIODevice::ReadOnly)) {
                for (const QByteArray &line : base.readAll().split('\n')) {
                    if (line.startsWith("persist.waydroid.multi_windows="))
                        mw = QString::fromLatin1(line.mid(31)).trimmed();
                }
            }
        }
        if (!mw.isEmpty())
            m_multiWindow = (mw == QLatin1String("true"));
    }
}

void WaydroidManager::refresh()
{
    readCfg();
    Q_EMIT changed();
    if (!m_installed)
        return;
    enqueue(waydroid(QString(), {QStringLiteral("status")}, [this](int, const QString &out) {
        m_sessionState = parseSessionState(out);
        readCfg();
        return true;
    }));
    Step mw = waydroid(QString(), {QStringLiteral("prop"), QStringLiteral("get"),
                                   QStringLiteral("persist.waydroid.multi_windows")},
                       [this](int code, const QString &out) {
        const QString v = out.trimmed().split(QLatin1Char('\n')).last().trimmed();
        if (code == 0 && (v == QLatin1String("true") || v == QLatin1String("false")))
            m_multiWindow = (v == QLatin1String("true"));
        return true; // not running: keep what readCfg found
    });
    enqueue(mw);
}

void WaydroidManager::clearMessages()
{
    m_lastMessage.clear();
    m_lastError.clear();
    Q_EMIT changed();
}

/* ---------- step queue ---------- */

WaydroidManager::Step WaydroidManager::waydroid(const QString &description, const QStringList &args,
                                                std::function<bool(int, const QString &)> done)
{
    Step s;
    s.description = description;
    s.program = waydroidProgram();
    s.arguments = args;
    s.done = done ? done : [](int code, const QString &) { return code == 0; };
    return s;
}

WaydroidManager::Step WaydroidManager::helper(const QString &description, const QStringList &args,
                                              std::function<bool(int, const QString &)> done)
{
    Step s;
    s.description = description;
    s.program = pkexecProgram();
    s.arguments = QStringList{helperPath()} + args;
    s.done = done ? done : [](int code, const QString &) { return code == 0; };
    return s;
}

WaydroidManager::Step WaydroidManager::waitForSession(bool wantRunning)
{
    Step s;
    s.description = wantRunning ? QStringLiteral("starting") : QStringLiteral("stopping");
    s.action = [this, wantRunning]() {
        m_pollLeft = 45; // 45 x 2 s
        auto poll = QSharedPointer<std::function<void()>>::create();
        *poll = [this, wantRunning, poll]() {
            auto *p = new QProcess(this);
            connect(p, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
                    [this, p, wantRunning, poll](int, QProcess::ExitStatus) {
                m_sessionState = parseSessionState(QString::fromUtf8(p->readAllStandardOutput()));
                p->deleteLater();
                Q_EMIT changed();
                if (running() == wantRunning) {
                    finishCurrent(0, QString());
                } else if (--m_pollLeft > 0) {
                    QTimer::singleShot(2000, this, [poll]() { (*poll)(); });
                } else {
                    finishCurrent(1, wantRunning ? QStringLiteral("Android did not start")
                                                 : QStringLiteral("Android did not stop"));
                }
            });
            p->start(waydroidProgram(), {QStringLiteral("status")});
        };
        (*poll)();
    };
    s.done = [](int code, const QString &) { return code == 0; };
    return s;
}

void WaydroidManager::enqueue(const Step &step)
{
    m_steps.enqueue(step);
    if (!m_current && m_steps.size() == 1)
        runNext();
    Q_EMIT changed();
}

void WaydroidManager::runNext()
{
    if (m_current || m_steps.isEmpty()) {
        Q_EMIT changed();
        return;
    }
    m_currentStep = m_steps.dequeue();
    m_busyText = m_currentStep.description;
    Q_EMIT changed();

    if (m_currentStep.action) {
        m_current = new QProcess(this); // placeholder: marks the queue busy
        m_currentStep.action();
        return;
    }
    if (m_currentStep.detached) {
        const bool ok = QProcess::startDetached(m_currentStep.program, m_currentStep.arguments);
        m_current = new QProcess(this);
        QTimer::singleShot(0, this, [this, ok]() {
            finishCurrent(ok ? 0 : 1, ok ? QString() : QStringLiteral("could not start waydroid"));
        });
        return;
    }
    m_current = new QProcess(this);
    m_current->setProcessChannelMode(QProcess::MergedChannels);
    connect(m_current, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this](int code, QProcess::ExitStatus status) {
        const QString out = QString::fromUtf8(m_current->readAll());
        finishCurrent(status == QProcess::NormalExit ? code : 255, out);
    });
    connect(m_current, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            finishCurrent(127, m_currentStep.program + QStringLiteral(": not found"));
    });
    const int timeout = m_currentStep.timeoutMs;
    QProcess *proc = m_current;
    QTimer::singleShot(timeout, proc, [proc]() {
        if (proc->state() != QProcess::NotRunning)
            proc->kill();
    });
    m_current->start(m_currentStep.program, m_currentStep.arguments);
}

void WaydroidManager::finishCurrent(int code, const QString &output)
{
    if (!m_current)
        return;
    QProcess *proc = m_current;
    m_current = nullptr;
    proc->disconnect(this);
    proc->deleteLater();

    const Step step = m_currentStep;
    m_currentStep = Step();
    m_busyText.clear();
    const bool ok = step.done ? step.done(code, output) : code == 0;
    if (!ok) {
        QString err = output.trimmed();
        if (err.isEmpty())
            err = QStringLiteral("exit code %1").arg(code);
        // pkexec: 126 = not authorized / dismissed, 127 = not authorized
        if (step.program == pkexecProgram() && (code == 126 || code == 127))
            err = QStringLiteral("not authorized");
        failQueue(err);
        return;
    }
    runNext();
}

void WaydroidManager::failQueue(const QString &error)
{
    m_steps.clear();
    m_lastError = error.split(QLatin1Char('\n')).last();
    Q_EMIT changed();
}

/* ---------- actions ---------- */

void WaydroidManager::enqueueStart()
{
    // The command is picked when the step runs: a mode switch queued before
    // it (setMultiWindow) decides whether the full UI window opens.
    Step s;
    s.description = QStringLiteral("starting");
    s.action = [this]() {
        const QStringList args = m_multiWindow
                ? QStringList{QStringLiteral("session"), QStringLiteral("start")}
                : QStringList{QStringLiteral("show-full-ui")};
        const bool ok = QProcess::startDetached(waydroidProgram(), args);
        finishCurrent(ok ? 0 : 1, ok ? QString() : QStringLiteral("could not start waydroid"));
    };
    s.done = [](int code, const QString &) { return code == 0; };
    enqueue(s);
    enqueue(waitForSession(true));
}

void WaydroidManager::enqueueStop()
{
    enqueue(waydroid(QStringLiteral("stopping"), {QStringLiteral("session"), QStringLiteral("stop")},
                     [](int, const QString &) { return true; }));
    enqueue(waitForSession(false));
}

void WaydroidManager::startAndroid()
{
    clearMessages();
    enqueueStart();
}

void WaydroidManager::stopAndroid()
{
    clearMessages();
    enqueueStop();
}

void WaydroidManager::restartAndroid()
{
    clearMessages();
    if (running())
        enqueueStop();
    if (m_lxcPending) {
        enqueue(helper(QStringLiteral("applying"), {QStringLiteral("apply")}));
    }
    Step clear;
    clear.action = [this]() {
        m_restartPending = m_lxcPending = false;
        finishCurrent(0, QString());
    };
    enqueue(clear);
    enqueueStart();
}

void WaydroidManager::setMultiWindow(bool on)
{
    if (on == m_multiWindow && running())
        return;
    clearMessages();
    if (!running())
        enqueueStart();
    enqueue(waydroid(QStringLiteral("switching"),
                     {QStringLiteral("prop"), QStringLiteral("set"),
                      QStringLiteral("persist.waydroid.multi_windows"),
                      on ? QStringLiteral("true") : QStringLiteral("false")},
                     [this, on](int code, const QString &) {
        if (code == 0)
            m_multiWindow = on;
        return code == 0;
    }));
    // The composer reads the mode when Android starts.
    enqueueStop();
    enqueueStart();
}

void WaydroidManager::setNavigationMode(const QString &mode)
{
    if (mode != QLatin1String("threebutton") && mode != QLatin1String("gestural"))
        return;
    clearMessages();
    if (!running())
        enqueueStart();
    enqueue(helper(QStringLiteral("applying"), {QStringLiteral("nav-mode"), mode},
                   [this, mode](int code, const QString &) {
        if (code == 0)
            m_settings.setValue(QStringLiteral("navigationMode"), mode);
        return code == 0;
    }));
}

void WaydroidManager::setDensity(int dpi)
{
    clearMessages();
    if (!running())
        enqueueStart();
    const QString arg = dpi <= 0 ? QStringLiteral("reset") : QString::number(dpi);
    enqueue(helper(QStringLiteral("applying"), {QStringLiteral("density"), arg},
                   [this, dpi](int code, const QString &) {
        if (code == 0)
            m_settings.setValue(QStringLiteral("density"), dpi <= 0 ? 0 : dpi);
        return code == 0;
    }));
}

void WaydroidManager::setCfg(const QString &key, bool on, bool lxc)
{
    if (cfgBool(key) == on)
        return;
    clearMessages();
    enqueue(helper(QStringLiteral("applying"),
                   {QStringLiteral("set-cfg"), key, on ? QStringLiteral("True") : QStringLiteral("False")},
                   [this, lxc](int code, const QString &) {
        readCfg();
        if (code == 0 && m_installed) {
            if (lxc)
                m_lxcPending = true;
            else if (running())
                m_restartPending = true;
        }
        return code == 0;
    }));
}

void WaydroidManager::setBluetoothAllowed(bool on)
{
    if (on == m_bluetoothAllowed)
        return;
    clearMessages();
    enqueue(helper(QStringLiteral("applying"), {QStringLiteral("bluetooth"),
                                               on ? QStringLiteral("on") : QStringLiteral("off")},
                   [this](int code, const QString &) {
        readCfg();
        return code == 0;
    }));
}

void WaydroidManager::checkUpdate()
{
    clearMessages();
    readCfg();
    const QString systemUrl = m_cfg.value(QStringLiteral("system_ota"));
    const QString vendorUrl = m_cfg.value(QStringLiteral("vendor_ota"));
    if (systemUrl.isEmpty() && vendorUrl.isEmpty()) {
        m_updateState = QStringLiteral("none");
        Q_EMIT changed();
        return;
    }
    if (!m_network)
        m_network = new QNetworkAccessManager(this);
    m_updateState = QStringLiteral("checking");
    m_updateSize = 0;
    Q_EMIT changed();

    struct Pending { int left = 0; bool newer = false; bool failed = false; qint64 size = 0; };
    auto pending = QSharedPointer<Pending>::create();
    const QList<QPair<QString, QString>> channels{
        {systemUrl, m_cfg.value(QStringLiteral("system_datetime"))},
        {vendorUrl, m_cfg.value(QStringLiteral("vendor_datetime"))}};
    for (const auto &ch : channels)
        if (!ch.first.isEmpty())
            pending->left++;
    for (const auto &ch : channels) {
        if (ch.first.isEmpty())
            continue;
        const qint64 installed = ch.second.toLongLong();
        QNetworkReply *reply = m_network->get(QNetworkRequest(QUrl(ch.first)));
        connect(reply, &QNetworkReply::finished, this, [this, reply, pending, installed]() {
            reply->deleteLater();
            if (reply->error() != QNetworkReply::NoError) {
                pending->failed = true;
            } else {
                qint64 size = 0;
                const qint64 dt = parseOtaDatetime(reply->readAll(), &size);
                if (dt < 0)
                    pending->failed = true;
                else if (dt > installed) {
                    pending->newer = true;
                    pending->size += size;
                }
            }
            if (--pending->left == 0) {
                m_updateSize = pending->size;
                m_updateState = pending->newer ? QStringLiteral("available")
                              : pending->failed ? QStringLiteral("failed")
                                                : QStringLiteral("latest");
                Q_EMIT changed();
            }
        });
    }
}

void WaydroidManager::upgrade()
{
    clearMessages();
    if (running())
        enqueueStop();
    Step up = helper(QStringLiteral("updating"), {QStringLiteral("upgrade")},
                     [this](int code, const QString &) {
        readCfg();
        if (code == 0)
            m_updateState = QStringLiteral("latest");
        return code == 0;
    });
    up.timeoutMs = 3600 * 1000;
    enqueue(up);
    enqueueStart();
}

void WaydroidManager::loadApps()
{
    if (!running()) {
        m_apps.clear();
        Q_EMIT appsChanged();
        return;
    }
    enqueue(waydroid(QStringLiteral("loading"), {QStringLiteral("app"), QStringLiteral("list")},
                     [this](int code, const QString &out) {
        if (code == 0) {
            m_apps = parseAppList(out);
            Q_EMIT appsChanged();
        }
        return code == 0;
    }));
}

void WaydroidManager::clearAppData(const QString &package)
{
    if (!validPackage(package))
        return;
    clearMessages();
    enqueue(helper(QStringLiteral("clearing"), {QStringLiteral("clear-app"), package},
                   [this, package](int code, const QString &) {
        if (code == 0)
            m_lastMessage = QStringLiteral("cleared:") + package;
        return code == 0;
    }));
}

void WaydroidManager::resetAndroid()
{
    clearMessages();
    if (running())
        enqueueStop();
    enqueue(helper(QStringLiteral("resetting"), {QStringLiteral("reset")},
                   [this](int code, const QString &) {
        if (code == 0) {
            m_apps.clear();
            Q_EMIT appsChanged();
            m_lastMessage = QStringLiteral("reset");
        }
        return code == 0;
    }));
}

void WaydroidManager::exportLogs()
{
    clearMessages();
    enqueue(helper(QStringLiteral("exporting"), {QStringLiteral("export-logs")},
                   [this](int code, const QString &out) {
        if (code == 0)
            m_lastMessage = QStringLiteral("logs:") + out.trimmed().split(QLatin1Char('\n')).last();
        return code == 0;
    }));
}
