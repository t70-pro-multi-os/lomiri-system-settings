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

#include "tailscale.h"
#include "tailscaleparse.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHostAddress>
#include <QNetworkInterface>
#include <QStandardPaths>
#include <QUrl>
#include <QUuid>

#include <memory>

#ifndef TAILSCALE_HELPER
#define TAILSCALE_HELPER "/usr/libexec/lomiri-system-settings/tailscale-set-operator"
#endif

namespace {

const char *const TaildropUnit = "lomiri-system-settings-taildrop.service";

// The notifications of the helper scripts (tailscale-taildrop-receive,
// tailscale-key-expiry), here for the translation template, which is
// extracted as C++; the scripts look them up with gettext.
[[maybe_unused]] const char *const ScriptStrings[] = {
    QT_TR_NOOP("File received with Taildrop"),
    QT_TR_NOOP("Tailscale sign-in expired"),
    QT_TR_NOOP("Log in again on the Tailscale page of System Settings to keep this device connected."),
    QT_TR_NOOP("Tailscale sign-in expires soon"),
    QT_TR_NOOP("Days left: %d. Reauthenticate on the Tailscale page of System Settings."),
};

// The networks of this device's own interfaces (not Tailscale's), to tell
// when a route a peer offers is a network the device is on already.
QList<QPair<QHostAddress, int>> localNetworks()
{
    QList<QPair<QHostAddress, int>> nets;
    for (const QNetworkInterface &iface : QNetworkInterface::allInterfaces()) {
        if (!(iface.flags() & QNetworkInterface::IsUp) || (iface.flags() & QNetworkInterface::IsLoopBack)
            || iface.name().startsWith(QLatin1String("tailscale")))
            continue;
        for (const QNetworkAddressEntry &entry : iface.addressEntries()) {
            if (entry.ip().isLinkLocal())
                continue;
            nets << qMakePair(entry.ip(), entry.prefixLength());
        }
    }
    return nets;
}

bool overlaps(const QString &route, const QList<QPair<QHostAddress, int>> &nets)
{
    const QPair<QHostAddress, int> r = QHostAddress::parseSubnet(route);
    if (r.first.isNull())
        return false;
    for (const auto &n : nets) {
        if (n.first.protocol() != r.first.protocol())
            continue;
        // The same network if either holds the other's address at the
        // shorter prefix.
        const int prefix = qMin(n.second, r.second);
        if (n.first.isInSubnet(r.first, prefix))
            return true;
    }
    return false;
}

} // namespace

Tailscale::Tailscale(QObject *parent)
    : QObject(parent)
{
    for (const char *path : {"/snap/bin/tailscale", "/usr/bin/tailscale", "/usr/sbin/tailscale"}) {
        if (QFileInfo(QString::fromLatin1(path)).isExecutable()) {
            m_cli = QString::fromLatin1(path);
            break;
        }
    }
    refresh();
    readTaildrop();
}

Tailscale::~Tailscale()
{
    if (!m_authKeyFile.isEmpty())
        QFile::remove(m_authKeyFile);
}

void Tailscale::addBusy(int delta)
{
    const bool before = busy();
    m_busy = qMax(0, m_busy + delta);
    if (before != busy())
        Q_EMIT busyChanged();
}

void Tailscale::setError(const QString &error)
{
    if (error != m_error) {
        m_error = error;
        Q_EMIT errorChanged();
    }
}

void Tailscale::setLoginUrl(const QString &url)
{
    if (url != m_loginUrl) {
        m_loginUrl = url;
        Q_EMIT loginUrlChanged();
    }
}

