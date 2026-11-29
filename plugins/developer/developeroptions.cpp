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

#include "developeroptions.h"

#include <QDir>
#include <QFile>
#include <QMap>
#include <QProcess>
#include <QTextStream>

namespace {

// systemd's boolean values (parse_boolean).
int parseBoolean(const QString &value)
{
    const QString v = value.trimmed().toLower();
    if (v == QLatin1String("1") || v == QLatin1String("yes") || v == QLatin1String("y")
        || v == QLatin1String("true") || v == QLatin1String("t") || v == QLatin1String("on"))
        return 1;
    if (v == QLatin1String("0") || v == QLatin1String("no") || v == QLatin1String("n")
        || v == QLatin1String("false") || v == QLatin1String("f") || v == QLatin1String("off"))
        return 0;
    return -1;
}

// ReadKMsg= in the file's [Journal] section: 1, 0, or -1 when not set.
int readKMsg(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return -1;
    int result = -1;
    bool journal = false;
    QTextStream in(&file);
    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#')) || line.startsWith(QLatin1Char(';')))
            continue;
        if (line.startsWith(QLatin1Char('['))) {
            journal = (line == QLatin1String("[Journal]"));
            continue;
        }
        if (!journal)
            continue;
        const int eq = line.indexOf(QLatin1Char('='));
        if (eq > 0 && line.left(eq).trimmed() == QLatin1String("ReadKMsg")) {
            const int value = parseBoolean(line.mid(eq + 1));
            if (value >= 0)
                result = value;
        }
    }
    return result;
}

} // namespace

DeveloperOptions::DeveloperOptions(QObject *parent)
    : QObject(parent)
{
    refresh();
}

void DeveloperOptions::refresh()
{
    // As journald reads its configuration: the main file (/etc's, else the
    // vendor one), then the drop-ins of every directory in the order of
    // their names, a name in a directory of higher priority hiding the same
    // name in a lower one; the last setting wins. journald reads the kernel
    // log unless told not to.
    int value = 1;
    for (const char *main : {"/etc/systemd/journald.conf", "/usr/lib/systemd/journald.conf"}) {
        if (QFile::exists(QString::fromLatin1(main))) {
            const int v = readKMsg(QString::fromLatin1(main));
            if (v >= 0)
                value = v;
            break;
        }
    }
    // Lowest priority first, so higher ones replace a name.
    const char *dirs[] = {"/usr/lib/systemd/journald.conf.d", "/usr/local/lib/systemd/journald.conf.d",
                          "/run/systemd/journald.conf.d", "/etc/systemd/journald.conf.d"};
    QMap<QString, QString> dropins;
    for (const char *dir : dirs) {
        const QDir d(QString::fromLatin1(dir));
        for (const QString &name : d.entryList({QStringLiteral("*.conf")}, QDir::Files | QDir::System))
            dropins[name] = d.filePath(name);
    }
    for (const QString &path : dropins) {
        const int v = readKMsg(path);
        if (v >= 0)
            value = v;
    }
    const bool enabled = value == 1;
    if (enabled != m_kernelMessages) {
        m_kernelMessages = enabled;
        Q_EMIT kernelMessagesInLogChanged();
    }
}

void DeveloperOptions::setKernelMessagesInLog(bool enabled)
{
    if (m_helper)
        return;
    m_helper = new QProcess(this);
    m_helper->setProgram(QStringLiteral("pkexec"));
    m_helper->setArguments({QStringLiteral(KERNEL_MESSAGES_HELPER),
                            enabled ? QStringLiteral("on") : QStringLiteral("off")});
    m_helper->setProcessChannelMode(QProcess::MergedChannels);
    connect(m_helper, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this](int code, QProcess::ExitStatus status) {
                const QString output = QString::fromUtf8(m_helper->readAll()).trimmed();
                m_helper->deleteLater();
                m_helper = nullptr;
                Q_EMIT busyChanged();
                if (status != QProcess::NormalExit || code != 0)
                    Q_EMIT changeFailed(output);
                refresh();
                // The switch shows the state there is, changed or not.
                Q_EMIT kernelMessagesInLogChanged();
            });
    connect(m_helper, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        m_helper->deleteLater();
        m_helper = nullptr;
        Q_EMIT busyChanged();
        Q_EMIT changeFailed(QStringLiteral("pkexec"));
        Q_EMIT kernelMessagesInLogChanged();
    });
    m_helper->start();
    Q_EMIT busyChanged();
}
