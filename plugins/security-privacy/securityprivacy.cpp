/*
 * Copyright (C) 2013,2014 Canonical, Ltd.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; version 3.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 * Author: Michael Terry <michael.terry@canonical.com>
 *         Iain Lane <iain.lane@canonical.com>
 */

#include "securityprivacy.h"
#include <QtCore/QCoreApplication>
#include <QtCore/QDateTime>
#include <QtCore/QDebug>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QProcess>
#include <QtCore/QStorageInfo>
#include <QtCore/QThread>
#include <QtGlobal>
#include <QtDBus/QDBusConnection>
#include <QtDBus/QDBusConnectionInterface>
#include <QtDBus/QDBusInterface>
#include <QtDBus/QDBusMessage>
#include <QtDBus/QDBusVariant>

#include <unistd.h>
#include <sys/vfs.h>

// FIXME: need to do this better including #include "../../src/i18n.h"
// and linking to it
#include <libintl.h>

#include <fcntl.h>

#include <deviceinfo/deviceinfo.h>

#include "commandrunner.h"
#include "questionaire.h"

typedef enum {
        ACT_USER_PASSWORD_MODE_REGULAR,
        ACT_USER_PASSWORD_MODE_SET_AT_LOGIN,
        ACT_USER_PASSWORD_MODE_NONE,
} ActUserPasswordMode;


QString _(const char *text)
{
    return QString::fromUtf8(dgettext("lomiri-system-settings-security-privacy", text));
}

#define HERE_IFACE   "com.lomiri.location.providers.here.AccountsService"
#define ENABLED_PROP "LicenseAccepted"
#define PATH_PROP    "LicenseBasePath"
#define PINCODE_PROMPT_MANAGER "PinCodePromptManager"
#define PINCODE_LENGTH "PinCodeLength"
#define AS_INTERFACE "com.lomiri.AccountsService.SecurityPrivacy"
#define AS_TOUCH_INTERFACE "com.lomiri.touch.AccountsService.SecurityPrivacy"

#define EXT234_MAGIC 0xEF53

SecurityPrivacy::SecurityPrivacy(QObject* parent)
  : QObject(parent)
{
    connect (&m_accountsService,
             SIGNAL (propertyChanged (QString, QString)),
             this,
             SLOT (slotChanged (QString, QString)));

    connect (&m_accountsService,
             SIGNAL (nameOwnerChanged()),
             this,
             SLOT (slotNameOwnerChanged()));
}

SecurityPrivacy::~SecurityPrivacy()
{
}

void SecurityPrivacy::slotChanged(QString interface,
                                  QString property)
{
    if (interface == AS_INTERFACE) {
        if (property == "EnableLauncherWhileLocked") {
            Q_EMIT enableLauncherWhileLockedChanged();
        } else if (property == "EnableIndicatorsWhileLocked") {
            Q_EMIT enableIndicatorsWhileLockedChanged();
        } else if (property == "EnableFingerprintIdentification") {
            Q_EMIT enableFingerprintIdentificationChanged();
        } else if (property == "HideNotificationContentWhileLocked") {
            Q_EMIT hideNotificationContentWhileLockedChanged();
        }
    } else if (interface == AS_TOUCH_INTERFACE) {
        if (property == "MessagesWelcomeScreen") {
            Q_EMIT messagesWelcomeScreenChanged();
        } else if (property == "StatsWelcomeScreen") {
            Q_EMIT statsWelcomeScreenChanged();
        }
    } else if (interface == HERE_IFACE) {
        if (property == ENABLED_PROP) {
            Q_EMIT hereEnabledChanged();
        } else if (property == PATH_PROP) {
            Q_EMIT hereLicensePathChanged();
        }
    }
}

void SecurityPrivacy::slotNameOwnerChanged()
{
    // Tell QML so that it refreshes its view of the property
    Q_EMIT enableFingerprintIdentificationChanged();
    Q_EMIT messagesWelcomeScreenChanged();
    Q_EMIT statsWelcomeScreenChanged();
    Q_EMIT enableLauncherWhileLockedChanged();
    Q_EMIT enableIndicatorsWhileLockedChanged();
    Q_EMIT hideNotificationContentWhileLockedChanged();
    Q_EMIT hereEnabledChanged();
    Q_EMIT hereLicensePathChanged();
}

