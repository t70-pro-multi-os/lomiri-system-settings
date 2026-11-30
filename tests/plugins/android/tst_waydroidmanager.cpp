/*
 * Settings > Android: WaydroidManager with a fake waydroid, pkexec and cfg.
 *
 * Copyright (C) 2026 lexia lim
 *
 * This program is free software: you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 3, as published
 * by the Free Software Foundation.
 */

#include "waydroidmanager.h"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTextStream>

class TstWaydroidManager : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;
    QString m_log;

    void write(const QString &name, const QString &text, bool exec = false)
    {
        QFile f(m_dir.filePath(name));
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write(text.toUtf8());
        f.close();
        if (exec)
            f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    }

    QStringList calls()
    {
        QFile f(m_log);
        if (!f.open(QIODevice::ReadOnly))
            return {};
        return QString::fromUtf8(f.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    }

    bool waitIdle(WaydroidManager &m, int ms = 20000)
    {
        return QTest::qWaitFor([&]() { return !m.busy(); }, ms);
    }

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_dir.isValid());
        m_log = m_dir.filePath("calls");
        // A fake waydroid whose session state lives in a file.
        write("waydroid", QStringLiteral(
            "#!/bin/sh\n"
            "d=$(dirname \"$0\")\n"
            "echo \"waydroid $*\" >> \"$d/calls\"\n"
            "state=$(cat \"$d/session\" 2>/dev/null || echo STOPPED)\n"
            "case \"$1 $2\" in\n"
            "  'status '*) printf 'Session:\\t%s\\nVendor type:\\tHALIUM_16\\n' \"$state\" ;;\n"
            "  'session start') echo RUNNING > \"$d/session\" ;;\n"
            "  'show-full-ui '*) echo RUNNING > \"$d/session\" ;;\n"
            "  'session stop') echo STOPPED > \"$d/session\" ;;\n"
            "  'prop get') [ \"$state\" = RUNNING ] || exit 1; cat \"$d/mw\" 2>/dev/null || echo true ;;\n"
            "  'prop set') echo \"$4\" > \"$d/mw\" ;;\n"
            "  'app list') printf 'Name: Settings\\npackageName: com.android.settings\\ncategories:\\n\\tandroid.intent.category.LAUNCHER\\nName: YouTube\\npackageName: com.google.android.youtube\\nName: Bad\\npackageName: ../x\\n' ;;\n"
            "esac\n"), true);
        write("pkexec", QStringLiteral(
            "#!/bin/sh\n"
            "d=$(dirname \"$0\")\n"
            "echo \"pkexec $*\" >> \"$d/calls\"\n"
            "[ -e \"$d/deny\" ] && exit 126\n"
            "case \"$2\" in export-logs) echo /home/x/Documents/waydroid-log-1.tar.gz ;; esac\n"
            "exit 0\n"), true);
        write("waydroid.cfg", QStringLiteral(
            "[waydroid]\narch = arm64\nsystem_datetime = 1795966725\nvendor_datetime = 1795943367\n"
            "system_ota = file://%1/GAPPS.json\nvendor_ota = file://%1/HALIUM_16.json\nusb_host = False\n\n"
            "[properties]\n").arg(m_dir.path()));
        write("waydroid_base.prop", QStringLiteral("ro.x=1\npersist.waydroid.multi_windows=true\n"));
        write("GAPPS.json", QStringLiteral(
            "{\"response\": [{\"datetime\": 1796000000, \"size\": 1311734916, \"filename\": \"s.zip\"}]}"));
        write("HALIUM_16.json", QStringLiteral(
            "{\"response\": [{\"datetime\": 1795943367, \"size\": 43201173, \"filename\": \"v.zip\"}]}"));
        qputenv("WAYDROID_MANAGER_WORK", m_dir.path().toLocal8Bit());
        qputenv("WAYDROID_MANAGER_WAYDROID", m_dir.filePath("waydroid").toLocal8Bit());
        qputenv("WAYDROID_MANAGER_PKEXEC", m_dir.filePath("pkexec").toLocal8Bit());
        qputenv("WAYDROID_MANAGER_HELPER", "/usr/libexec/waydroid-manager-helper");
        qputenv("XDG_CONFIG_HOME", m_dir.filePath("config").toLocal8Bit());
    }

    void init()
    {
        QFile::remove(m_log);
        QFile::remove(m_dir.filePath("session"));
        QFile::remove(m_dir.filePath("mw"));
        QFile::remove(m_dir.filePath("deny"));
    }

    void testParsers()
    {
        QCOMPARE(WaydroidManager::parseSessionState("Session:\tRUNNING\nContainer:\tRUNNING\n"), QString("RUNNING"));
        QCOMPARE(WaydroidManager::parseSessionState("Session:\tSTOPPED\nVendor type:\tHALIUM_16"), QString("STOPPED"));
        QCOMPARE(WaydroidManager::parseSessionState(""), QString("UNKNOWN"));
        const auto cfg = WaydroidManager::parseCfg("[waydroid]\na = 1\n[properties]\na = 2\n", "properties");
        QCOMPARE(cfg.value("a"), QString("2"));
        QVERIFY(WaydroidManager::validPackage("com.google.android.youtube"));
        QVERIFY(!WaydroidManager::validPackage("com.x;rm"));
        QVERIFY(!WaydroidManager::validPackage("../x"));
        QVERIFY(!WaydroidManager::validPackage("single"));
        qint64 size = 0;
        QCOMPARE(WaydroidManager::parseOtaDatetime("{\"response\":[{\"datetime\":5,\"size\":7}]}", &size), qint64(5));
        QCOMPARE(size, qint64(7));
        QCOMPARE(WaydroidManager::parseOtaDatetime("{}", nullptr), qint64(-1));
        QVERIFY(!WaydroidManager::parseBluetoothAllowed("off: the Bluetooth controller stays with Ubuntu"));
        QVERIFY(WaydroidManager::parseBluetoothAllowed("on: turning Bluetooth on in Android takes the controller"));
    }

    void testInitialState()
    {
        WaydroidManager m;
        QVERIFY(waitIdle(m));
        QVERIFY(m.installed());
        QCOMPARE(m.sessionState(), QString("STOPPED"));
        QVERIFY(m.multiWindow());        // base prop (0019 default)
        QVERIFY(!m.usbHost());           // cfg usb_host = False
        QVERIFY(m.location());           // missing key = on
        QVERIFY(m.sharedFolders());
        QVERIFY(!m.systemVersion().isEmpty());
    }

    void testSwitchToFullScreenRestartsIntoFullUi()
    {
        WaydroidManager m;
        QVERIFY(waitIdle(m));
        QFile::remove(m_log);
        m.setMultiWindow(false);
        QVERIFY(waitIdle(m, 60000));
        QCOMPARE(m.lastError(), QString());
        QVERIFY(!m.multiWindow());
        const QStringList c = calls();
        // Started (stopped before), prop set, stopped, started again in full UI.
        const int set = c.indexOf("waydroid prop set persist.waydroid.multi_windows false");
        QVERIFY2(set > 0, qPrintable(c.join(" | ")));
        QVERIFY(c.indexOf("waydroid session start") < set);
        QVERIFY(c.lastIndexOf("waydroid session stop") > set);
        QVERIFY(c.lastIndexOf("waydroid show-full-ui") > c.lastIndexOf("waydroid session stop"));
        QCOMPARE(m.sessionState(), QString("RUNNING"));
    }

    void testCfgSwitchGoesThroughTheHelperAndAsksForRestart()
    {
        WaydroidManager m;
        QVERIFY(waitIdle(m));
        m.setUsbHost(true);
        QVERIFY(waitIdle(m));
        QVERIFY(calls().contains("pkexec /usr/libexec/waydroid-manager-helper set-cfg usb_host True"));
        QVERIFY(m.restartPending());
        QFile::remove(m_log);
        m.restartAndroid();
        QVERIFY(waitIdle(m, 60000));
        const QStringList c = calls();
        QVERIFY2(c.contains("pkexec /usr/libexec/waydroid-manager-helper apply"), qPrintable(c.join(" | ")));
        QVERIFY(!m.restartPending());
    }

    void testNoChangeNoHelper()
    {
        WaydroidManager m;
        QVERIFY(waitIdle(m));
        QFile::remove(m_log);
        m.setLocation(true);  // already on
        QVERIFY(waitIdle(m));
        QVERIFY(calls().filter("pkexec").isEmpty());
    }

    void testDensityAndNavigationStartAndroidFirst()
    {
        WaydroidManager m;
        QVERIFY(waitIdle(m));
        QFile::remove(m_log);
        m.setNavigationMode("threebutton");
        m.setDensity(280);
        m.setDensity(0);
        QVERIFY(waitIdle(m, 60000));
        const QStringList c = calls();
        const int start = c.indexOf("waydroid session start");
        const int nav = c.indexOf("pkexec /usr/libexec/waydroid-manager-helper nav-mode threebutton");
        QVERIFY2(start >= 0 && nav > start, qPrintable(c.join(" | ")));
        QVERIFY(c.contains("pkexec /usr/libexec/waydroid-manager-helper density 280"));
        QVERIFY(c.contains("pkexec /usr/libexec/waydroid-manager-helper density reset"));
        QCOMPARE(m.navigationMode(), QString("threebutton"));
        QCOMPARE(m.density(), 0);
        m.setNavigationMode("twobutton");  // ignored
        QVERIFY(waitIdle(m));
        QVERIFY(calls().filter("twobutton").isEmpty());
    }

    void testRefusedHelperStopsTheQueue()
    {
        write("session", "RUNNING\n");
        WaydroidManager m;
        QVERIFY(waitIdle(m));
        write("deny", "1");
        QFile::remove(m_log);
        m.resetAndroid();  // stop, then the helper (refused)
        QVERIFY(waitIdle(m, 60000));
        QCOMPARE(m.lastError(), QString("not authorized"));
        QVERIFY(calls().contains("pkexec /usr/libexec/waydroid-manager-helper reset"));
        QVERIFY(m.lastMessage().isEmpty());
    }

    void testAppsAndClearData()
    {
        write("session", "RUNNING\n");
        WaydroidManager m;
        QVERIFY(waitIdle(m));
        m.loadApps();
        QVERIFY(waitIdle(m));
        QCOMPARE(m.apps().size(), 2);  // "../x" dropped
        QCOMPARE(m.apps().first().toMap().value("name").toString(), QString("Settings"));
        m.clearAppData("com.google.android.youtube");
        m.clearAppData("com.x;rm");    // refused before any call
        QVERIFY(waitIdle(m));
        QVERIFY(calls().contains("pkexec /usr/libexec/waydroid-manager-helper clear-app com.google.android.youtube"));
        QVERIFY(calls().filter("com.x;rm").isEmpty());
    }

    void testExportLogs()
    {
        WaydroidManager m;
        QVERIFY(waitIdle(m));
        m.exportLogs();
        QVERIFY(waitIdle(m));
        QCOMPARE(m.lastMessage(), QString("logs:/home/x/Documents/waydroid-log-1.tar.gz"));
    }

    void testUpdateCheck()
    {
        WaydroidManager m;
        QVERIFY(waitIdle(m));
        m.checkUpdate();
        QVERIFY(QTest::qWaitFor([&]() { return m.updateState() != "checking"; }, 10000));
        QCOMPARE(m.updateState(), QString("available"));   // system newer, vendor same
        QCOMPARE(m.updateSize(), qint64(1311734916));
    }
};

QTEST_GUILESS_MAIN(TstWaydroidManager)
#include "tst_waydroidmanager.moc"
