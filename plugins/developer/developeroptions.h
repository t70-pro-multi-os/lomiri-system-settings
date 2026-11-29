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

#ifndef DEVELOPEROPTIONS_H
#define DEVELOPEROPTIONS_H

#include <QObject>
#include <QString>

class QProcess;

/* Settings > Developer options: whether systemd-journald reads the kernel's
 * log buffer (ReadKMsg), so that the kernel's messages are in the system log
 * (journalctl). Read from journald's configuration files as journald reads
 * them; changed through a helper run with pkexec (polkit action
 * com.lomiri.system-settings.kernel-messages), which writes a drop-in and
 * restarts journald. */
class DeveloperOptions : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool kernelMessagesInLog READ kernelMessagesInLog NOTIFY kernelMessagesInLogChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    explicit DeveloperOptions(QObject *parent = nullptr);

    bool kernelMessagesInLog() const { return m_kernelMessages; }
    bool busy() const { return m_helper != nullptr; }

    Q_INVOKABLE void setKernelMessagesInLog(bool enabled);
    Q_INVOKABLE void refresh();

Q_SIGNALS:
    void kernelMessagesInLogChanged();
    void busyChanged();
    // The helper failed or the user cancelled the authentication.
    void changeFailed(const QString &message);

private:
    bool m_kernelMessages = true;
    QProcess *m_helper = nullptr;
};

#endif // DEVELOPEROPTIONS_H