bool SecurityPrivacy::getEnableFingerprintIdentification()
{
    return m_accountsService.getUserProperty(AS_INTERFACE,
                                             "EnableFingerprintIdentification").toBool();
}

void SecurityPrivacy::setEnableFingerprintIdentification(bool enabled)
{
    if (enabled == getEnableFingerprintIdentification())
        return;

    m_accountsService.setUserProperty(AS_INTERFACE,
                                      "EnableFingerprintIdentification",
                                      QVariant::fromValue(enabled));
    Q_EMIT(enableFingerprintIdentificationChanged());
}

bool SecurityPrivacy::getStatsWelcomeScreen()
{
    return m_accountsService.getUserProperty(AS_TOUCH_INTERFACE,
                                             "StatsWelcomeScreen").toBool();
}

void SecurityPrivacy::setStatsWelcomeScreen(bool enabled)
{
    if (enabled == getStatsWelcomeScreen())
        return;

    m_accountsService.setUserProperty(AS_TOUCH_INTERFACE,
                                      "StatsWelcomeScreen",
                                      QVariant::fromValue(enabled));
    Q_EMIT(statsWelcomeScreenChanged());
}

bool SecurityPrivacy::getMessagesWelcomeScreen()
{
    return m_accountsService.getUserProperty(AS_TOUCH_INTERFACE,
                                             "MessagesWelcomeScreen").toBool();
}

void SecurityPrivacy::setMessagesWelcomeScreen(bool enabled)
{
    if (enabled == getMessagesWelcomeScreen())
        return;

    m_accountsService.setUserProperty(AS_TOUCH_INTERFACE,
                                      "MessagesWelcomeScreen",
                                      QVariant::fromValue(enabled));
    Q_EMIT(messagesWelcomeScreenChanged());
}

bool SecurityPrivacy::getEnableLauncherWhileLocked()
{
    return m_accountsService.getUserProperty(AS_INTERFACE,
                                             "EnableLauncherWhileLocked").toBool();
}

void SecurityPrivacy::setEnableLauncherWhileLocked(bool enabled)
{
    if (enabled == getEnableLauncherWhileLocked())
        return;

    m_accountsService.setUserProperty(AS_INTERFACE,
                                      "EnableLauncherWhileLocked",
                                      QVariant::fromValue(enabled));
    Q_EMIT enableLauncherWhileLockedChanged();
}

bool SecurityPrivacy::getEnableIndicatorsWhileLocked()
{
    return m_accountsService.getUserProperty(AS_INTERFACE,
                                             "EnableIndicatorsWhileLocked").toBool();
}

void SecurityPrivacy::setEnableIndicatorsWhileLocked(bool enabled)
{
    if (enabled == getEnableIndicatorsWhileLocked())
        return;

    m_accountsService.setUserProperty(AS_INTERFACE,
                                      "EnableIndicatorsWhileLocked",
                                      QVariant::fromValue(enabled));
    Q_EMIT enableIndicatorsWhileLockedChanged();
}

bool SecurityPrivacy::getHideNotificationContentWhileLocked()
{
    return m_accountsService.getUserProperty(AS_INTERFACE,
                                                 "HideNotificationContentWhileLocked").toBool();
}

void SecurityPrivacy::setHideNotificationContentWhileLocked(bool enabled)
{
    if (enabled == getHideNotificationContentWhileLocked())
            return;

    m_accountsService.setUserProperty(AS_INTERFACE,
                                      "HideNotificationContentWhileLocked",
                                      QVariant::fromValue(enabled));
    Q_EMIT hideNotificationContentWhileLockedChanged();
}

SecurityPrivacy::SecurityType SecurityPrivacy::getSecurityType()
{
    QString path = "/org/freedesktop/Accounts/User" + QString::number(geteuid());
    QDBusInterface iface("org.freedesktop.Accounts",
                         path,
                         "org.freedesktop.DBus.Properties",
                         QDBusConnection::systemBus());

    QDBusReply<QDBusVariant> reply = iface.call("Get", "org.freedesktop.Accounts.User", "PasswordMode");
    if (!reply.isValid()) {
        qWarning() << "Failed to retrieve PasswordMode property:" << reply.error().message();
        return SecurityPrivacy::Passphrase;
    }
    int passwordMode = reply.value().variant().toInt();

    if (passwordMode == ACT_USER_PASSWORD_MODE_NONE)
        return SecurityPrivacy::Swipe;
    else if (m_accountsService.getUserProperty(AS_INTERFACE,
                                               "PasswordDisplayHint").toInt() == 1)
        return SecurityPrivacy::Passcode;
    else
        return SecurityPrivacy::Passphrase;
}