QProcess *Tailscale::run(const QStringList &args, bool mutating, Callback callback, bool mayBecomeOperator)
{
    if (m_cli.isEmpty())
        return nullptr;
    if (mutating) {
        addBusy(1);
        setError(QString());
    }
    auto process = new QProcess(this);
    process->setProcessChannelMode(QProcess::MergedChannels);
    auto output = std::make_shared<QString>();
    const bool logsIn = args.value(0) == QLatin1String("login") || args.value(0) == QLatin1String("up");
    QObject::connect(process, &QProcess::readyRead, this, [this, process, output, logsIn]() {
        *output += QString::fromUtf8(process->readAll());
        if (logsIn) {
            const QString url = TailscaleParse::loginUrl(*output);
            if (!url.isEmpty())
                setLoginUrl(url);
        }
    });
    QObject::connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
                     [this, process, output, args, mutating, callback, mayBecomeOperator](int code, QProcess::ExitStatus status) {
        *output += QString::fromUtf8(process->readAll());
        process->deleteLater();
        finished(args, mutating, status == QProcess::NormalExit ? code : -1, *output, callback, mayBecomeOperator);
    });
    // A process that does not start never finishes.
    QObject::connect(process, &QProcess::errorOccurred, this,
                     [this, process, args, mutating, callback](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        process->deleteLater();
        finished(args, mutating, -1, QStringLiteral("could not run %1").arg(m_cli), callback, false);
    });
    process->start(m_cli, args);
    return process;
}

void Tailscale::finished(const QStringList &args, bool mutating, int code, const QString &output,
                         Callback callback, bool mayBecomeOperator)
{
    if (code != 0 && mutating) {
        const QString lower = output.toLower();
        if (lower.contains(QLatin1String("access denied")) || lower.contains(QLatin1String("permission denied"))
            || lower.contains(QLatin1String("sudo tailscale")) || lower.contains(QLatin1String("--operator"))) {
            if (mayBecomeOperator) {
                // Still busy: the retry takes over this run's count.
                becomeOperator(args, callback);
                return;
            }
            addBusy(-1);
            setError(QStringLiteral("operator"));
            if (callback)
                callback(code, output);
            return;
        }
        // "tailscale up" keeps the settings the device has only when they
        // are all named again; tailscale prints the command that does.
        if (args.value(0) == QLatin1String("up") && lower.contains(QLatin1String("non-default flags"))) {
            for (const QString &line : output.split(QLatin1Char('\n'))) {
                const QString command = line.trimmed();
                if (command.startsWith(QLatin1String("tailscale up "))) {
                    QStringList again = QProcess::splitCommand(command).mid(1);
                    for (const QString &a : args.mid(1)) {
                        if (!again.contains(a))
                            again << a;
                    }
                    if (!again.isEmpty() && again != args.mid(1)) {
                        addBusy(-1);
                        run(QStringList{QStringLiteral("up")} + again, true, callback, mayBecomeOperator);
                        return;
                    }
                }
            }
        }
    }
    if (mutating) {
        addBusy(-1);
        if (code != 0) {
            const QStringList lines = output.trimmed().split(QLatin1Char('\n'), Qt::SkipEmptyParts);
            setError(lines.isEmpty() ? QStringLiteral("tailscale %1 failed").arg(args.value(0)) : lines.last().trimmed());
        }
    }
    if (callback)
        callback(code, output);
}

void Tailscale::becomeOperator(const QStringList &retry, Callback callback)
{
    auto process = new QProcess(this);
    process->setProcessChannelMode(QProcess::MergedChannels);
    QObject::connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
                     [this, process, retry, callback](int code, QProcess::ExitStatus status) {
        process->deleteLater();
        addBusy(-1);
        if (status == QProcess::NormalExit && code == 0) {
            run(retry, true, callback, false);
        } else {
            setError(QStringLiteral("operator"));
            if (callback)
                callback(code, QString());
        }
    });
    QObject::connect(process, &QProcess::errorOccurred, this, [this, process, callback](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        process->deleteLater();
        addBusy(-1);
        setError(QStringLiteral("operator"));
        if (callback)
            callback(-1, QString());
    });
    process->start(QStringLiteral("pkexec"), {QStringLiteral(TAILSCALE_HELPER)});
}

