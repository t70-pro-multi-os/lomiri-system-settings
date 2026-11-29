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

#include <NetworkManager.h>

#include "ethernet-plugin.h"

#include <QProcessEnvironment>
#include <LomiriSystemSettings/ItemBase>

using namespace LomiriSystemSettings;

/* Ethernet is listed while NetworkManager manages an Ethernet device (a USB
 * Ethernet adapter); the USB gadget's own usb0, which NetworkManager leaves
 * alone, does not count. */
class EthernetItem: public ItemBase
{
    Q_OBJECT

public:
    explicit EthernetItem(const QVariantMap &staticData, QObject *parent = 0);
    ~EthernetItem();

private:
    static void clientReady(GObject *source, GAsyncResult *result, gpointer data);
    static void deviceAdded(NMClient *client, NMDevice *device, gpointer self);
    static void devicesChanged(gpointer self);
    void watch(NMDevice *device);
    void update();

    NMClient *m_client = nullptr;
    GCancellable *m_cancellable = nullptr;
};

EthernetItem::EthernetItem(const QVariantMap &staticData, QObject *parent):
    ItemBase(staticData, parent)
{
    const QString showAll = QProcessEnvironment::systemEnvironment().value(QStringLiteral("LSS_SHOW_ALL_UI"));
    if (!showAll.isEmpty()) {
        setVisible(true);
        return;
    }
    setVisible(false);
    m_cancellable = g_cancellable_new();
    nm_client_new_async(m_cancellable, clientReady, this);
}

EthernetItem::~EthernetItem()
{
    if (m_cancellable) {
        g_cancellable_cancel(m_cancellable);
        g_object_unref(m_cancellable);
    }
    if (m_client) {
        const GPtrArray *devices = nm_client_get_devices(m_client);
        for (guint i = 0; i < devices->len; i++)
            g_signal_handlers_disconnect_by_data(devices->pdata[i], this);
        g_signal_handlers_disconnect_by_data(m_client, this);
        g_object_unref(m_client);
    }
}

void EthernetItem::clientReady(GObject *, GAsyncResult *result, gpointer data)
{
    GError *error = nullptr;
    NMClient *client = nm_client_new_finish(result, &error);
    if (!client) {
        // Cancelled: the item is gone. Otherwise no NetworkManager: hidden.
        g_clear_error(&error);
        return;
    }
    auto self = static_cast<EthernetItem *>(data);
    self->m_client = client;
    g_signal_connect(client, "device-added", G_CALLBACK(deviceAdded), self);
    g_signal_connect_swapped(client, "device-removed", G_CALLBACK(devicesChanged), self);
    const GPtrArray *devices = nm_client_get_devices(client);
    for (guint i = 0; i < devices->len; i++)
        self->watch(NM_DEVICE(devices->pdata[i]));
    self->update();
}

void EthernetItem::deviceAdded(NMClient *, NMDevice *device, gpointer self)
{
    static_cast<EthernetItem *>(self)->watch(device);
    static_cast<EthernetItem *>(self)->update();
}

void EthernetItem::devicesChanged(gpointer self)
{
    static_cast<EthernetItem *>(self)->update();
}

void EthernetItem::watch(NMDevice *device)
{
    if (nm_device_get_device_type(device) != NM_DEVICE_TYPE_ETHERNET)
        return;
    g_signal_connect_swapped(device, "notify::state", G_CALLBACK(devicesChanged), this);
    g_signal_connect_swapped(device, "notify::managed", G_CALLBACK(devicesChanged), this);
}

void EthernetItem::update()
{
    bool present = false;
    const GPtrArray *devices = nm_client_get_devices(m_client);
    for (guint i = 0; !present && i < devices->len; i++) {
        NMDevice *device = NM_DEVICE(devices->pdata[i]);
        present = nm_device_get_device_type(device) == NM_DEVICE_TYPE_ETHERNET
                  && nm_device_get_managed(device)
                  && nm_device_get_state(device) != NM_DEVICE_STATE_UNMANAGED;
    }
    setVisible(present);
}

ItemBase *EthernetPlugin::createItem(const QVariantMap &staticData,
                                     QObject *parent)
{
    return new EthernetItem(staticData, parent);
}

#include "ethernet-plugin.moc"