bool SecurityPrivacy::setDisplayHint(SecurityType type)
{
    if (!m_accountsService.setUserProperty(AS_INTERFACE, "PasswordDisplayHint",
                                           (type == SecurityPrivacy::Passcode) ? 1 : 0)) {
        return false;
    }

    Q_EMIT securityTypeChanged();
    return true;
}

QString SecurityPrivacy::pinCodePromptManager()
{
     return m_accountsService.getUserProperty(AS_INTERFACE,
                                              PINCODE_PROMPT_MANAGER).toString();
}

void SecurityPrivacy::setPinCodePromptManager(QString value)
{
    m_accountsService.setUserProperty(AS_INTERFACE, PINCODE_PROMPT_MANAGER,
                                           QVariant::fromValue(value));

    Q_EMIT pinCodePromptManagerChanged();
}

bool SecurityPrivacy::setPasswordMode(SecurityType type)
{
    ActUserPasswordMode newMode = (type == SecurityPrivacy::Swipe) ?
                                  ACT_USER_PASSWORD_MODE_NONE :
                                  ACT_USER_PASSWORD_MODE_REGULAR;

    /* We call SetPasswordMode directly over DBus ourselves, rather than rely
       on the act_user_set_password_mode call, because that call gives no
       feedback! How hard would it have been to add a bool return? Ah well. */

    QString path = "/org/freedesktop/Accounts/User" + QString::number(geteuid());
    auto callMsg = QDBusMessage::createMethodCall("org.freedesktop.Accounts",
                                                  path,
                                                  "org.freedesktop.Accounts.User",
                                                  "SetPasswordMode");
    callMsg.setArguments({ newMode, });
    callMsg.setInteractiveAuthorizationAllowed(true);

    QDBusReply<void> reply = QDBusConnection::systemBus().call(callMsg);
    if (reply.isValid() || reply.error().name() == "org.freedesktop.Accounts.Error.Failed") {
        // We allow "org.freedesktop.Accounts.Error.Failed" because we actually
        // expect that error in some cases.  In Ubuntu Touch, group memberships
        // are not allowed to be changed (/etc/group is read-only).  So when
        // AccountsService tries to add/remove the user from the nopasswdlogin
        // group, it will fail.  Thankfully, this will be after it does what we
        // actually care about it doing (deleting user password).  But it will
        // return an error in this case, with a message about gpasswd failing
        // and the above error name.  In other cases (like bad authentication),
        // it will return something else (like Error.PermissionDenied).
        return true;
    } else {
        qWarning() << "Could not set password mode:" << reply.error().message();
        return false;
    }
}

bool SecurityPrivacy::setPasswordModeWithPolicykit(SecurityType type, QString password)
{
    // SetPasswordMode will involve a check with policykit to see
    // if we have admin authorization.  Since Touch doesn't have a general
    // policykit agent yet (and the design for this panel involves asking for
    // the password directly anyway), we will spawn our own agent just for this
    // call.  It will only authorize one request for this pid and it will use
    // the password we pass it via stdin.  We can drop this helper code when
    // Touch has a real policykit agent and/or the design for this panel
    // changes.
    //
    // The reason we do this as a separate helper rather than in-process is
    // that glib's thread signal handling (needed to not block on the agent)
    // and QProcess's signal handling conflict.  They seem to get in each
    // other's way for the same signals.  So we just do this out-of-process.

    if (password.isEmpty())
        return false;

    QProcess polkitHelper;
    polkitHelper.setProgram(HELPER_EXEC);
    polkitHelper.start();
    polkitHelper.write(password.toUtf8() + "\n");
    polkitHelper.closeWriteChannel();

    qint64 endTime = QDateTime::currentMSecsSinceEpoch() + 10000;

    while (polkitHelper.state() != QProcess::NotRunning) {
        if (polkitHelper.canReadLine()) {
            QString output = polkitHelper.readLine();
            if (output == "ready\n")
                break;
        }
        qint64 waitTime = endTime - QDateTime::currentMSecsSinceEpoch();
        if (waitTime <= 0) {
            polkitHelper.kill();
            qWarning() << "timeout:" << polkitHelper.program() << "was killed";
            return false;
        }
        QCoreApplication::processEvents(QEventLoop::AllEvents, waitTime);
    }
    if (polkitHelper.state() == QProcess::NotRunning) {
        qWarning() << polkitHelper.program() << "failed to start with exit status:" << polkitHelper.exitCode();
        return false;
    }

    bool success = setPasswordMode(type);

    while (polkitHelper.state() != QProcess::NotRunning) {
        qint64 waitTime = endTime - QDateTime::currentMSecsSinceEpoch();
        if (waitTime <= 0) {
            polkitHelper.kill();
            qWarning() << "timeout:" << polkitHelper.program() << "was killed";
            return false;
        }
        QCoreApplication::processEvents(QEventLoop::AllEvents, waitTime);
    }
    int status = polkitHelper.exitCode();
    if (status != 0) {
        qWarning() << polkitHelper.program() << "failed to run with exit status:" << polkitHelper.exitCode();
    }

    return success;
}

