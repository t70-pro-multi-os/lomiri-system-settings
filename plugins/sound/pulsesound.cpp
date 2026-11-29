/*
 * Copyright (C) 2026 lexia lim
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
 */

#include "pulsesound.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusVariant>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QTimer>
#include <QVariantMap>
#include <cmath>
#include <cstring>

#include <gio/gio.h>
#include <glib.h>
#include <libintl.h>
#include <pulse/context.h>
#include <pulse/ext-stream-restore.h>
#include <pulse/glib-mainloop.h>
#include <pulse/introspect.h>
#include <pulse/subscribe.h>

namespace {

const char rolePrefix[] = "sink-input-by-media-role:";

struct RestoreEntry {
    pa_channel_map map;
    bool mute;
    QByteArray device;
};

// Entries as read last, kept to write a role's volume back with the same
// channel map, mute and device.
QHash<QString, RestoreEntry> &restoreEntries()
{
    static QHash<QString, RestoreEntry> entries;
    return entries;
}

void unrefOperation(pa_operation *o)
{
    if (o)
        pa_operation_unref(o);
}

// What a port is, for the page to name it in the user's language: the droid
// HAL's port names are not meant for people.
QString portKind(const pa_sink_port_info *port, bool droid)
{
    const QString name = QString::fromUtf8(port->name);
    if (droid) {
        if (name.contains(QLatin1String("usb")))
            return name.contains(QLatin1String("headset")) ? QStringLiteral("usb-headphones")
                                                         : QStringLiteral("usb-speaker");
        if (name.contains(QLatin1String("headset")) || name.contains(QLatin1String("headphone")))
            return QStringLiteral("headphones");
        if (name.contains(QLatin1String("speaker")))
            return QStringLiteral("speaker");
    }
    return QStringLiteral("device");
}

// --- which app a stream belongs to ---------------------------------------

struct AppEntry {
    QString name;
    QString icon;
};

QString iconUrl(const QString &icon, const QString &desktopPath)
{
    if (icon.isEmpty())
        return QString();
    if (icon.startsWith(QLatin1Char('/')))
        return QStringLiteral("file://") + icon;
    // Click apps name their icon relative to the package.
    if (icon.contains(QLatin1Char('/')) || icon.endsWith(QLatin1String(".png")) || icon.endsWith(QLatin1String(".svg"))) {
        const QString path = QFileInfo(desktopPath).dir().filePath(icon);
        if (QFileInfo::exists(path))
            return QStringLiteral("file://") + QFileInfo(path).canonicalFilePath();
    }
    return QStringLiteral("image://theme/") + icon;
}

bool readDesktopEntry(const QString &path, AppEntry *entry)
{
    if (path.isEmpty())
        return false;
    GKeyFile *file = g_key_file_new();
    bool ok = g_key_file_load_from_file(file, QFile::encodeName(path).constData(), G_KEY_FILE_NONE, nullptr);
    if (ok) {
        gchar *name = g_key_file_get_locale_string(file, "Desktop Entry", "Name", nullptr, nullptr);
        gchar *icon = g_key_file_get_string(file, "Desktop Entry", "Icon", nullptr);
        entry->name = QString::fromUtf8(name ? name : "");
        entry->icon = iconUrl(QString::fromUtf8(icon ? icon : ""), path);
        g_free(name);
        g_free(icon);
        ok = !entry->name.isEmpty();
    }
    g_key_file_free(file);
    return ok;
}

QString locateDesktop(const QString &id)
{
    if (id.isEmpty() || id.contains(QLatin1Char('/')))
        return QString();
    return QStandardPaths::locate(QStandardPaths::ApplicationsLocation, id + QStringLiteral(".desktop"));
}

// The desktop entry of the process's confinement: a click app's AppArmor
// label is its application id (pkg_app_version, the name of the desktop
// file click's hook writes), a snap's "snap.<snap>.<app>".
QString desktopForProcess(const QByteArray &pid)
{
    QByteArray label;
    for (const char *attr : {"/attr/apparmor/current", "/attr/current"}) {
        QFile file(QByteArray("/proc/") + pid + attr);
        if (file.open(QIODevice::ReadOnly)) {
            label = file.readAll().trimmed();
            break;
        }
    }
    const int mode = label.indexOf(" (");
    if (mode > 0)
        label.truncate(mode);
    const QString id = QString::fromUtf8(label);
    if (id.isEmpty() || id == QLatin1String("unconfined"))
        return QString();
    if (id.startsWith(QLatin1String("snap."))) {
        const QStringList parts = id.split(QLatin1Char('.'));
        if (parts.size() >= 3)
            return locateDesktop(parts[1] + QLatin1Char('_') + parts[2]);
        return QString();
    }
    if (id.count(QLatin1Char('_')) == 2)
        return locateDesktop(id);
    return QString();
}

// APP_ID, which lomiri-app-launch gives every app it starts (a legacy app's
// desktop file name, a click app's pkg_app_version). It stays when Chromium
// moves itself into a systemd scope of its own.
QString desktopForAppId(const QByteArray &pid)
{
    QFile file(QByteArray("/proc/") + pid + "/environ");
    if (!file.open(QIODevice::ReadOnly))
        return QString();
    const QList<QByteArray> vars = file.readAll().split('\0');
    for (const QByteArray &var : vars) {
        if (var.startsWith("APP_ID="))
            return locateDesktop(QString::fromUtf8(var.mid(7)));
    }
    return QString();
}

// A desktop entry named as the stream's application.name, or whose
// StartupWMClass is its binary (Electron apps, AppImages).
QString desktopByName(const QString &name, const QString &binary)
{
    for (const QString &dir : QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation)) {
        QDirIterator it(dir, {QStringLiteral("*.desktop")}, QDir::Files);
        while (it.hasNext()) {
            const QString path = it.next();
            GKeyFile *file = g_key_file_new();
            QString found;
            if (g_key_file_load_from_file(file, QFile::encodeName(path).constData(), G_KEY_FILE_NONE, nullptr)
                && !g_key_file_get_boolean(file, "Desktop Entry", "NoDisplay", nullptr)) {
                gchar *entryName = g_key_file_get_locale_string(file, "Desktop Entry", "Name", nullptr, nullptr);
                gchar *wmClass = g_key_file_get_string(file, "Desktop Entry", "StartupWMClass", nullptr);
                if ((!name.isEmpty() && entryName && QString::fromUtf8(entryName).compare(name, Qt::CaseInsensitive) == 0)
                    || (!binary.isEmpty() && wmClass && QString::fromUtf8(wmClass).compare(binary, Qt::CaseInsensitive) == 0))
                    found = path;
                g_free(entryName);
                g_free(wmClass);
            }
            g_key_file_free(file);
            if (!found.isEmpty())
                return found;
        }
    }
    return QString();
}