void Tailscale::refresh()
{
    if (m_cli.isEmpty() || m_refreshing > 0)
        return;
    m_refreshing = 3;
    run({QStringLiteral("status"), QStringLiteral("--json")}, false, [this](int, const QString &output) {
        m_refreshing--;
        const QVariantMap s = TailscaleParse::status(output.toUtf8());
        const QString state = s.value(QStringLiteral("state")).toString();
        if (state.isEmpty() && !busy())
            setError(QStringLiteral("daemon"));
        else if (m_error == QLatin1String("daemon"))
            setError(QString());
        QVariantMap info;
        for (const char *key : {"version", "tailnet", "magicDNSSuffix", "magicDNSEnabled", "health", "authUrl"})
            info[QLatin1String(key)] = s.value(QLatin1String(key));
        // The subnets the peers offer, and whether one is a network this
        // device is on already (its own Wi-Fi, say).
        const auto nets = localNetworks();
        QVariantList routes;
        QMap<QString, QStringList> offered;
        for (const QVariant &v : s.value(QStringLiteral("peers")).toList()) {
            const QVariantMap p = v.toMap();
            const QString name = p.value(QStringLiteral("name")).toString();
            for (const QString &r : p.value(QStringLiteral("primaryRoutes")).toStringList()) {
                if (r != QLatin1String("0.0.0.0/0") && r != QLatin1String("::/0") && !offered[r].contains(name))
                    offered[r] << name;
            }
        }
        for (auto it = offered.constBegin(); it != offered.constEnd(); ++it)
            routes << QVariantMap{{QStringLiteral("route"), it.key()}, {QStringLiteral("via"), it.value()},
                                  {QStringLiteral("local"), overlaps(it.key(), nets)}};
        info[QStringLiteral("offeredRoutes")] = routes;
        const QVariantMap self = s.value(QStringLiteral("self")).toMap();
        const QVariantList peers = s.value(QStringLiteral("peers")).toList();
        if (state != m_state || self != m_self || peers != m_peers || info != m_info) {
            m_state = state;
            m_self = self;
            m_peers = peers;
            m_info = info;
            Q_EMIT changed();
        }
        // Logged in: the login no longer waits on a page.
        if (state == QLatin1String("Running") || state == QLatin1String("Stopped"))
            setLoginUrl(QString());
    });
    run({QStringLiteral("debug"), QStringLiteral("prefs")}, false, [this](int code, const QString &output) {
        m_refreshing--;
        if (code != 0)
            return;
        const QVariantMap p = TailscaleParse::prefs(output.toUtf8());
        if (p.value(QStringLiteral("valid")).toBool() && p != m_prefs) {
            m_prefs = p;
            Q_EMIT prefsChanged();
        }
    });
    run({QStringLiteral("switch"), QStringLiteral("--list"), QStringLiteral("--json")}, false,
        [this](int code, const QString &output) {
        m_refreshing--;
        if (code != 0)
            return;
        const QVariantList p = TailscaleParse::profiles(output.toUtf8());
        if (p != m_profiles) {
            m_profiles = p;
            Q_EMIT profilesChanged();
        }
    });
}

void Tailscale::change(const QStringList &args, const QString &what)
{
    if (m_cli.isEmpty())
        return;
    run(args, true, [this, what](int code, const QString &) {
        Q_EMIT done(what, code == 0);
        refresh();
    });
}

void Tailscale::setRunning(bool running)
{
    if (running)
        change({QStringLiteral("up")}, QStringLiteral("running"));
    else
        change({QStringLiteral("down")}, QStringLiteral("running"));
}

void Tailscale::set(const QString &flag, const QVariant &value)
{
    static const QStringList allowed = {
        QStringLiteral("accept-dns"), QStringLiteral("accept-routes"), QStringLiteral("advertise-exit-node"),
        QStringLiteral("advertise-routes"), QStringLiteral("exit-node"), QStringLiteral("exit-node-allow-lan-access"),
        QStringLiteral("hostname"), QStringLiteral("nickname"), QStringLiteral("shields-up"), QStringLiteral("ssh"),
        QStringLiteral("webclient"), QStringLiteral("update-check"), QStringLiteral("auto-update"),
    };
    if (!allowed.contains(flag))
        return;
    QString text;
    if (value.type() == QVariant::Bool)
        text = value.toBool() ? QStringLiteral("true") : QStringLiteral("false");
    else if (value.canConvert<QStringList>() && value.type() != QVariant::String)
        text = value.toStringList().join(QLatin1Char(','));
    else
        text = value.toString().trimmed();
    QStringList args = {QStringLiteral("set"), QStringLiteral("--%1=%2").arg(flag, text)};
    // Turning SSH off from a session over Tailscale SSH would cut it; the
    // page asks first, as the CLI does.
    if (flag == QLatin1String("ssh") && !value.toBool())
        args << QStringLiteral("--accept-risk=lose-ssh");
    change(args, flag);
}

