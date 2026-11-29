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

#ifndef PULSESOUND_H
#define PULSESOUND_H

#include <QAbstractListModel>
#include <QHash>
#include <QObject>
#include <QStringList>
#include <QVariantList>

#include <pulse/volume.h>

struct pa_context;
struct pa_glib_mainloop;
struct pa_sink_info;
struct pa_sink_input_info;
struct pa_server_info;
struct pa_ext_stream_restore_info;
typedef struct _GSettings GSettings;

/* The streams apps play, one row each, as a desktop mixer (pavucontrol,
 * GNOME's sound settings) lists them: the app's name and icon from its
 * desktop entry, what it plays, its volume and whether it is muted. */
class AppStreamsModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    enum Roles {
        StreamIndexRole = Qt::UserRole + 1,
        NameRole,
        DetailRole,
        IconRole,
        VolumeRole,     // 0 to 1, 1 being the stream at full volume
        MutedRole,
        PausedRole,
        AdjustableRole, // the stream's volume can be changed
        AppKeyRole,     // what the app's own volume is kept by
    };

    struct Stream {
        uint32_t index = 0;
        QString name;
        QString detail;
        QString icon;
        pa_cvolume volume;
        bool muted = false;
        bool paused = false;
        bool adjustable = false;
        QString appKey;
    };

    explicit AppStreamsModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void update(const Stream &stream);
    void remove(uint32_t index);
    void clear();
    const Stream *find(uint32_t index) const;

Q_SIGNALS:
    void countChanged();

private:
    int row(uint32_t index) const;
    QList<Stream> m_streams;
};

/* PulseAudio for Settings > Sound: where media plays (a sink, or one port
 * of a sink, as the sound menu offers them), the volume of each stream role
 * kept by module-stream-restore as "sink-input-by-media-role:<role>" (the
 * entries the sound menu changes too) in Android's 15 steps, and the
 * streams apps are playing, with a volume and a mute switch each. */
class PulseSound : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool ready READ ready NOTIFY readyChanged)
    // [{ id, kind, description }], in PulseAudio's order.
    Q_PROPERTY(QVariantList outputs READ outputs NOTIFY outputsChanged)
    Q_PROPERTY(QString activeOutput READ activeOutput NOTIFY outputsChanged)
    Q_PROPERTY(int steps READ steps CONSTANT)
    Q_PROPERTY(AppStreamsModel *apps READ apps CONSTANT)
    // The sound menu keeps each app's own volume, a share of the volume of
    // its kind of sound (app-volumes of org.ayatana.indicator.sound).
    Q_PROPERTY(bool appVolumesKept READ appVolumesKept CONSTANT)

public:
    explicit PulseSound(QObject *parent = nullptr);
    ~PulseSound() override;

    bool ready() const { return m_ready; }
    QVariantList outputs() const { return m_outputs; }
    QString activeOutput() const { return m_activeOutput; }
    int steps() const { return 15; }
    AppStreamsModel *apps() const { return m_apps; }
    bool appVolumesKept() const { return m_indicatorSettings != nullptr; }

    // Makes the output's sink the default (streams follow it) and, for a
    // port, that port the sink's active one.
    Q_INVOKABLE void selectOutput(const QString &id);
    // The role's volume as a step from 0 to steps(), or -1 if unknown.
    Q_INVOKABLE int roleVolume(const QString &role) const;
    Q_INVOKABLE void setRoleVolume(const QString &role, int step);
    // One app stream's volume (0 to 1) and mute.
    Q_INVOKABLE void setStreamVolume(int streamIndex, double volume);
    Q_INVOKABLE void setStreamMuted(int streamIndex, bool muted);
    // An app's own volume (0 to 1, 1 when it has none) and setting it.
    Q_INVOKABLE double appVolume(const QString &appKey) const;
    Q_INVOKABLE void setAppVolume(const QString &appKey, double volume);

Q_SIGNALS:
    void readyChanged();
    void outputsChanged();
    void roleVolumesChanged();
    void appVolumesChanged();

private:
    void connectToServer();
    void scheduleReconnect();
    void refreshOutputs();
    void refreshRoleVolumes();
    void refreshStream(uint32_t index);

    static void contextStateCallback(pa_context *c, void *userdata);
    static void subscribeCallback(pa_context *c, int type, unsigned int index, void *userdata);
    static void serverInfoCallback(pa_context *c, const pa_server_info *info, void *userdata);
    static void sinkInfoCallback(pa_context *c, const pa_sink_info *sink, int eol, void *userdata);
    static void sinkInputInfoCallback(pa_context *c, const pa_sink_input_info *info, int eol, void *userdata);
    static void restoreReadCallback(pa_context *c, const pa_ext_stream_restore_info *info, int eol, void *userdata);
    static void restoreChangedCallback(pa_context *c, void *userdata);

    pa_glib_mainloop *m_mainloop = nullptr;
    pa_context *m_context = nullptr;
    bool m_ready = false;

    QVariantList m_outputs;
    QString m_activeOutput;
    QVariantList m_scanOutputs;
    QString m_scanActiveOutput;
    QString m_scanDefaultSink;

    // role -> step
    QHash<QString, int> m_roleSteps;
    QHash<QString, int> m_scanRoleSteps;

    AppStreamsModel *m_apps = nullptr;
    GSettings *m_indicatorSettings = nullptr;
};

#endif // PULSESOUND_H