// Android's sound reaches PulseAudio only from Waydroid's container: its
// audio HAL, in Waydroid's LXC cgroup.
bool isWaydroid(const char *pid, const char *appName, const QString &binary)
{
    if (appName && QString::fromUtf8(appName).contains(QLatin1String("waydroid"), Qt::CaseInsensitive))
        return true;
    if (binary == QLatin1String("audioserver") || binary.startsWith(QLatin1String("android.hardware.audio")))
        return true;
    if (pid) {
        QFile file(QByteArray("/proc/") + pid + "/cgroup");
        if (file.open(QIODevice::ReadOnly) && file.readAll().contains("waydroid"))
            return true;
    }
    return false;
}

QVariant mprisProperty(const QString &service, const QString &interface, const QString &property)
{
    QDBusMessage call = QDBusMessage::createMethodCall(service, QStringLiteral("/org/mpris/MediaPlayer2"),
                                                       QStringLiteral("org.freedesktop.DBus.Properties"),
                                                       QStringLiteral("Get"));
    call << interface << property;
    const QDBusMessage reply = QDBusConnection::sessionBus().call(call, QDBus::Block, 200);
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty())
        return QVariant();
    return reply.arguments().first().value<QDBusVariant>().variant();
}

// media-hub plays for the apps that use its API and its stream does not say
// for whom: named after the player playing, as the sound menu does (the
// player's desktop entry), "Media" when none is.
AppEntry mediaServiceEntry()
{
    AppEntry entry;
    QDBusConnectionInterface *bus = QDBusConnection::sessionBus().interface();
    const QStringList services = bus ? bus->registeredServiceNames().value() : QStringList();
    for (const QString &service : services) {
        if (!service.startsWith(QLatin1String("org.mpris.MediaPlayer2.")))
            continue;
        if (mprisProperty(service, QStringLiteral("org.mpris.MediaPlayer2.Player"),
                          QStringLiteral("PlaybackStatus")).toString() != QLatin1String("Playing"))
            continue;
        const QString desktop = mprisProperty(service, QStringLiteral("org.mpris.MediaPlayer2"),
                                              QStringLiteral("DesktopEntry")).toString();
        if (readDesktopEntry(locateDesktop(desktop), &entry))
            return entry;
        entry.name = mprisProperty(service, QStringLiteral("org.mpris.MediaPlayer2"),
                                   QStringLiteral("Identity")).toString();
        if (!entry.name.isEmpty())
            break;
    }
    if (entry.name.isEmpty())
        entry.name = QString::fromUtf8(dgettext(nullptr, "Media"));
    entry.icon = QStringLiteral("image://theme/audio-x-generic-symbolic");
    return entry;
}