QString SecurityPrivacy::setPassword(QString oldValue, QString value)
{
    QByteArray passwdData;
    if (!oldValue.isEmpty())
        passwdData += oldValue.toUtf8() + '\n';
    passwdData += value.toUtf8() + '\n' + value.toUtf8() + '\n';

    QProcess pamHelper;
    // TODO: Decide if this approach is sufficient in a snap world. lp:1616486
    pamHelper.setProgram(qgetenv("SNAP") + "/usr/bin/passwd");
    pamHelper.start();
    pamHelper.write(passwdData);
    pamHelper.closeWriteChannel();
    pamHelper.setReadChannel(QProcess::StandardError);

    pamHelper.waitForFinished();
    if (pamHelper.state() == QProcess::Running || // after 30s!
        pamHelper.exitStatus() != QProcess::NormalExit ||
        pamHelper.exitCode() != 0) {
        QString output = QString::fromUtf8(pamHelper.readLine());
        if (output.isEmpty()) {
            return "Internal error: could not run passwd";
        } else {
            // Grab everything on first line after the last colon.  This is because
            // passwd will bunch it up like so:
            // "(current) UNIX password: Enter new UNIX password: Retype new UNIX password: You must choose a longer password"
            return output.section(':', -1).trimmed();
        }
    }

    return "";
}

QString SecurityPrivacy::badPasswordMessage(SecurityType type)
{
    switch (type) {
        case SecurityPrivacy::Passcode:
            return _("Incorrect passcode. Try again.");
        case SecurityPrivacy::Passphrase:
            return _("Incorrect passphrase. Try again.");
        default:
        case SecurityPrivacy::Swipe:
            return _("Could not set security mode");
    }
}

QString SecurityPrivacy::setSecurity(QString oldValue, QString value, SecurityType type)
{
    if (type == SecurityPrivacy::Swipe && !value.isEmpty())
        return "Internal error: trying to set password with swipe mode";

    SecurityType oldType = getSecurityType();
    if (type == oldType && value == oldValue)
        return ""; // nothing to do

    // We need to set three pieces of metadata:
    //
    // 1) PasswordDisplayHint
    // 2) AccountsService password mode (i.e. is user in nopasswdlogin group)
    // 3) The user's actual password
    //
    // If we fail any one of them, the whole thing is a wash and we try to roll
    // the already-changed metadata pieces back to their original values.

    if (!setDisplayHint(type)) {
        return _("Could not set security display hint");
    }

    if (type == SecurityPrivacy::Swipe) {
        if (!setPasswordModeWithPolicykit(type, oldValue)) {
            setDisplayHint(oldType);
            return badPasswordMessage(oldType);
        } else {
            // Successfully enabling Swipe must disable fingerprint auth.
            setEnableFingerprintIdentification(false);
        }
    } else {
        QString errorText = setPassword(oldValue, value);
        if (!errorText.isEmpty()) {
            if (errorText == dgettext("Linux-PAM", "Authentication token manipulation error")) {
                // Special case this common message because the one PAM gives is so awful
                setDisplayHint(oldType);
                return badPasswordMessage(oldType);
            } else if (oldValue != value) {
                // Only treat this as an error case if the passwords aren't
                // the same.  (If they are the same, and we're just switching
                // display hints, then passwd will give us an error message
                // like "Password unchanged" but we don't want to rely on
                // parsing that output.  Instead, if we got past the "bad old
                // password" part above and oldValue == value, we don't care
                // about any errors from passwd.)
                setDisplayHint(oldType);
                return errorText;
            }
            // else fall through to below
        }
        if (!setPasswordModeWithPolicykit(type, value)) {
            setDisplayHint(oldType);
            setPassword(value, oldValue);
            setPasswordModeWithPolicykit(oldType, oldValue); // needed to revert to swipe
            return badPasswordMessage(oldType);
        }

        if (type == SecurityPrivacy::Passcode) {
            // store the pincode length ( needed for auto-login and dots placeholder )
            m_accountsService.setUserProperty(AS_INTERFACE, PINCODE_LENGTH, value.length());
        }
    }

    Q_EMIT securityTypeChanged();
    return "";
}