void Tailscale::setExitNode(const QString &node)
{
    set(QStringLiteral("exit-node"), node);
}

void Tailscale::login(const QString &server, const QString &authKey, const QString &nickname, bool acceptRoutes)
{
    if (m_cli.isEmpty())
        return;
    cancelLogin();
    QStringList args = {QStringLiteral("login")};
    if (!server.trimmed().isEmpty())
        args << QStringLiteral("--login-server=%1").arg(server.trimmed());
    if (!nickname.trimmed().isEmpty())
        args << QStringLiteral("--nickname=%1").arg(nickname.trimmed());
    // As the Android app: subnets of the tailnet are used unless turned off
    // (the CLI's default is off).
    args << QStringLiteral("--accept-routes=%1").arg(acceptRoutes ? QStringLiteral("true") : QStringLiteral("false"));
    if (!authKey.trimmed().isEmpty()) {
        // Not on the command line, where other users could read it.
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
        m_authKeyFile = dir + QStringLiteral("/lss-tailscale-%1.key").arg(QUuid::createUuid().toString(QUuid::Id128));
        QFile f(m_authKeyFile);
        if (f.open(QIODevice::WriteOnly)) {
            f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
            f.write(authKey.trimmed().toUtf8());
            f.close();
            args << QStringLiteral("--auth-key=file:%1").arg(m_authKeyFile);
        }
    }
    setLoginUrl(QString());
    m_login = run(args, true, [this](int code, const QString &) {
        if (!m_authKeyFile.isEmpty()) {
            QFile::remove(m_authKeyFile);
            m_authKeyFile.clear();
        }
        setLoginUrl(QString());
        Q_EMIT done(QStringLiteral("login"), code == 0);
        refresh();
    });
}

void Tailscale::reauthenticate()
{
    if (m_cli.isEmpty())
        return;
    cancelLogin();
    setLoginUrl(QString());
    m_login = run({QStringLiteral("up"), QStringLiteral("--force-reauth")}, true, [this](int code, const QString &) {
        setLoginUrl(QString());
        Q_EMIT done(QStringLiteral("login"), code == 0);
        refresh();
    });
}

void Tailscale::cancelLogin()
{
    if (m_login && m_login->state() != QProcess::NotRunning)
        m_login->kill();
    setLoginUrl(QString());
}

void Tailscale::logout()
{
    change({QStringLiteral("logout")}, QStringLiteral("logout"));
}

void Tailscale::switchProfile(const QString &id)
{
    if (!id.isEmpty())
        change({QStringLiteral("switch"), id}, QStringLiteral("switch"));
}

void Tailscale::removeProfile(const QString &id)
{
    if (!id.isEmpty())
        change({QStringLiteral("switch"), QStringLiteral("remove"), id}, QStringLiteral("remove"));
}

void Tailscale::suggestExitNode()
{
    run({QStringLiteral("exit-node"), QStringLiteral("suggest")}, false, [this](int code, const QString &output) {
        const QString name = code == 0 ? TailscaleParse::suggestion(output) : QString();
        if (name != m_suggested) {
            m_suggested = name;
            Q_EMIT suggestedExitNodeChanged();
        }
    });
}

void Tailscale::ping(const QString &target)
{
    stopPing();
    if (m_cli.isEmpty() || target.isEmpty())
        return;
    auto process = new QProcess(this);
    process->setProcessChannelMode(QProcess::MergedChannels);
    auto buffer = std::make_shared<QString>();
    auto anyPong = std::make_shared<bool>(false);
    QObject::connect(process, &QProcess::readyRead, this, [this, process, buffer, anyPong]() {
        *buffer += QString::fromUtf8(process->readAll());
        int nl;
        while ((nl = buffer->indexOf(QLatin1Char('\n'))) >= 0) {
            const QString line = buffer->left(nl).trimmed();
            buffer->remove(0, nl + 1);
            if (line.isEmpty())
                continue;
            QVariantMap result = TailscaleParse::pingLine(line);
            *anyPong |= result.value(QStringLiteral("ok")).toBool();
            if (!result.value(QStringLiteral("ok")).toBool())
                result[QStringLiteral("text")] = line;
            Q_EMIT pingResult(result);
        }
    });
    QObject::connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
                     [this, process, anyPong](int, QProcess::ExitStatus) {
        process->deleteLater();
        Q_EMIT pingFinished(*anyPong);
    });
    QObject::connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        process->deleteLater();
        Q_EMIT pingFinished(false);
    });
    m_ping = process;
    process->start(m_cli, {QStringLiteral("ping"), QStringLiteral("--c=10"), QStringLiteral("--until-direct=false"), target});
}