AppEntry describeApp(pa_proplist *props)
{
    static QHash<QString, AppEntry> cache;
    const char *pid = pa_proplist_gets(props, PA_PROP_APPLICATION_PROCESS_ID);
    const char *appId = pa_proplist_gets(props, PA_PROP_APPLICATION_ID);
    const char *binary = pa_proplist_gets(props, PA_PROP_APPLICATION_PROCESS_BINARY);
    const char *appName = pa_proplist_gets(props, PA_PROP_APPLICATION_NAME);
    const char *iconName = pa_proplist_gets(props, PA_PROP_APPLICATION_ICON_NAME);
    const QString binaryName = binary ? QFileInfo(QString::fromUtf8(binary)).fileName() : QString();

    // Not kept: who it plays for changes with the player playing.
    if (binaryName == QLatin1String("media-hub-server") || (appName && !strcmp(appName, "media-hub-server")))
        return mediaServiceEntry();

    const QString key = QStringLiteral("%1|%2|%3|%4").arg(QString::fromUtf8(pid ? pid : ""),
                                                          QString::fromUtf8(appId ? appId : ""),
                                                          QString::fromUtf8(binary ? binary : ""),
                                                          QString::fromUtf8(appName ? appName : ""));
    auto cached = cache.constFind(key);
    if (cached != cache.constEnd())
        return *cached;

    AppEntry entry;
    bool found = false;
    if (isWaydroid(pid, appName, binaryName)) {
        // Every Android app plays through Waydroid's one audio HAL.
        readDesktopEntry(locateDesktop(QStringLiteral("Waydroid")), &entry);
        entry.name = QStringLiteral("Android (Waydroid)");
        found = true;
    }
    // The app lomiri-app-launch started, its confinement, its
    // application.id, its binary, then a desktop entry of its name.
    if (!found && pid)
        found = readDesktopEntry(desktopForAppId(QByteArray(pid)), &entry);
    if (!found && pid)
        found = readDesktopEntry(desktopForProcess(QByteArray(pid)), &entry);
    if (!found && appId)
        found = readDesktopEntry(locateDesktop(QString::fromUtf8(appId)), &entry);
    if (!found && binary)
        found = readDesktopEntry(locateDesktop(binaryName), &entry);
    if (!found && (appName || binary))
        found = readDesktopEntry(desktopByName(QString::fromUtf8(appName ? appName : ""), binaryName), &entry);
    if (!found) {
        entry.name = QString::fromUtf8(appName ? appName : (binary ? binary : ""));
        entry.icon = iconName ? QStringLiteral("image://theme/") + QString::fromUtf8(iconName) : QString();
    }
    if (entry.icon.isEmpty())
        entry.icon = QStringLiteral("image://theme/audio-speakers-symbolic");
    if (cache.size() > 200)
        cache.clear();
    cache.insert(key, entry);
    return entry;
}