bool SecurityPrivacy::hereEnabled()
{
    return m_accountsService.getUserProperty(HERE_IFACE,
                                             ENABLED_PROP).toBool();
}

void SecurityPrivacy::setHereEnabled(bool enabled)
{
    m_accountsService.setUserProperty(HERE_IFACE, ENABLED_PROP,
                                      QVariant::fromValue(enabled));
    Q_EMIT(hereEnabledChanged());
}

QString SecurityPrivacy::hereLicensePath()
{
    return m_accountsService.getUserProperty(HERE_IFACE,
                                             PATH_PROP).toString();
}

void SecurityPrivacy::signalEncryptionErrorOccurred(EncryptionErrorReason reason)
{
    qWarning() << "Error occurred during encryption:" << reason;
    Q_EMIT encryptionErrorOccurred(static_cast<int>(reason));
}

bool SecurityPrivacy::supportsFileSystemEncryption()
{
    DeviceInfo deviceInfo;
    if (deviceInfo.get("FilesystemEncryption", "false") != "true")
        return false;

    return true;
}

bool SecurityPrivacy::encryptionIsSetUp() {
    auto homeEnv = getenv("HOME");
    if (!homeEnv)
        return false;

    auto home = QString::fromUtf8(homeEnv);
    QProcess fscrypt;
    fscrypt.start("/usr/bin/fscrypt", QStringList() << "status" << home);
    fscrypt.waitForFinished();

    auto output = QString::fromUtf8(fscrypt.readAllStandardOutput());
    return output.contains("is encrypted with fscrypt");
}

bool SecurityPrivacy::verifyUserPassword(const QString passwd)
{
    CommandRunner runner;
    QObject::connect(&runner, &CommandRunner::passwordRequested, [&runner, passwd](){
        qDebug() << "Password requested (sudo verification)";
        runner.writeInput(passwd);
    });

    return runner.validatePassword();
}

