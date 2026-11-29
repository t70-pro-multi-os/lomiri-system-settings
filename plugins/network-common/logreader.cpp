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

#include "logreader.h"

#include <QDateTime>
#include <QDir>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>

LogReader::LogReader(QObject *parent)
    : QObject(parent)
{
}

void LogReader::setUnit(const QString &unit)
{
    if (unit != m_unit) {
        m_unit = unit;
        Q_EMIT unitChanged();
    }
}

void LogReader::setMatches(const QStringList &matches)
{
    if (matches != m_matches) {
        m_matches = matches;
        Q_EMIT matchesChanged();
    }
}

void LogReader::read()
{
    if (m_busy)
        return;
    m_busy = true;
    Q_EMIT busyChanged();
    auto process = new QProcess(this);
    QObject::connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
                     [this, process](int, QProcess::ExitStatus) {
        const QStringList lines = QString::fromUtf8(process->readAllStandardOutput()).split(QLatin1Char('\n'));
        const QString err = QString::fromUtf8(process->readAllStandardError()).trimmed();
        process->deleteLater();
        QStringList kept;
        for (const QString &line : lines) {
            if (line.isEmpty())
                continue;
            bool keep = m_matches.isEmpty();
            for (const QString &m : m_matches)
                keep = keep || line.contains(m, Qt::CaseInsensitive);
            if (keep)
                kept << line;
        }
        m_text = kept.isEmpty() ? err : kept.join(QLatin1Char('\n'));
        m_busy = false;
        Q_EMIT textChanged();
        Q_EMIT busyChanged();
    });
    QObject::connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        process->deleteLater();
        m_text = QStringLiteral("journalctl: %1").arg(process->errorString());
        m_busy = false;
        Q_EMIT textChanged();
        Q_EMIT busyChanged();
    });
    process->start(QStringLiteral("journalctl"), {QStringLiteral("-b"), QStringLiteral("--no-pager"),
                                                  QStringLiteral("-o"), QStringLiteral("short-iso"),
                                                  QStringLiteral("-n"), QStringLiteral("5000"),
                                                  QStringLiteral("-u"), m_unit});
}

QString LogReader::save(const QString &name) const
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (dir.isEmpty())
        dir = QDir::homePath() + QStringLiteral("/Downloads");
    QDir().mkpath(dir);
    const QString path = QStringLiteral("%1/%2-%3.txt").arg(dir, name,
                                                           QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss")));
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return QString();
    f.write(m_text.toUtf8() + '\n');
    return f.commit() ? path : QString();
}