// What the stream plays, when the app says more than a stream's name.
QString streamDetail(pa_proplist *props, const QString &appName)
{
    const char *media = pa_proplist_gets(props, PA_PROP_MEDIA_NAME);
    if (!media)
        return QString();
    const QString detail = QString::fromUtf8(media).trimmed();
    static const QStringList generic = {
        QStringLiteral("playback stream"), QStringLiteral("playback"), QStringLiteral("playstream"),
        QStringLiteral("audio stream"), QStringLiteral("audiostream"), QStringLiteral("alsa playback"),
        QStringLiteral("simple directmedia layer"), QStringLiteral("output"), QStringLiteral("audio"),
    };
    if (detail.isEmpty() || detail.compare(appName, Qt::CaseInsensitive) == 0
        || generic.contains(detail.toLower()))
        return QString();
    return detail;
}

} // namespace

// --- AppStreamsModel -----------------------------------------------------

AppStreamsModel::AppStreamsModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int AppStreamsModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_streams.size();
}

QHash<int, QByteArray> AppStreamsModel::roleNames() const
{
    return {
        {StreamIndexRole, "streamIndex"},
        {NameRole, "name"},
        {DetailRole, "detail"},
        {IconRole, "icon"},
        {VolumeRole, "volume"},
        {MutedRole, "muted"},
        {PausedRole, "paused"},
        {AdjustableRole, "adjustable"},
        {AppKeyRole, "appKey"},
    };
}

QVariant AppStreamsModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_streams.size())
        return QVariant();
    const Stream &s = m_streams.at(index.row());
    switch (role) {
    case StreamIndexRole:
        return int(s.index);
    case NameRole:
        return s.name;
    case DetailRole:
        return s.detail;
    case IconRole:
        return s.icon;
    case VolumeRole:
        return s.volume.channels > 0 ? qBound(0.0, double(pa_cvolume_max(&s.volume)) / PA_VOLUME_NORM, 1.0) : 0.0;
    case MutedRole:
        return s.muted;
    case PausedRole:
        return s.paused;
    case AdjustableRole:
        return s.adjustable;
    case AppKeyRole:
        return s.appKey;
    }
    return QVariant();
}

int AppStreamsModel::row(uint32_t index) const
{
    for (int i = 0; i < m_streams.size(); i++)
        if (m_streams.at(i).index == index)
            return i;
    return -1;
}

const AppStreamsModel::Stream *AppStreamsModel::find(uint32_t index) const
{
    const int i = row(index);
    return i < 0 ? nullptr : &m_streams.at(i);
}

void AppStreamsModel::update(const Stream &stream)
{
    const int i = row(stream.index);
    if (i >= 0) {
        m_streams[i] = stream;
        Q_EMIT dataChanged(createIndex(i, 0), createIndex(i, 0));
        return;
    }
    beginInsertRows(QModelIndex(), m_streams.size(), m_streams.size());
    m_streams << stream;
    endInsertRows();
    Q_EMIT countChanged();
}

void AppStreamsModel::remove(uint32_t index)
{
    const int i = row(index);
    if (i < 0)
        return;
    beginRemoveRows(QModelIndex(), i, i);
    m_streams.removeAt(i);
    endRemoveRows();
    Q_EMIT countChanged();
}

void AppStreamsModel::clear()
{
    if (m_streams.isEmpty())
        return;
    beginResetModel();
    m_streams.clear();
    endResetModel();
    Q_EMIT countChanged();
}

// --- PulseSound ----------------------------------------------------------

namespace {
const char indicatorSchema[] = "org.ayatana.indicator.sound";
const char appVolumesKey[] = "app-volumes";
}

PulseSound::PulseSound(QObject *parent)
    : QObject(parent)
    , m_apps(new AppStreamsModel(this))
{
    GSettingsSchemaSource *source = g_settings_schema_source_get_default();
    GSettingsSchema *schema = source ? g_settings_schema_source_lookup(source, indicatorSchema, TRUE) : nullptr;
    if (schema) {
        if (g_settings_schema_has_key(schema, appVolumesKey)) {
            m_indicatorSettings = g_settings_new(indicatorSchema);
            g_signal_connect_swapped(m_indicatorSettings, "changed::app-volumes",
                                     G_CALLBACK(+[](PulseSound *self) { Q_EMIT self->appVolumesChanged(); }), this);
        }
        g_settings_schema_unref(schema);
    }
    m_mainloop = pa_glib_mainloop_new(nullptr);
    connectToServer();
}

