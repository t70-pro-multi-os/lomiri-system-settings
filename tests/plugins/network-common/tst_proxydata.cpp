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

#include <QMap>
#include <QtTest>

namespace {

using Data = QMap<QByteArray, QByteArray>;

const QByteArray earlier = QByteArrayLiteral("org.example.proxy");

Data manualData(const QByteArray &ns, const QByteArray &host = "proxy.example.com",
                const QByteArray &port = "3128", const QByteArray &exclude = "example.org,*.local")
{
    Data d{{ns + ".mode", "manual"}, {ns + ".host", host}, {ns + ".port", port}};
    if (!exclude.isEmpty())
        d.insert(ns + ".exclude", exclude);
    return d;
}

NMConnection *profile(const Data &userData)
{
    NMConnection *c = nm_simple_connection_new();
    NMSetting *s = nm_setting_connection_new();
    char *uuid = nm_utils_uuid_generate();
    g_object_set(s, NM_SETTING_CONNECTION_ID, "test", NM_SETTING_CONNECTION_UUID, uuid,
                 NM_SETTING_CONNECTION_TYPE, NM_SETTING_WIRED_SETTING_NAME, nullptr);
    g_free(uuid);
    nm_connection_add_setting(c, s);
    nm_connection_add_setting(c, nm_setting_wired_new());
    if (!userData.isEmpty()) {
        NMSettingUser *u = NM_SETTING_USER(nm_setting_user_new());
        for (auto i = userData.cbegin(); i != userData.cend(); ++i)
            nm_setting_user_set_data(u, i.key().constData(), i.value().constData(), nullptr);
        nm_connection_add_setting(c, NM_SETTING(u));
    }
    return c;
}

Data userDataOf(NMConnection *c)
{
    Data d;
    NMSettingUser *u = NM_SETTING_USER(nm_connection_get_setting(c, NM_TYPE_SETTING_USER));
    if (!u)
        return d;
    guint n = 0;
    const char *const *keys = nm_setting_user_get_keys(u, &n);
    for (guint i = 0; i < n; ++i)
        d.insert(keys[i], nm_setting_user_get_data(u, keys[i]));
    return d;
}

} // namespace

class ProxyDataTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void currentKeysAreValid()
    {
        for (const char *field : {"mode", "host", "port", "exclude"}) {
            const QByteArray key = QByteArray(ProxyData::Namespace) + '.' + field;
            QVERIFY2(nm_setting_user_check_key(key.constData(), nullptr), key.constData());
        }
        QCOMPARE(QByteArray(ProxyData::Namespace), QByteArray("com.lomiri.system-settings.proxy"));
    }

    void readCurrent()
    {
        NMConnection *c = profile(manualData(ProxyData::Namespace));
        const ProxyData::Manual m = ProxyData::read(c);
        QVERIFY(m.set);
        QCOMPARE(m.host, QStringLiteral("proxy.example.com"));
        QCOMPARE(m.port, QStringLiteral("3128"));
        QCOMPARE(m.exclude, QStringLiteral("example.org,*.local"));
        g_object_unref(c);
    }

    void readEarlier()
    {
        NMConnection *c = profile(manualData(earlier, "old.example.com", "8080", QByteArray()));
        const ProxyData::Manual m = ProxyData::read(c);
        QVERIFY(m.set);
        QCOMPARE(m.host, QStringLiteral("old.example.com"));
        QCOMPARE(m.port, QStringLiteral("8080"));
        QCOMPARE(m.exclude, QString());
        g_object_unref(c);
    }

    void currentWins()
    {
        Data d = manualData(earlier, "old.example.com");
        d.insert(manualData(ProxyData::Namespace, "new.example.com"));
        NMConnection *c = profile(d);
        QCOMPARE(ProxyData::read(c).host, QStringLiteral("new.example.com"));
        g_object_unref(c);
    }

    void notOurs_data()
    {
        QTest::addColumn<Data>("data");
        QTest::newRow("not manual") << Data{{"org.other.proxy.mode", "auto"}, {"org.other.proxy.host", "h"},
                                            {"org.other.proxy.port", "1"}};
        QTest::newRow("no port") << Data{{"org.other.proxy.mode", "manual"}, {"org.other.proxy.host", "h"}};
        QTest::newRow("not .proxy") << Data{{"org.other.app.mode", "manual"}, {"org.other.app.host", "h"},
                                            {"org.other.app.port", "1"}};
    }

    void notOurs()
    {
        QFETCH(Data, data);
        NMConnection *c = profile(data);
        QVERIFY(!ProxyData::read(c).set);
        // Saving no proxy leaves them as they are.
        QVERIFY(ProxyData::write(c, false, QByteArray(), QByteArray(), QByteArray(), nullptr));
        QCOMPARE(userDataOf(c), data);
        g_object_unref(c);
    }

    void writeMovesEarlier()
    {
        Data d = manualData(earlier);
        d.insert("org.other.app.key", "kept");
        NMConnection *c = profile(d);
        QVERIFY(ProxyData::write(c, true, "proxy.example.com", "3128", "example.org,*.local", nullptr));
        Data expected = manualData(ProxyData::Namespace);
        expected.insert("org.other.app.key", "kept");
        QCOMPARE(userDataOf(c), expected);
        QVERIFY(nm_connection_verify(c, nullptr));
        g_object_unref(c);
    }

    void writeNoneRemovesEverything()
    {
        Data d = manualData(earlier);
        d.insert(manualData(ProxyData::Namespace));
        NMConnection *c = profile(d);
        QVERIFY(ProxyData::write(c, false, QByteArray(), QByteArray(), QByteArray(), nullptr));
        QVERIFY(!ProxyData::read(c).set);
        // No data left: no user setting.
        QVERIFY(!nm_connection_get_setting(c, NM_TYPE_SETTING_USER));
        g_object_unref(c);
    }

    void writeWithoutExclude()
    {
        NMConnection *c = profile(Data());
        QVERIFY(ProxyData::write(c, true, "10.0.0.1", "8080", QByteArray(), nullptr));
        QCOMPARE(userDataOf(c), manualData(ProxyData::Namespace, "10.0.0.1", "8080", QByteArray()));
        g_object_unref(c);
    }
};

QTEST_GUILESS_MAIN(ProxyDataTest)
#include "tst_proxydata.moc"
