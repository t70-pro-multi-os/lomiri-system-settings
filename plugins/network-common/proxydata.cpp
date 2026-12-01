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

#include "proxydata.h"

#include <QList>

#include <algorithm>

namespace ProxyData {

const char Namespace[] = "com.lomiri.system-settings.proxy";

namespace {

const char *const fields[] = {"mode", "host", "port", "exclude"};

QByteArray key(const QByteArray &ns, const char *field)
{
    return ns + '.' + field;
}

NMSettingUser *userSetting(NMConnection *c)
{
    return NM_SETTING_USER(nm_connection_get_setting(c, NM_TYPE_SETTING_USER));
}

const char *data(NMSettingUser *s, const QByteArray &k)
{
    return nm_setting_user_get_data(s, k.constData());
}

// The other namespaces a manual proxy is kept under in this user data, as
// an earlier version wrote it: <namespace>.mode is "manual", with .host and
// .port.
QList<QByteArray> earlierNamespaces(NMSettingUser *s)
{
    static const QByteArray modeSuffix = QByteArrayLiteral(".proxy.mode");
    const QByteArray ours = key(Namespace, "mode");
    QList<QByteArray> found;
    guint n = 0;
    const char *const *keys = nm_setting_user_get_keys(s, &n);
    for (guint i = 0; i < n; ++i) {
        const QByteArray k(keys[i]);
        if (!k.endsWith(modeSuffix) || k == ours)
            continue;
        const QByteArray ns = k.left(k.size() - int(sizeof(".mode") - 1));
        if (g_strcmp0(data(s, k), "manual") == 0 && data(s, key(ns, "host")) && data(s, key(ns, "port")))
            found << ns;
    }
    std::sort(found.begin(), found.end());
    return found;
}

} // namespace

Manual read(NMConnection *connection)
{
    Manual manual;
    NMSettingUser *s = userSetting(connection);
    if (!s)
        return manual;
    QList<QByteArray> namespaces{QByteArray(Namespace)};
    namespaces += earlierNamespaces(s);
    for (const QByteArray &ns : namespaces) {
        if (g_strcmp0(data(s, key(ns, "mode")), "manual") == 0) {
            manual.set = true;
            manual.host = QString::fromUtf8(data(s, key(ns, "host")));
            manual.port = QString::fromUtf8(data(s, key(ns, "port")));
            manual.exclude = QString::fromUtf8(data(s, key(ns, "exclude")));
            break;
        }
    }
    return manual;
}

bool write(NMConnection *connection, bool manual, const QByteArray &host, const QByteArray &port,
           const QByteArray &exclude, GError **error)
{
    NMSettingUser *s = userSetting(connection);
    if (!s) {
        s = NM_SETTING_USER(nm_setting_user_new());
        nm_connection_add_setting(connection, NM_SETTING(s));
    }
    for (const QByteArray &ns : earlierNamespaces(s)) {
        for (const char *field : fields) {
            if (!nm_setting_user_set_data(s, key(ns, field).constData(), nullptr, error))
                return false;
        }
    }
    const QByteArray ns(Namespace);
    if (!nm_setting_user_set_data(s, key(ns, "mode").constData(), manual ? "manual" : nullptr, error)
        || !nm_setting_user_set_data(s, key(ns, "host").constData(), manual ? host.constData() : nullptr, error)
        || !nm_setting_user_set_data(s, key(ns, "port").constData(), manual ? port.constData() : nullptr, error)
        || !nm_setting_user_set_data(s, key(ns, "exclude").constData(),
                                     manual && !exclude.isEmpty() ? exclude.constData() : nullptr, error))
        return false;
    guint n = 0;
    nm_setting_user_get_keys(s, &n);
    if (n == 0)
        nm_connection_remove_setting(connection, NM_TYPE_SETTING_USER);
    return true;
}

} // namespace ProxyData