PulseSound::~PulseSound()
{
    if (m_context) {
        pa_context_set_state_callback(m_context, nullptr, nullptr);
        pa_context_set_subscribe_callback(m_context, nullptr, nullptr);
        pa_ext_stream_restore_set_subscribe_cb(m_context, nullptr, nullptr);
        pa_context_disconnect(m_context);
        pa_context_unref(m_context);
    }
    if (m_mainloop)
        pa_glib_mainloop_free(m_mainloop);
    if (m_indicatorSettings) {
        g_signal_handlers_disconnect_by_data(m_indicatorSettings, this);
        g_object_unref(m_indicatorSettings);
    }
}

void PulseSound::connectToServer()
{
    pa_proplist *props = pa_proplist_new();
    pa_proplist_sets(props, PA_PROP_APPLICATION_NAME, "System Settings");
    pa_proplist_sets(props, PA_PROP_APPLICATION_ID, "lomiri-system-settings");
    pa_proplist_sets(props, PA_PROP_APPLICATION_ICON_NAME, "preferences-desktop-sounds");
    m_context = pa_context_new_with_proplist(pa_glib_mainloop_get_api(m_mainloop), "Sound settings", props);
    pa_proplist_free(props);
    pa_context_set_state_callback(m_context, contextStateCallback, this);
    if (pa_context_connect(m_context, nullptr, PA_CONTEXT_NOFAIL, nullptr) < 0)
        scheduleReconnect();
}

void PulseSound::scheduleReconnect()
{
    if (m_context) {
        pa_context_set_state_callback(m_context, nullptr, nullptr);
        pa_context_set_subscribe_callback(m_context, nullptr, nullptr);
        pa_ext_stream_restore_set_subscribe_cb(m_context, nullptr, nullptr);
        pa_context_unref(m_context);
        m_context = nullptr;
    }
    m_apps->clear();
    if (m_ready) {
        m_ready = false;
        Q_EMIT readyChanged();
    }
    QTimer::singleShot(2000, this, [this] { connectToServer(); });
}

void PulseSound::contextStateCallback(pa_context *c, void *userdata)
{
    auto self = static_cast<PulseSound *>(userdata);
    switch (pa_context_get_state(c)) {
    case PA_CONTEXT_READY:
        pa_context_set_subscribe_callback(c, reinterpret_cast<pa_context_subscribe_cb_t>(subscribeCallback), self);
        unrefOperation(pa_context_subscribe(
            c, pa_subscription_mask_t(PA_SUBSCRIPTION_MASK_SINK | PA_SUBSCRIPTION_MASK_SERVER
                                      | PA_SUBSCRIPTION_MASK_CARD | PA_SUBSCRIPTION_MASK_SINK_INPUT),
            nullptr, nullptr));
        pa_ext_stream_restore_set_subscribe_cb(c, restoreChangedCallback, self);
        unrefOperation(pa_ext_stream_restore_subscribe(c, 1, nullptr, nullptr));
        self->m_ready = true;
        Q_EMIT self->readyChanged();
        self->refreshOutputs();
        self->refreshRoleVolumes();
        unrefOperation(pa_context_get_sink_input_info_list(c, sinkInputInfoCallback, self));
        break;
    case PA_CONTEXT_FAILED:
    case PA_CONTEXT_TERMINATED:
        self->scheduleReconnect();
        break;
    default:
        break;
    }
}

