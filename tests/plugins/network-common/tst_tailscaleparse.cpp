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

#include "tailscaleparse.h"
#include "ziparchive.h"

#include <QFile>
#include <QtTest>

class TailscaleParseTest : public QObject
{
    Q_OBJECT

    static QByteArray data(const char *name)
    {
        QFile f(QStringLiteral(DATA_DIR "/") + QLatin1String(name));
        if (!f.open(QIODevice::ReadOnly))
            qFatal("no test data %s", name);
        return f.readAll();
    }

private Q_SLOTS:
    void status()
    {
        const QVariantMap s = TailscaleParse::status(data("status.json"));
        QVERIFY(s.value("valid").toBool());
        QCOMPARE(s.value("state").toString(), QStringLiteral("Running"));
        QVERIFY(!s.value("version").toString().isEmpty());
        QVERIFY(!s.value("version").toString().contains('-'));
        QCOMPARE(s.value("tailnet").toString(), QStringLiteral("example.com"));
        QCOMPARE(s.value("magicDNSSuffix").toString(), QStringLiteral("tail0000.ts.net"));
        QCOMPARE(s.value("health").toStringList().size(), 1);

        const QVariantMap self = s.value("self").toMap();
        QCOMPARE(self.value("name").toString(), QStringLiteral("device1"));
        QCOMPARE(self.value("dnsName").toString(), QStringLiteral("device1.tail0000.ts.net"));
        QVERIFY(self.value("ipv4").toString().startsWith("100.64."));
        QVERIFY(self.value("ipv6").toString().startsWith("fd7a:"));
        QVERIFY(self.value("mine").toBool());
        QCOMPARE(self.value("lastSeen").toString(), QString()); // Go's zero time

        const QVariantList peers = s.value("peers").toList();
        QCOMPARE(peers.size(), 18);
        // Sorted by name, numbers in order (device2 before device10).
        QStringList names;
        for (const QVariant &p : peers)
            names << p.toMap().value("name").toString();
        QVERIFY2(names.indexOf("device2") >= 0 && names.indexOf("device2") < names.indexOf("device10"),
                 qPrintable(names.join(' ')));

        int exitNodes = 0, mullvad = 0, mine = 0, others = 0, withUser = 0;
        for (const QVariant &v : peers) {
            const QVariantMap p = v.toMap();
            exitNodes += p.value("exitNodeOption").toBool();
            mine += p.value("mine").toBool();
            others += !p.value("mine").toBool();
            withUser += !p.value("user").toString().isEmpty();
            if (p.value("mullvad").toBool()) {
                mullvad++;
                const QVariantMap loc = p.value("location").toMap();
                QCOMPARE(loc.value("country").toString(), QStringLiteral("Sweden"));
                QCOMPARE(loc.value("city").toString(), QStringLiteral("Stockholm"));
                QCOMPARE(p.value("name").toString(), QStringLiteral("se-sto-wg-001"));
            }
            // Taildrop only to the user's own devices.
            if (p.value("taildrop").toBool())
                QVERIFY(p.value("mine").toBool());
        }
        QCOMPARE(exitNodes, 3);
        QCOMPARE(mullvad, 1);
        QVERIFY(mine > 0);
        QVERIFY(others > 0);
        QCOMPARE(withUser, peers.size());
    }

    void prefs()
    {
        const QVariantMap p = TailscaleParse::prefs(data("prefs.json"));
        QVERIFY(p.value("valid").toBool());
        QCOMPARE(p.value("controlURL").toString(), QStringLiteral("https://headscale.example.com"));
        QCOMPARE(p.value("routeAll").toBool(), false);
        QCOMPARE(p.value("corpDNS").toBool(), true);
        QCOMPARE(p.value("wantRunning").toBool(), true);
        QCOMPARE(p.value("operatorUser").toString(), QStringLiteral("phablet"));
        // The exit node routes are "run as exit node", not subnet routes.
        QCOMPARE(p.value("advertiseRoutes").toStringList(), QStringList{"198.51.100.0/24"});
        QVERIFY(p.value("advertiseExitNode").toBool());
        QCOMPARE(p.value("loginName").toString(), QStringLiteral("user1"));
        // No key is ever read.
        for (auto it = p.constBegin(); it != p.constEnd(); ++it)
            QVERIFY(!it.value().toString().contains("privkey"));
    }

    void profiles()
    {
        const QVariantList p = TailscaleParse::profiles(data("switch.json"));
        QCOMPARE(p.size(), 2);
        QVERIFY(p.at(0).toMap().value("selected").toBool());
        QCOMPARE(p.at(0).toMap().value("nickname").toString(), QStringLiteral("home"));
        QCOMPARE(p.at(1).toMap().value("tailnet").toString(), QStringLiteral("example.org"));
        QVERIFY(!p.at(1).toMap().value("selected").toBool());
        QVERIFY(TailscaleParse::profiles("not json").isEmpty());
    }

