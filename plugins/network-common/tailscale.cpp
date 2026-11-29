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

#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

#include <memory>

#ifndef TAILSCALE_HELPER
#define TAILSCALE_HELPER "/usr/libexec/lomiri-system-settings/tailscale-set-operator"
#endif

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
}

void Tailscale::setBusy(bool busy)
{
    if (busy != m_busy) {
        m_busy = busy;
        Q_EMIT busyChanged();
    }
}

void Tailscale::setError(const QString &error)
{
    if (error != m_error) {
        m_error = error;
        Q_EMIT errorChanged();
    }
}

void Tailscale::refresh()
{
    if (m_cli.isEmpty() || m_refreshing)
        return;
    m_refreshing = true;
    auto process = new QProcess(this);
    QObject::connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
                     [this, process](int, QProcess::ExitStatus) {
        m_refreshing = false;
        const QJsonObject status = QJsonDocument::fromJson(process->readAllStandardOutput()).object();
        process->deleteLater();
        QString state = status.value(QStringLiteral("BackendState")).toString();
        const QJsonObject self = status.value(QStringLiteral("Self")).toObject();
        QStringList addresses;
        for (const QJsonValue &ip : self.value(QStringLiteral("TailscaleIPs")).toArray())
            addresses << ip.toString();
        int online = 0;
        const QJsonObject peers = status.value(QStringLiteral("Peer")).toObject();
        for (auto it = peers.constBegin(); it != peers.constEnd(); ++it)
            online += it.value().toObject().value(QStringLiteral("Online")).toBool() ? 1 : 0;
        const QString host = self.value(QStringLiteral("HostName")).toString();
        const QString tailnet = status.value(QStringLiteral("CurrentTailnet")).toObject()
                                    .value(QStringLiteral("Name")).toString();
        if (state.isEmpty() && !m_busy)
            setError(QStringLiteral("daemon"));
        else if (m_error == QLatin1String("daemon"))
            setError(QString());
        if (state != m_state || host != m_hostName || tailnet != m_tailnet || addresses != m_addresses
            || online != m_peersOnline) {
            m_state = state;
            m_hostName = host;
            m_tailnet = tailnet;
            m_addresses = addresses;
            m_peersOnline = online;
            Q_EMIT changed();
        }
    });
    process->start(m_cli, {QStringLiteral("status"), QStringLiteral("--json")});
}

void Tailscale::setRunning(bool running)
{
    if (m_cli.isEmpty() || m_busy)
        return;
    run({running ? QStringLiteral("up") : QStringLiteral("down")}, true);
}

void Tailscale::login()
{
    if (m_cli.isEmpty() || m_busy)
        return;
    m_lastUrl.clear();
    run({QStringLiteral("login")}, true);
}

void Tailscale::run(const QStringList &args, bool mayBecomeOperator)
{
    setBusy(true);
    setError(QString());
    auto process = new QProcess(this);
    process->setProcessChannelMode(QProcess::MergedChannels);
    auto output = std::make_shared<QString>();
    // Logging in: tailscale prints the page to visit and waits for it.
    QObject::connect(process, &QProcess::readyRead, this, [this, process, output]() {
        *output += QString::fromUtf8(process->readAll());
        static const QRegularExpression url(QStringLiteral("https://\\S+"));
        auto it = url.globalMatch(*output);
        while (it.hasNext()) {
            const QString found = it.next().captured(0);
            if (found != m_lastUrl && found.contains(QLatin1String("tailscale"))) {
                m_lastUrl = found;
                Q_EMIT loginUrl(found);
            }
        }
    });
    QObject::connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
                     [this, process, output, args, mayBecomeOperator](int code, QProcess::ExitStatus status) {
        *output += QString::fromUtf8(process->readAll());
        process->deleteLater();
        finished(args, mayBecomeOperator, status == QProcess::NormalExit ? code : -1, *output);
    });
    process->start(m_cli, args);
}

void Tailscale::finished(const QStringList &args, bool mayBecomeOperator, int code, const QString &output)
{
    if (code == 0) {
        setBusy(false);
        refresh();
        return;
    }
    const QString lower = output.toLower();
    if (lower.contains(QLatin1String("access denied")) || lower.contains(QLatin1String("permission denied"))
        || lower.contains(QLatin1String("sudo tailscale")) || lower.contains(QLatin1String("--operator"))) {
        if (mayBecomeOperator) {
            becomeOperator(args);
            return;
        }
        setBusy(false);
        setError(QStringLiteral("operator"));
        return;
    }
    // "tailscale up" keeps the settings the device has only when they are
    // all named again; tailscale prints the command that does.
    if (args.value(0) == QLatin1String("up") && lower.contains(QLatin1String("non-default flags"))) {
        for (const QString &line : output.split(QLatin1Char('\n'))) {
            const QString command = line.trimmed();
            if (command.startsWith(QLatin1String("tailscale up "))) {
                const QStringList again = QProcess::splitCommand(command).mid(1);
                if (!again.isEmpty() && again != args) {
                    run(again, mayBecomeOperator);
                    return;
                }
            }
        }
    }
    setBusy(false);
    const QStringList lines = output.trimmed().split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    setError(lines.isEmpty() ? QStringLiteral("tailscale %1 failed").arg(args.join(QLatin1Char(' '))) : lines.last());
    refresh();
}

void Tailscale::becomeOperator(const QStringList &retry)
{
    auto process = new QProcess(this);
    process->setProcessChannelMode(QProcess::MergedChannels);
    QObject::connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
                     [this, process, retry](int code, QProcess::ExitStatus status) {
        process->deleteLater();
        if (status == QProcess::NormalExit && code == 0) {
            run(retry, false);
        } else {
            setBusy(false);
            setError(QStringLiteral("operator"));
        }
    });
    process->start(QStringLiteral("pkexec"), {QStringLiteral(TAILSCALE_HELPER)});
}