void PulseSound::subscribeCallback(pa_context *, int type, unsigned int index, void *userdata)
{
    auto self = static_cast<PulseSound *>(userdata);
    const int facility = type & PA_SUBSCRIPTION_EVENT_FACILITY_MASK;
    const int event = type & PA_SUBSCRIPTION_EVENT_TYPE_MASK;
    if (facility == PA_SUBSCRIPTION_EVENT_SINK_INPUT) {
        if (event == PA_SUBSCRIPTION_EVENT_REMOVE)
            self->m_apps->remove(index);
        else
            self->refreshStream(index);
        return;
    }
    if (facility == PA_SUBSCRIPTION_EVENT_SINK || facility == PA_SUBSCRIPTION_EVENT_SERVER
        || facility == PA_SUBSCRIPTION_EVENT_CARD)
        self->refreshOutputs();
}

void PulseSound::refreshOutputs()
{
    if (!m_context || !m_ready)
        return;
    m_scanOutputs.clear();
    m_scanActiveOutput.clear();
    unrefOperation(pa_context_get_server_info(m_context, serverInfoCallback, this));
}

void PulseSound::serverInfoCallback(pa_context *c, const pa_server_info *info, void *userdata)
{
    auto self = static_cast<PulseSound *>(userdata);
    self->m_scanDefaultSink = QString::fromUtf8(info && info->default_sink_name ? info->default_sink_name : "");
    unrefOperation(pa_context_get_sink_info_list(c, sinkInfoCallback, self));
}

void PulseSound::sinkInfoCallback(pa_context *, const pa_sink_info *sink, int eol, void *userdata)
{
    auto self = static_cast<PulseSound *>(userdata);
    if (eol != 0) {
        if (self->m_scanOutputs != self->m_outputs || self->m_scanActiveOutput != self->m_activeOutput) {
            self->m_outputs = self->m_scanOutputs;
            self->m_activeOutput = self->m_scanActiveOutput;
            Q_EMIT self->outputsChanged();
        }
        return;
    }
    if (!sink)
        return;

    const char *deviceClass = pa_proplist_gets(sink->proplist, "device.class");
    if (deviceClass && (!strcmp(deviceClass, "abstract") || !strcmp(deviceClass, "filter")
                        || !strcmp(deviceClass, "monitor")))
        return;

    // The droid HAL's sink lists every device of the audio policy as a
    // port; only the ones it reports connected (speaker, wired, USB) are
    // outputs, not Bluetooth SCO, FM or docks, nor the parking port or the
    // combined ones for ringtones.
    const bool droid = sink->driver && strstr(sink->driver, "droid");
    const QString sinkName = QString::fromUtf8(sink->name);
    const bool isDefault = (sinkName == self->m_scanDefaultSink);
    const QString activePort = sink->active_port ? QString::fromUtf8(sink->active_port->name) : QString();
    const QString description = QString::fromUtf8(sink->description ? sink->description : sink->name);

    QVariantList ports;
    QStringList portNames;
    for (uint32_t n = 0; n < sink->n_ports; n++) {
        const pa_sink_port_info *port = sink->ports[n];
        if (port->available == PA_PORT_AVAILABLE_NO || strstr(port->name, "parking") || strchr(port->name, '+'))
            continue;
        if (droid && port->available != PA_PORT_AVAILABLE_YES)
            continue;
        QVariantMap output;
        output[QStringLiteral("id")] = sinkName + QLatin1Char('\t') + QString::fromUtf8(port->name);
        output[QStringLiteral("kind")] = portKind(port, droid);
        output[QStringLiteral("description")] = QString::fromUtf8(port->description ? port->description : port->name);
        ports << output;
        portNames << QString::fromUtf8(port->name);
    }

    if (!droid && ports.size() <= 1) {
        // One output for the whole sink (a Bluetooth or USB device), named
        // after the device.
        QVariantMap output;
        output[QStringLiteral("id")] = ports.size() == 1 ? ports[0].toMap()[QStringLiteral("id")].toString() : sinkName;
        output[QStringLiteral("kind")] = QStringLiteral("device");
        output[QStringLiteral("description")] = description;
        self->m_scanOutputs << output;
        if (isDefault)
            self->m_scanActiveOutput = output[QStringLiteral("id")].toString();
        return;
    }
    for (int n = 0; n < ports.size(); n++) {
        self->m_scanOutputs << ports[n];
        if (isDefault && portNames[n] == activePort)
            self->m_scanActiveOutput = ports[n].toMap()[QStringLiteral("id")].toString();
    }
}