    void suggestion()
    {
        QCOMPARE(TailscaleParse::suggestion(QString::fromUtf8(data("suggest.txt"))),
                 QStringLiteral("device3.tail0000.ts.net"));
        QCOMPARE(TailscaleParse::suggestion(QStringLiteral("No exit node suggestion is available.")), QString());
    }

    void dns()
    {
        const QVariantMap d = TailscaleParse::dnsStatus(data("dns.json"));
        QVERIFY(d.value("valid").toBool());
        QVERIFY(d.value("tailscaleDNS").toBool());
        QCOMPARE(d.value("selfDNSName").toString(), QStringLiteral("device0.tail0000.ts.net"));
        QCOMPARE(d.value("resolvers").toStringList(), (QStringList{"192.0.2.53", "1.1.1.1"}));
        const QVariantList split = d.value("splitDNS").toList();
        QCOMPARE(split.size(), 1);
        QCOMPARE(split.at(0).toMap().value("domain").toString(), QStringLiteral("corp.example.com"));
        QCOMPARE(split.at(0).toMap().value("resolvers").toStringList(), QStringList{"192.0.2.54"});
    }

    void lock()
    {
        const QVariantMap l = TailscaleParse::lockStatus(data("lock.json"));
        QVERIFY(l.value("valid").toBool());
        QVERIFY(!l.value("enabled").toBool());
        QVERIFY(l.value("nodeKey").toString().startsWith("nodekey:"));
        QVERIFY(l.value("publicKey").toString().startsWith("tlpub:"));
    }

    void ping()
    {
        QVariantMap r = TailscaleParse::pingLine("pong from device2 (100.64.0.2) via DERP(fra) in 45ms");
        QVERIFY(r.value("ok").toBool());
        QVERIFY(!r.value("direct").toBool());
        QCOMPARE(r.value("via").toString(), QStringLiteral("fra"));
        QCOMPARE(r.value("latency").toString(), QStringLiteral("45ms"));
        r = TailscaleParse::pingLine("pong from device2 (100.64.0.2, 41641) via 192.0.2.10:41641 in 12ms");
        QVERIFY(r.value("ok").toBool());
        QVERIFY(r.value("direct").toBool());
        QCOMPARE(r.value("address").toString(), QStringLiteral("100.64.0.2"));
        QCOMPARE(r.value("via").toString(), QStringLiteral("192.0.2.10:41641"));
        r = TailscaleParse::pingLine("pong from device2 (100.64.0.2) via peer-relay(192.0.2.11:7777) in 30ms");
        QVERIFY(!r.value("direct").toBool());
        QVERIFY(!TailscaleParse::pingLine("ping \"100.64.0.2\" timed out").value("ok").toBool());
    }

    void loginUrl()
    {
        QCOMPARE(TailscaleParse::loginUrl("\nTo authenticate, visit:\n\n\thttps://headscale.example.com/register/abc123\n\n"),
                 QStringLiteral("https://headscale.example.com/register/abc123"));
        QCOMPARE(TailscaleParse::loginUrl("Success."), QString());
        // A page named in an error is not a login page.
        QCOMPARE(TailscaleParse::loginUrl("see https://tailscale.com/s/foo for help"), QString());
    }

    void zip()
    {
        const QList<ZipArchive::Entry> in = {
            {QStringLiteral("home.conf"), QByteArray("[Interface]\nPrivateKey = x\n")},
            {QStringLiteral("work (2).conf"), QByteArray(5000, 'a')},
        };
        bool ok = false;
        const QList<ZipArchive::Entry> out = ZipArchive::read(ZipArchive::write(in), &ok);
        QVERIFY(ok);
        QCOMPARE(out, in);
        ZipArchive::read("not a zip", &ok);
        QVERIFY(!ok);
        // A deflated archive, as zip(1) and the WireGuard apps write them.
        const QByteArray deflated = QByteArray::fromBase64(
            "UEsDBBQAAAAIAAAAIVwhbT5AHQAAABsAAAAJAAAAdGVzdC5jb25mi/bMK0ktSktMTo3lCijKLEssSfVOrVSwVajgAgBQSwECFAMU"
            "AAAACAAAACFcIW0+QB0AAAAbAAAACQAAAAAAAAAAAAAAgAEAAAAAdGVzdC5jb25mUEsFBgAAAAABAAEANwAAAEQAAAAAAA==");
        const QList<ZipArchive::Entry> d = ZipArchive::read(deflated, &ok);
        QVERIFY(ok);
        QCOMPARE(d.size(), 1);
        QCOMPARE(d.at(0).first, QStringLiteral("test.conf"));
        QCOMPARE(d.at(0).second, QByteArray("[Interface]\nPrivateKey = x\n"));
    }
};

QTEST_GUILESS_MAIN(TailscaleParseTest)
#include "tst_tailscaleparse.moc"
