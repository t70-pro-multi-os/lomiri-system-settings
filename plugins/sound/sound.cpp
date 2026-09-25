/*
 * Copyright (C) 2013 Canonical Ltd.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 * Authors:
 * Sebastien Bacher <sebastien.bacher@canonical.com>
 *
*/

#include "sound.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QDBusReply>
#include <QDBusVariant>
#include <unistd.h>

#define AS_INTERFACE "com.lomiri.touch.AccountsService.Sound"
#define RINGTONE_RELATIVE_PATH "sounds/lomiri/ringtones"
#define NOTIFICATION_RELATIVE_PATH "sounds/lomiri/notifications"

const auto HFD_ASSETTINGS_INTERFACE = QStringLiteral("com.lomiri.hfd.AccountsService.Settings");
const auto HFD_ASSETTINGS_ALLOWGENERALVIBRATION = QStringLiteral("AllowGeneralVibration");

QStringList getAbsolutePaths(const QString &dir) {
    QDir soundsDir(dir);
    if (soundsDir.isRelative()) {
        QStringList paths = QStandardPaths::locateAll(
            QStandardPaths::GenericDataLocation, dir,
            QStandardPaths::LocateDirectory
        );
        return paths;
    } else {
        return { dir };
    }
}

Sound::Sound(QObject *parent) :
    QObject(parent)
{
    connect (&m_accountsService,
             SIGNAL (propertyChanged (QString, QString)),
             this,
             SLOT (slotChanged (QString, QString)));

    connect (&m_accountsService,
             SIGNAL (nameOwnerChanged()),
             this,
             SLOT (slotNameOwnerChanged()));

    mSystemRingtonePaths = getAbsolutePaths(QStringLiteral(RINGTONE_RELATIVE_PATH));
    mSystemNotificationPaths = getAbsolutePaths(QStringLiteral(NOTIFICATION_RELATIVE_PATH));

    // custom paths
    mCustomRingtonePath = QString(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/Music");
    mCustomNotificationPath = mCustomRingtonePath + "/Message";
    mCustomCalendarPath = mCustomRingtonePath + "/Calendar";

    // create folders if not exist
    QStringList paths = {mCustomRingtonePath, mCustomNotificationPath, mCustomCalendarPath};
    for (const auto &path : paths) {
        QDir d(path);
        if (not d.exists()) {
            d.mkpath(d.absolutePath());
        }
    }
}

void Sound::slotChanged(QString interface,
                        QString property)
{
    if (interface == AS_INTERFACE) {
        if (property == "IncomingCallSound") {
            Q_EMIT incomingCallSoundChanged();
        } else if (property == "IncomingMessageSound") {
            Q_EMIT incomingMessageSoundChanged();
        } else if (property == "IncomingCallVibrate") {
            Q_EMIT incomingCallVibrateChanged();
        } else if (property == "IncomingMessageVibrate") {
            Q_EMIT incomingMessageVibrateChanged();
        } else if (property == "IncomingCallVibrateSilentMode") {
            Q_EMIT incomingCallVibrateSilentModeChanged();
        } else if (property == "IncomingMessageVibrateSilentMode") {
            Q_EMIT incomingMessageVibrateSilentModeChanged();
        } else if (property == "DialpadSoundsEnabled") {
            Q_EMIT dialpadSoundsEnabledChanged();
        }
    } else if (interface == HFD_ASSETTINGS_INTERFACE) {
        if (property == HFD_ASSETTINGS_ALLOWGENERALVIBRATION) {
            Q_EMIT otherVibrateChanged();
        }
    }
}

void Sound::slotNameOwnerChanged()
{
    // Tell QML so that it refreshes its view of the property
    Q_EMIT incomingCallSoundChanged();
    Q_EMIT incomingMessageSoundChanged();
    Q_EMIT incomingCallVibrateChanged();
    Q_EMIT incomingMessageVibrateChanged();
    Q_EMIT incomingCallVibrateSilentModeChanged();
    Q_EMIT incomingMessageVibrateSilentModeChanged();
    Q_EMIT dialpadSoundsEnabledChanged();

    Q_EMIT otherVibrateChanged();
}

QString Sound::getIncomingCallSound()
{
    return m_accountsService.getUserProperty(AS_INTERFACE,
                                             "IncomingCallSound").toString();
}

void Sound::setIncomingCallSound(QString sound)
{
    if (sound == getIncomingCallSound())
        return;

    QString prevSound = getIncomingCallSound();

    m_accountsService.setUserProperty(AS_INTERFACE,
                                      "IncomingCallSound",
                                      QVariant::fromValue(sound));
    Q_EMIT(incomingCallSoundChanged());
}

QString Sound::getIncomingMessageSound()
{
    return m_accountsService.getUserProperty(AS_INTERFACE,
                                             "IncomingMessageSound").toString();
}

void Sound::setIncomingMessageSound(QString sound)
{
    if (sound == getIncomingMessageSound())
        return;

    QString prevSound = getIncomingMessageSound();

    m_accountsService.setUserProperty(AS_INTERFACE,
                                      "IncomingMessageSound",
                                      QVariant::fromValue(sound));

    Q_EMIT(incomingMessageSoundChanged());
}

bool Sound::getIncomingCallVibrate()
{
    return m_accountsService.getUserProperty(AS_INTERFACE,
                                             "IncomingCallVibrate").toBool();
}

void Sound::setIncomingCallVibrate(bool enabled)
{
    if (enabled == getIncomingCallVibrate())
        return;

    m_accountsService.setUserProperty(AS_INTERFACE,
                                      "IncomingCallVibrate",
                                      QVariant::fromValue(enabled));
    Q_EMIT(incomingCallVibrateChanged());
}

bool Sound::getIncomingCallVibrateSilentMode()
{
    return m_accountsService.getUserProperty(AS_INTERFACE,
                                             "IncomingCallVibrateSilentMode").toBool();
}

void Sound::setIncomingCallVibrateSilentMode(bool enabled)
{
    if (enabled == getIncomingCallVibrateSilentMode())
        return;

    m_accountsService.setUserProperty(AS_INTERFACE,
                                      "IncomingCallVibrateSilentMode",
                                      QVariant::fromValue(enabled));
    Q_EMIT(incomingCallVibrateSilentModeChanged());
}

bool Sound::getIncomingMessageVibrate()
{
    return m_accountsService.getUserProperty(AS_INTERFACE,
                                             "IncomingMessageVibrate").toBool();
}

void Sound::setIncomingMessageVibrate(bool enabled)
{
    if (enabled == getIncomingMessageVibrate())
        return;

    m_accountsService.setUserProperty(AS_INTERFACE,
                                      "IncomingMessageVibrate",
                                      QVariant::fromValue(enabled));
    Q_EMIT(incomingMessageVibrateChanged());
}

bool Sound::getIncomingMessageVibrateSilentMode()
{
    return m_accountsService.getUserProperty(AS_INTERFACE,
                                             "IncomingMessageVibrateSilentMode").toBool();
}

void Sound::setIncomingMessageVibrateSilentMode(bool enabled)
{
    if (enabled == getIncomingMessageVibrateSilentMode())
        return;

    m_accountsService.setUserProperty(AS_INTERFACE,
                                      "IncomingMessageVibrateSilentMode",
                                      QVariant::fromValue(enabled));
    Q_EMIT(incomingMessageVibrateSilentModeChanged());
}

bool Sound::getOtherVibrate()
{
    return m_accountsService.getUserProperty(
        HFD_ASSETTINGS_INTERFACE,
        HFD_ASSETTINGS_ALLOWGENERALVIBRATION
    ).value<bool>();
}

void Sound::setOtherVibrate(bool enabled)
{
    m_accountsService.setUserProperty(
        HFD_ASSETTINGS_INTERFACE,
        HFD_ASSETTINGS_ALLOWGENERALVIBRATION,
        QVariant::fromValue(enabled));
}

bool Sound::getDialpadSoundsEnabled()
{
    return m_accountsService.getUserProperty(AS_INTERFACE,
                                             "DialpadSoundsEnabled").toBool();
}

void Sound::setDialpadSoundsEnabled(bool enabled)
{
    if (enabled == getDialpadSoundsEnabled())
        return;

    m_accountsService.setUserProperty(AS_INTERFACE,
                                      "DialpadSoundsEnabled",
                                      QVariant::fromValue(enabled));
    Q_EMIT(dialpadSoundsEnabledChanged());
}

QStringList Sound::systemRingtonePaths() {
    return mSystemRingtonePaths;
}

QStringList Sound::systemNotificationPaths() {
    return mSystemNotificationPaths;
}

QString Sound::customRingtonePath()
{
    return mCustomRingtonePath;
}

QString Sound::customMessageSoundPath()
{
    return mCustomNotificationPath;
}

QString Sound::customCalendarSoundPath()
{
    return mCustomCalendarPath;
}

QStringList soundsListFromDir(const QString &path)
{

    if (path.isEmpty()) {
        return QStringList();
    }

    QDir soundsDir(path);

    if (soundsDir.exists())
    {
        QStringList soundsList;

        soundsDir.setFilter(QDir::Files | QDir::NoSymLinks);

        for (uint i=0; i < soundsDir.count(); i++)
            soundsList.append(soundsDir.absoluteFilePath(soundsDir[i])) ;
        return soundsList;
    }
    return QStringList();
}

bool Sound::removeFile(const QString &file)
{
    if (!file.isEmpty() && QFile::exists(file)) {
        return QFile::remove(file);
    }
    return false;
}

bool sortSoundsList(const QString &s1, const QString &s2)
 {
    return QFileInfo(s1).fileName() < QFileInfo(s2).fileName();
}

/* List soundfiles in the provided absolute paths */
QStringList Sound::listSounds(const QStringList &paths)
{
    QStringList sounds;

    for (int i = 0; i < paths.size(); ++i)
        sounds.append(soundsListFromDir(paths[i]));

#if QT_VERSION < QT_VERSION_CHECK(5, 15, 0)
    qSort(sounds.begin(), sounds.end(), sortSoundsList);
#else
    std::sort(sounds.begin(), sounds.end(), sortSoundsList);
#endif

    return sounds;
}