void PulseSound::selectOutput(const QString &id)
{
    if (!m_context || !m_ready || id.isEmpty())
        return;
    const QStringList parts = id.split(QLatin1Char('\t'));
    const QByteArray sink = parts[0].toUtf8();
    if (parts.size() > 1)
        unrefOperation(pa_context_set_sink_port_by_name(m_context, sink.constData(),
                                                        parts[1].toUtf8().constData(), nullptr, nullptr));
    unrefOperation(pa_context_set_default_sink(m_context, sink.constData(), nullptr, nullptr));
}

void PulseSound::refreshRoleVolumes()
{
    if (!m_context || !m_ready)
        return;
    m_scanRoleSteps.clear();
    unrefOperation(pa_ext_stream_restore_read(m_context, restoreReadCallback, this));
}

void PulseSound::restoreChangedCallback(pa_context *, void *userdata)
{
    static_cast<PulseSound *>(userdata)->refreshRoleVolumes();
}

void PulseSound::restoreReadCallback(pa_context *, const pa_ext_stream_restore_info *info, int eol, void *userdata)
{
    auto self = static_cast<PulseSound *>(userdata);
    if (eol != 0) {
        if (self->m_scanRoleSteps != self->m_roleSteps) {
            self->m_roleSteps = self->m_scanRoleSteps;
            Q_EMIT self->roleVolumesChanged();
        }
        return;
    }
    if (!info || !info->name || strncmp(info->name, rolePrefix, sizeof(rolePrefix) - 1))
        return;
    const QString role = QString::fromUtf8(info->name + sizeof(rolePrefix) - 1);
    restoreEntries()[role] = RestoreEntry{info->channel_map, info->mute != 0, QByteArray(info->device)};
    if (info->volume.channels > 0) {
        const double fraction = double(pa_cvolume_avg(&info->volume)) / PA_VOLUME_NORM;
        self->m_scanRoleSteps[role] = qBound(0, int(std::lround(fraction * self->steps())), self->steps());
    }
}

int PulseSound::roleVolume(const QString &role) const
{
    return m_roleSteps.value(role, -1);
}

void PulseSound::setRoleVolume(const QString &role, int step)
{
    if (!m_context || !m_ready)
        return;
    step = qBound(0, step, steps());
    const QByteArray name = QByteArray(rolePrefix) + role.toUtf8();

    pa_ext_stream_restore_info info;
    memset(&info, 0, sizeof(info));
    info.name = name.constData();
    QByteArray device;
    auto it = restoreEntries().constFind(role);
    if (it != restoreEntries().constEnd() && pa_channel_map_valid(&it->map)) {
        info.channel_map = it->map;
        info.mute = it->mute;
        device = it->device;
    } else {
        pa_channel_map_init_mono(&info.channel_map);
    }
    info.device = device.isEmpty() ? nullptr : device.constData();
    // A step is the position of Android's volume slider, which PulseAudio's
    // volume is as a fraction of PA_VOLUME_NORM (the droid sink plays it
    // with the stock gain table).
    pa_cvolume_set(&info.volume, info.channel_map.channels,
                   pa_volume_t(std::lround(double(PA_VOLUME_NORM) * step / steps())));
    // Applied to the streams of the role playing now as well.
    unrefOperation(pa_ext_stream_restore_write(m_context, PA_UPDATE_REPLACE, &info, 1, 1, nullptr, nullptr));
    m_roleSteps[role] = step;
    Q_EMIT roleVolumesChanged();
}

// --- app streams -----------------------------------------------------------

void PulseSound::refreshStream(uint32_t index)
{
    if (!m_context || !m_ready)
        return;
    unrefOperation(pa_context_get_sink_input_info(m_context, index, sinkInputInfoCallback, this));
}