void SecurityPrivacy::startEncryption(const QString passwd) {
    class RaiiExec
    {
    public:
        RaiiExec(std::function<void()> func = [](){}) : m_func(func) {};
        ~RaiiExec() { m_func(); };
    private:
        std::function<void()> m_func;
    };

    class EncryptionTask : public QThread
    {
    public:
        EncryptionTask(QObject* parent, const QString passwd)
          : QThread(parent),
            securityPrivacy(static_cast<SecurityPrivacy*>(parent)),
            runner(CommandRunner()),
            questionaire(Questionaire()),
            passwd(passwd)
        {
            QObject::connect(&runner, &CommandRunner::passwordRequested, [this](){
                qDebug() << "Password requested (sudo)";
                this->runner.writeInput(this->passwd);
            });
        }

        void removeKeepDisplayOnRequest(int id) {
            if (id == -1)
                return;

            QDBusInterface iface("com.canonical.Unity.Screen",
                                 "/com/canonical/Unity/Screen",
                                 "com.canonical.Unity.Screen",
                                 QDBusConnection::systemBus());
            iface.call("removeDisplayOnRequest", id);
        }

        void run() override
        {
            qDebug() << "Starting encryption from thread" << QThread::currentThread();

            QDBusInterface iface("com.canonical.Unity.Screen",
                                 "/com/canonical/Unity/Screen",
                                 "com.canonical.Unity.Screen",
                                 QDBusConnection::systemBus());
            QDBusReply<int> reply = iface.call("keepDisplayOn");
            int displayOnRequest = -1;
            if (reply.isValid()) {
                displayOnRequest = reply.value();
            }
            RaiiExec resolveDisplayOn([=]() {
                removeKeepDisplayOnRequest(displayOnRequest);
            });

            std::string pam_setup;
            std::string protector;
            Questionaire::Questions questions {
                // Don't create custom protectors, use the login one
                Questionaire::Question {"Should we create a new protector?", [](const std::string&){
                    return std::string("n");
                }},
                // Use login protector
                Questionaire::Question {"Your login passphrase", [&](const std::string& question) {
                    auto qQuestion = QString::fromStdString(question);
                    auto split = qQuestion.split(" ", Qt::SkipEmptyParts);
                    if (split.length() == 0)
                        return std::string("");

                    qDebug() << "Selected option:" << qQuestion;
                    pam_setup = split[0].toStdString();
                    return std::string("");
                }},
                Questionaire::Question {"Enter the source number for the new protector", [&pam_setup](const std::string&){
                    return pam_setup;
                }},
                // Select the login protector
                Questionaire::Question {"login protector", [&](const std::string& question) {
                    auto qQuestion = QString::fromStdString(question);
                    auto split = qQuestion.split(" ", Qt::SkipEmptyParts);
                    if (split.length() == 0)
                        return std::string("");

                    qDebug() << "Selected protector:" << qQuestion;
                    protector = split[0].toStdString();
                    return std::string("");
                }},
                // Enter protector
                Questionaire::Question {"Enter the number of protector to use", [&protector](const std::string&) {
                    return protector;
                }},
                // Enter password/PIN
                Questionaire::Question {"Enter login passphrase for", [&](const std::string&) {
                    return passwd.toStdString();
                }}
            };

            // Enable encryption features on a file system level when on ext4
            // f2fs for example doesn't require additional setup.
            struct statfs mntStat;
            if (statfs("/userdata", &mntStat)) {
                securityPrivacy->signalEncryptionErrorOccurred(EncryptionErrorReason::SetupFailed);
                return;
            }

            if (mntStat.f_type == EXT234_MAGIC) {
                // Find the actually mounted partition for enabling encryption
                // on a file system level.
                QByteArray findmntContents;
                if (runner.shell(QStringList() << "findmnt" << "--mtab" << "--noheadings" << "--output" << "source" << "/userdata",
                      true, &findmntContents) != 0) {
                    securityPrivacy->signalEncryptionErrorOccurred(EncryptionErrorReason::SetupFailed);
                    return;
                }

                const QString userdataPartition = QString::fromUtf8(findmntContents).trimmed();
                if (userdataPartition.isEmpty()) {
                    securityPrivacy->signalEncryptionErrorOccurred(EncryptionErrorReason::SetupFailed);
                    return;
                }

                // Set up encryption for the disk
                if (runner.sudo(QStringList() << "tune2fs" << "-O" << "encrypt" << userdataPartition, true) != 0) {
                    securityPrivacy->signalEncryptionErrorOccurred(EncryptionErrorReason::SetupFailed);
                    return;
                }
            }

            // Set up temporary directory
            if (QDir("/home/phablet-new").exists()) {
                if (runner.sudo(QStringList() << "rm" << "-rf" << "/home/phablet-new", true) != 0) {
                    securityPrivacy->signalEncryptionErrorOccurred(EncryptionErrorReason::SetupFailed);
                    return;
                }
            }

            // Check the size requirement using root privileges
            // Waydroid in the home directory is not owned by phablet, meaning it would be lost
            // during the size calculation out of permission errors.
            // Hence check the storage requirement using sudo.
            QByteArray duContents;
            if (runner.sudo(QStringList() << "du" << "-d0" << "-b" << "/home/phablet", true, &duContents) != 0) {
                securityPrivacy->signalEncryptionErrorOccurred(EncryptionErrorReason::SetupFailed);
                return;
            }

            const auto duSplit = duContents.split('\t');
            if (duSplit.size() <= 0) {
                securityPrivacy->signalEncryptionErrorOccurred(EncryptionErrorReason::SetupFailed);
                return;
            }

            bool parseTest = false;
            qint64 usedSize = duSplit[0].toLongLong(&parseTest);
            if (!parseTest) {
                securityPrivacy->signalEncryptionErrorOccurred(EncryptionErrorReason::SetupFailed);
                return;
            }

            QStorageInfo homeStorage("/home");
            if (homeStorage.bytesFree() <= usedSize) {
                securityPrivacy->signalEncryptionErrorOccurred(EncryptionErrorReason::StorageLowFailed);
                return;
            }

            if (runner.sudo(QStringList() << "mkdir" << "-p" << "/home/phablet-new", true) != 0) {
                securityPrivacy->signalEncryptionErrorOccurred(EncryptionErrorReason::SetupFailed);
                return;
            }

            if (runner.sudo(QStringList() << "chown" << "phablet:phablet" << "/home/phablet-new", true) != 0) {
                securityPrivacy->signalEncryptionErrorOccurred(EncryptionErrorReason::SetupFailed);
                return;
            }

            if (runner.sudo(QStringList() << "chmod" << "700" << "/home/phablet-new", true) != 0) {
                securityPrivacy->signalEncryptionErrorOccurred(EncryptionErrorReason::SetupFailed);
                return;
            }

            // Run the fscrypt questionaire
            if (questionaire.run("/usr/bin/env FSCRYPT_ROOT_MNT=/userdata /usr/bin/fscrypt encrypt /home/phablet-new --user=phablet",
                  passwd.toStdString(), questions) != 0) {
                securityPrivacy->signalEncryptionErrorOccurred(EncryptionErrorReason::EncryptionFailed);
                return;
            }

            // Disable autologin
            if (QFile("/etc/lightdm/lightdm.conf.d/90-phablet.conf").exists()) {
                if (runner.sudo(QStringList() << "mv" << "/etc/lightdm/lightdm.conf.d/90-phablet.conf"
                                              << "/etc/lightdm/lightdm.conf.d/90-phablet.conf.off", true) != 0) {
                    securityPrivacy->signalEncryptionErrorOccurred(EncryptionErrorReason::DisableAutologinFailed);
                    return;
                }
            }

            // Migrate home files
            if (runner.sudo(QStringList() << "cp" << "-a" << "-T" << "/home/phablet" << "/home/phablet-new", true) != 0) {
                securityPrivacy->signalEncryptionErrorOccurred(EncryptionErrorReason::MigrationFailed);
                return;
            }

            // Switch directories
            if (runner.sudo(QStringList() << "mv" << "/home/phablet" << "/home/phablet.bak", true) != 0) {
                securityPrivacy->signalEncryptionErrorOccurred(EncryptionErrorReason::MigrationFailed);
                return;
            }

            if (runner.sudo(QStringList() << "mv" << "/home/phablet-new" << "/home/phablet", true) != 0) {
                securityPrivacy->signalEncryptionErrorOccurred(EncryptionErrorReason::MigrationFailed);
                return;
            }

            // Cleanup old directory
            if (runner.sudo(QStringList() << "rm" << "-rf" << "/home/phablet.bak", true) != 0) {
                securityPrivacy->signalEncryptionErrorOccurred(EncryptionErrorReason::CleanupFailed);
                return;
            }

            // Done, reboot now.
            if (runner.shell(QStringList() << "sync", true) != 0) {
                securityPrivacy->signalEncryptionErrorOccurred(EncryptionErrorReason::EndingFailed);
                return;
            }

            if (runner.sudo(QStringList() << "reboot" << "-f", true) != 0) {
                securityPrivacy->signalEncryptionErrorOccurred(EncryptionErrorReason::EndingFailed);
                return;
            }
        }

    private:
        SecurityPrivacy* securityPrivacy;
        CommandRunner runner;
        Questionaire questionaire;
        QString passwd;
    };

    EncryptionTask *task = new EncryptionTask(this, passwd);
    QObject::connect(task, &QThread::finished, task, &QObject::deleteLater);
    task->start();
}

bool SecurityPrivacy::usesV1EncryptionPolicies()
{
    QFile fscryptConfFile("/etc/fscrypt.conf");
    if (!fscryptConfFile.open(QFile::ReadOnly)) {
        return false;
    }
    const auto fscryptConfContent = fscryptConfFile.readAll();
    QJsonParseError error;
    const auto jsonDoc = QJsonDocument::fromJson(fscryptConfContent, &error);
    const auto options = jsonDoc.object().value("options");
    return options.toObject().value("policy_version").toString() == QStringLiteral("1");
}

#include "securityprivacy.moc"