void Tailscale::stopPing()
{
    if (m_ping && m_ping->state() != QProcess::NotRunning)
        m_ping->kill();
}

void Tailscale::sendFile(const QString &path, const QString &target)
{
    if (m_cli.isEmpty() || path.isEmpty() || target.isEmpty())
        return;
    QString file = path;
    if (file.startsWith(QLatin1String("file://")))
        file = QUrl(file).toLocalFile();
    run({QStringLiteral("file"), QStringLiteral("cp"), QStringLiteral("--update-interval=0"), file, target + QLatin1Char(':')},
        true, [this](int code, const QString &output) {
        const QStringList lines = output.trimmed().split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        Q_EMIT fileSent(code == 0, code == 0 || lines.isEmpty() ? QString() : lines.last().trimmed());
    });
}

void Tailscale::readTaildrop()
{
    auto process = new QProcess(this);
    QObject::connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
                     [this, process](int, QProcess::ExitStatus) {
        const bool on = QString::fromUtf8(process->readAllStandardOutput()).trimmed() == QLatin1String("enabled");
        process->deleteLater();
        if (on != m_taildrop) {
            m_taildrop = on;
            Q_EMIT taildropReceiveChanged();
        }
    });
    QObject::connect(process, &QProcess::errorOccurred, process, [process](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            process->deleteLater();
    });
    process->start(QStringLiteral("systemctl"), {QStringLiteral("--user"), QStringLiteral("is-enabled"),
                                                 QString::fromLatin1(TaildropUnit)});
}

void Tailscale::setTaildropReceive(bool on)
{
    auto process = new QProcess(this);
    process->setProcessChannelMode(QProcess::MergedChannels);
    addBusy(1);
    QObject::connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
                     [this, process](int code, QProcess::ExitStatus status) {
        const QString output = QString::fromUtf8(process->readAll()).trimmed();
        process->deleteLater();
        addBusy(-1);
        if (status != QProcess::NormalExit || code != 0)
            setError(output.isEmpty() ? QStringLiteral("systemctl failed") : output.section(QLatin1Char('\n'), -1));
        readTaildrop();
    });
    QObject::connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        process->deleteLater();
        addBusy(-1);
        setError(QStringLiteral("systemctl failed"));
    });
    process->start(QStringLiteral("systemctl"), {QStringLiteral("--user"),
                                                 on ? QStringLiteral("enable") : QStringLiteral("disable"),
                                                 QStringLiteral("--now"), QString::fromLatin1(TaildropUnit)});
}

void Tailscale::netcheck()
{
    run({QStringLiteral("netcheck")}, false, [this](int code, const QString &output) {
        Q_EMIT netcheckFinished(code == 0, output.trimmed());
    });
}

void Tailscale::dnsStatus()
{
    run({QStringLiteral("dns"), QStringLiteral("status"), QStringLiteral("--json")}, false,
        [this](int, const QString &output) {
        Q_EMIT dnsStatusFinished(TailscaleParse::dnsStatus(output.toUtf8()));
    });
}

void Tailscale::lockStatus()
{
    run({QStringLiteral("lock"), QStringLiteral("status"), QStringLiteral("--json")}, false,
        [this](int, const QString &output) {
        Q_EMIT lockStatusFinished(TailscaleParse::lockStatus(output.toUtf8()));
    });
}

void Tailscale::bugReport()
{
    run({QStringLiteral("bugreport")}, false, [this](int code, const QString &output) {
        QString id;
        for (const QString &line : output.split(QLatin1Char('\n'))) {
            if (line.trimmed().startsWith(QLatin1String("BUG-")))
                id = line.trimmed();
        }
        Q_EMIT bugReportFinished(code == 0 && !id.isEmpty(), id.isEmpty() ? output.trimmed() : id);
    });
}