void PulseSound::sinkInputInfoCallback(pa_context *c, const pa_sink_input_info *info, int eol, void *userdata)
{
    auto self = static_cast<PulseSound *>(userdata);
    if (eol != 0 || !info)
        return;
    // Every app's stream, the short event sounds (a browser's notification
    // sound) too, for its app's volume to be set; not this page's own, nor a
    // stream no app owns (a loopback of a module), nor a call's (the call
    // volume is the Calls volume above).
    const char *role = pa_proplist_gets(info->proplist, PA_PROP_MEDIA_ROLE);
    const bool own = info->client == pa_context_get_index(c);
    const bool call = role && !strcmp(role, "phone");
    const bool anonymous = info->client == PA_INVALID_INDEX
                           || (!pa_proplist_gets(info->proplist, PA_PROP_APPLICATION_NAME)
                               && !pa_proplist_gets(info->proplist, PA_PROP_APPLICATION_PROCESS_ID));
    if (own || call || anonymous) {
        self->m_apps->remove(info->index);
        return;
    }
    AppStreamsModel::Stream stream;
    const AppEntry app = describeApp(info->proplist);
    stream.index = info->index;
    stream.name = app.name;
    stream.detail = streamDetail(info->proplist, app.name);
    stream.icon = app.icon;
    stream.volume = info->volume;
    stream.muted = info->mute != 0;
    stream.paused = info->corked != 0;
    stream.adjustable = info->has_volume && info->volume_writable;
    // As module-stream-restore keeps a stream without a role, and the sound
    // menu an app's own volume.
    const char *appId = pa_proplist_gets(info->proplist, PA_PROP_APPLICATION_ID);
    const char *appName = pa_proplist_gets(info->proplist, PA_PROP_APPLICATION_NAME);
    stream.appKey = QString::fromUtf8(appId && *appId ? appId : (appName ? appName : ""));
    self->m_apps->update(stream);
}

void PulseSound::setStreamVolume(int streamIndex, double volume)
{
    if (!m_context || !m_ready || streamIndex < 0)
        return;
    const AppStreamsModel::Stream *stream = m_apps->find(uint32_t(streamIndex));
    if (!stream || !stream->adjustable || stream->volume.channels == 0)
        return;
    // Scaled as a whole, keeping the balance between the channels.
    pa_cvolume cv = stream->volume;
    pa_cvolume_scale(&cv, pa_volume_t(std::lround(qBound(0.0, volume, 1.0) * PA_VOLUME_NORM)));
    unrefOperation(pa_context_set_sink_input_volume(m_context, uint32_t(streamIndex), &cv, nullptr, nullptr));
}

void PulseSound::setStreamMuted(int streamIndex, bool muted)
{
    if (!m_context || !m_ready || streamIndex < 0)
        return;
    unrefOperation(pa_context_set_sink_input_mute(m_context, uint32_t(streamIndex), muted ? 1 : 0, nullptr, nullptr));
}

double PulseSound::appVolume(const QString &appKey) const
{
    if (!m_indicatorSettings || appKey.isEmpty())
        return 1.0;
    GVariant *map = g_settings_get_value(m_indicatorSettings, appVolumesKey);
    double volume = 1.0;
    if (!g_variant_lookup(map, appKey.toUtf8().constData(), "d", &volume))
        volume = 1.0;
    g_variant_unref(map);
    return qBound(0.0, volume, 1.0);
}

void PulseSound::setAppVolume(const QString &appKey, double volume)
{
    if (!m_indicatorSettings || appKey.isEmpty())
        return;
    volume = qBound(0.0, volume, 1.0);
    const QByteArray key = appKey.toUtf8();
    GVariant *old = g_settings_get_value(m_indicatorSettings, appVolumesKey);
    GVariantBuilder builder;
    g_variant_builder_init(&builder, G_VARIANT_TYPE("a{sd}"));
    GVariantIter iter;
    const gchar *k;
    double v;
    g_variant_iter_init(&iter, old);
    while (g_variant_iter_next(&iter, "{&sd}", &k, &v))
        if (key != k)
            g_variant_builder_add(&builder, "{sd}", k, v);
    // Full volume is no volume of its own: the app follows its kind of sound.
    if (volume < 0.995)
        g_variant_builder_add(&builder, "{sd}", key.constData(), volume);
    g_settings_set_value(m_indicatorSettings, appVolumesKey, g_variant_builder_end(&builder));
    g_variant_unref(old);
}
