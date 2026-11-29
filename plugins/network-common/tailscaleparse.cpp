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

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStringList>

#include <algorithm>

namespace {

QJsonObject object(const QByteArray &json, bool *valid)
{
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &error);
    *valid = error.error == QJsonParseError::NoError && doc.isObject();
    return doc.object();
}

QStringList strings(const QJsonValue &value)
{
    QStringList list;
    for (const QJsonValue &v : value.toArray())
        list << v.toString();
    return list;
}

// Go's zero time.Time is "0001-01-01T00:00:00Z": no time.
QString time(const QJsonValue &value)
{
    const QString text = value.toString();
    return text.startsWith(QLatin1String("0001-")) ? QString() : text;
}

QString withoutDot(QString name)
{
    if (name.endsWith(QLatin1Char('.')))
        name.chop(1);
    return name;
}

// Names in the order people expect: case-insensitive, numbers by value
// ("device2" before "device10"), whatever the locale (QCollator's numeric
// mode does nothing in the C locale).
bool naturalLess(const QString &a, const QString &b)
{
    int i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
        if (a.at(i).isDigit() && b.at(j).isDigit()) {
            int ie = i, je = j;
            while (ie < a.size() && a.at(ie).isDigit())
                ie++;
            while (je < b.size() && b.at(je).isDigit())
                je++;
            const QString na = a.mid(i, ie - i), nb = b.mid(j, je - j);
            const QString ta = na.mid(qMax(0, int(na.indexOf(QRegularExpression(QStringLiteral("[1-9]")))))),
                          tb = nb.mid(qMax(0, int(nb.indexOf(QRegularExpression(QStringLiteral("[1-9]"))))));
            if (ta.size() != tb.size())
                return ta.size() < tb.size();
            if (ta != tb)
                return ta < tb;
            i = ie;
            j = je;
            continue;
        }
        const int c = QString::compare(a.mid(i, 1), b.mid(j, 1), Qt::CaseInsensitive);
        if (c != 0)
            return QString::localeAwareCompare(a.at(i).toLower(), b.at(j).toLower()) < 0;
        i++;
        j++;
    }
    return a.size() - i < b.size() - j;
}

bool isExitRoute(const QString &route)
{
    return route == QLatin1String("0.0.0.0/0") || route == QLatin1String("::/0");
}

QVariantMap peer(const QJsonObject &p, const QJsonObject &users, double selfUser)
{
    QVariantMap m;
    const QString dnsName = withoutDot(p.value(QStringLiteral("DNSName")).toString());
    const QString hostName = p.value(QStringLiteral("HostName")).toString();
    m[QStringLiteral("id")] = p.value(QStringLiteral("ID")).toString();
    m[QStringLiteral("hostName")] = hostName;
    m[QStringLiteral("dnsName")] = dnsName;
    m[QStringLiteral("name")] = dnsName.isEmpty() ? hostName : dnsName.section(QLatin1Char('.'), 0, 0);
    m[QStringLiteral("os")] = p.value(QStringLiteral("OS")).toString();
    const QStringList addresses = strings(p.value(QStringLiteral("TailscaleIPs")));
    m[QStringLiteral("addresses")] = addresses;
    QString v4, v6;
    for (const QString &a : addresses) {
        if (a.contains(QLatin1Char(':'))) {
            if (v6.isEmpty())
                v6 = a;
        } else if (v4.isEmpty()) {
            v4 = a;
        }
    }
    m[QStringLiteral("ipv4")] = v4;
    m[QStringLiteral("ipv6")] = v6;
    m[QStringLiteral("online")] = p.value(QStringLiteral("Online")).toBool();
    m[QStringLiteral("active")] = p.value(QStringLiteral("Active")).toBool();
    m[QStringLiteral("lastSeen")] = time(p.value(QStringLiteral("LastSeen")));
    m[QStringLiteral("keyExpiry")] = time(p.value(QStringLiteral("KeyExpiry")));
    m[QStringLiteral("created")] = time(p.value(QStringLiteral("Created")));
    m[QStringLiteral("exitNodeOption")] = p.value(QStringLiteral("ExitNodeOption")).toBool();
    m[QStringLiteral("exitNode")] = p.value(QStringLiteral("ExitNode")).toBool();
    const double user = p.value(QStringLiteral("UserID")).toDouble();
    m[QStringLiteral("mine")] = user == selfUser;
    const QJsonObject u = users.value(QString::number(qint64(user))).toObject();
    const QString display = u.value(QStringLiteral("DisplayName")).toString();
    const QString login = u.value(QStringLiteral("LoginName")).toString();
    m[QStringLiteral("user")] = display.isEmpty() ? login : display;
    m[QStringLiteral("loginName")] = login;
    m[QStringLiteral("tags")] = strings(p.value(QStringLiteral("Tags")));
    QVariantMap location;
    const QJsonObject loc = p.value(QStringLiteral("Location")).toObject();
    if (!loc.isEmpty()) {
        location[QStringLiteral("country")] = loc.value(QStringLiteral("Country")).toString();
        location[QStringLiteral("countryCode")] = loc.value(QStringLiteral("CountryCode")).toString();
        location[QStringLiteral("city")] = loc.value(QStringLiteral("City")).toString();
        location[QStringLiteral("cityCode")] = loc.value(QStringLiteral("CityCode")).toString();
        location[QStringLiteral("priority")] = loc.value(QStringLiteral("Priority")).toInt();
    }
    m[QStringLiteral("location")] = location;
    // Mullvad's exit nodes are the ones with a location, as in the apps.
    m[QStringLiteral("mullvad")] = !location.isEmpty() && p.value(QStringLiteral("ExitNodeOption")).toBool();
    // ipnstate's TaildropTargetStatus: 1 available; 4 missing capability,
    // 5 offline, 7 unsupported OS, 8 no peer API, 9 another user's device.
    // Older daemons leave it out; then an online device of the same user.
    const QString noSharing = p.value(QStringLiteral("NoFileSharingReason")).toString();
    const int target = p.value(QStringLiteral("TaildropTarget")).toInt(-1);
    const bool online = p.value(QStringLiteral("Online")).toBool();
    m[QStringLiteral("taildrop")] = noSharing.isEmpty() && (target == 1 || (target < 0 && user == selfUser && online));
    m[QStringLiteral("taildropStatus")] = target;
    m[QStringLiteral("noFileSharingReason")] = noSharing;
    const QString curAddr = p.value(QStringLiteral("CurAddr")).toString();
    const QString relay = p.value(QStringLiteral("Relay")).toString();
    const QString peerRelay = p.value(QStringLiteral("PeerRelay")).toString();
    m[QStringLiteral("curAddr")] = curAddr;
    m[QStringLiteral("relay")] = relay;
    m[QStringLiteral("connection")] = !curAddr.isEmpty() ? QStringLiteral("direct")
                                    : !peerRelay.isEmpty() || (!relay.isEmpty() && p.value(QStringLiteral("Active")).toBool())
                                          ? QStringLiteral("relay") : QString();
    m[QStringLiteral("rxBytes")] = p.value(QStringLiteral("RxBytes")).toDouble();
    m[QStringLiteral("txBytes")] = p.value(QStringLiteral("TxBytes")).toDouble();
    m[QStringLiteral("primaryRoutes")] = strings(p.value(QStringLiteral("PrimaryRoutes")));
    return m;
}

} // namespace

namespace TailscaleParse {

QVariantMap status(const QByteArray &json)
{
    bool valid = false;
    const QJsonObject s = object(json, &valid);
    QVariantMap m;
    m[QStringLiteral("valid")] = valid;
    m[QStringLiteral("state")] = s.value(QStringLiteral("BackendState")).toString();
    m[QStringLiteral("version")] = s.value(QStringLiteral("Version")).toString().section(QLatin1Char('-'), 0, 0);
    m[QStringLiteral("authUrl")] = s.value(QStringLiteral("AuthURL")).toString();
    const QJsonObject tailnet = s.value(QStringLiteral("CurrentTailnet")).toObject();
    m[QStringLiteral("tailnet")] = tailnet.value(QStringLiteral("Name")).toString();
    m[QStringLiteral("magicDNSSuffix")] = tailnet.value(QStringLiteral("MagicDNSSuffix")).toString();
    m[QStringLiteral("magicDNSEnabled")] = tailnet.value(QStringLiteral("MagicDNSEnabled")).toBool();
    QStringList health;
    for (const QString &h : strings(s.value(QStringLiteral("Health"))))
        health << h.trimmed();
    m[QStringLiteral("health")] = health;
    const QJsonObject users = s.value(QStringLiteral("User")).toObject();
    const QJsonObject self = s.value(QStringLiteral("Self")).toObject();
    const double selfUser = self.value(QStringLiteral("UserID")).toDouble();
    m[QStringLiteral("self")] = self.isEmpty() ? QVariantMap() : peer(self, users, selfUser);
    QList<QVariantMap> list;
    const QJsonObject peers = s.value(QStringLiteral("Peer")).toObject();
    for (auto it = peers.constBegin(); it != peers.constEnd(); ++it)
        list << peer(it.value().toObject(), users, selfUser);
    std::stable_sort(list.begin(), list.end(), [](const QVariantMap &a, const QVariantMap &b) {
        return naturalLess(a.value(QStringLiteral("name")).toString(), b.value(QStringLiteral("name")).toString());
    });
    QVariantList out;
    for (const QVariantMap &p : list)
        out << p;
    m[QStringLiteral("peers")] = out;
    return m;
}

QVariantMap prefs(const QByteArray &json)
{
    bool valid = false;
    const QJsonObject p = object(json, &valid);
    QVariantMap m;
    m[QStringLiteral("valid")] = valid;
    m[QStringLiteral("controlURL")] = p.value(QStringLiteral("ControlURL")).toString();
    m[QStringLiteral("wantRunning")] = p.value(QStringLiteral("WantRunning")).toBool();
    m[QStringLiteral("loggedOut")] = p.value(QStringLiteral("LoggedOut")).toBool();
    m[QStringLiteral("exitNodeID")] = p.value(QStringLiteral("ExitNodeID")).toString();
    m[QStringLiteral("exitNodeIP")] = p.value(QStringLiteral("ExitNodeIP")).toString();
    m[QStringLiteral("autoExitNode")] = p.value(QStringLiteral("AutoExitNode")).toString();
    m[QStringLiteral("exitNodeAllowLANAccess")] = p.value(QStringLiteral("ExitNodeAllowLANAccess")).toBool();
    m[QStringLiteral("corpDNS")] = p.value(QStringLiteral("CorpDNS")).toBool();
    m[QStringLiteral("routeAll")] = p.value(QStringLiteral("RouteAll")).toBool();
    m[QStringLiteral("runSSH")] = p.value(QStringLiteral("RunSSH")).toBool();
    m[QStringLiteral("runWebClient")] = p.value(QStringLiteral("RunWebClient")).toBool();
    m[QStringLiteral("shieldsUp")] = p.value(QStringLiteral("ShieldsUp")).toBool();
    m[QStringLiteral("hostname")] = p.value(QStringLiteral("Hostname")).toString();
    QStringList routes;
    bool exit4 = false, exit6 = false;
    for (const QString &r : strings(p.value(QStringLiteral("AdvertiseRoutes")))) {
        exit4 |= r == QLatin1String("0.0.0.0/0");
        exit6 |= r == QLatin1String("::/0");
        if (!isExitRoute(r))
            routes << r;
    }
    m[QStringLiteral("advertiseRoutes")] = routes;
    m[QStringLiteral("advertiseExitNode")] = exit4 && exit6;
    const QJsonObject update = p.value(QStringLiteral("AutoUpdate")).toObject();
    m[QStringLiteral("autoUpdateCheck")] = update.value(QStringLiteral("Check")).toBool();
    m[QStringLiteral("autoUpdateApply")] = update.value(QStringLiteral("Apply")).toBool();
    m[QStringLiteral("operatorUser")] = p.value(QStringLiteral("OperatorUser")).toString();
    const QJsonObject profile = p.value(QStringLiteral("Config")).toObject().value(QStringLiteral("UserProfile")).toObject();
    m[QStringLiteral("loginName")] = profile.value(QStringLiteral("LoginName")).toString();
    m[QStringLiteral("displayName")] = profile.value(QStringLiteral("DisplayName")).toString();
    return m;
}

QVariantList profiles(const QByteArray &json)
{
    QVariantList out;
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    for (const QJsonValue &v : doc.array()) {
        const QJsonObject o = v.toObject();
        QVariantMap m;
        m[QStringLiteral("id")] = o.value(QStringLiteral("id")).toString();
        m[QStringLiteral("nickname")] = o.value(QStringLiteral("nickname")).toString();
        m[QStringLiteral("tailnet")] = o.value(QStringLiteral("tailnet")).toString();
        m[QStringLiteral("account")] = o.value(QStringLiteral("account")).toString();
        m[QStringLiteral("selected")] = o.value(QStringLiteral("selected")).toBool();
        out << m;
    }
    return out;
}

QString suggestion(const QString &text)
{
    static const QRegularExpression re(QStringLiteral("Suggested exit node: (\\S+)"));
    const QRegularExpressionMatch match = re.match(text);
    if (!match.hasMatch())
        return QString();
    QString name = match.captured(1);
    while (name.endsWith(QLatin1Char('.')))
        name.chop(1);
    return name;
}

QVariantMap dnsStatus(const QByteArray &json)
{
    bool valid = false;
    const QJsonObject d = object(json, &valid);
    QVariantMap m;
    m[QStringLiteral("valid")] = valid;
    m[QStringLiteral("tailscaleDNS")] = d.value(QStringLiteral("TailscaleDNS")).toBool();
    const QJsonObject tailnet = d.value(QStringLiteral("CurrentTailnet")).toObject();
    m[QStringLiteral("magicDNSEnabled")] = tailnet.value(QStringLiteral("MagicDNSEnabled")).toBool();
    m[QStringLiteral("magicDNSSuffix")] = tailnet.value(QStringLiteral("MagicDNSSuffix")).toString();
    m[QStringLiteral("selfDNSName")] = withoutDot(tailnet.value(QStringLiteral("SelfDNSName")).toString());
    QStringList resolvers;
    for (const QJsonValue &r : d.value(QStringLiteral("Resolvers")).toArray())
        resolvers << r.toObject().value(QStringLiteral("Addr")).toString();
    m[QStringLiteral("resolvers")] = resolvers;
    m[QStringLiteral("searchDomains")] = strings(d.value(QStringLiteral("SearchDomains")));
    QVariantList split;
    const QJsonObject routes = d.value(QStringLiteral("SplitDNSRoutes")).toObject();
    for (auto it = routes.constBegin(); it != routes.constEnd(); ++it) {
        QStringList addrs;
        for (const QJsonValue &r : it.value().toArray())
            addrs << (r.isObject() ? r.toObject().value(QStringLiteral("Addr")).toString() : r.toString());
        split << QVariantMap{{QStringLiteral("domain"), it.key()}, {QStringLiteral("resolvers"), addrs}};
    }
    m[QStringLiteral("splitDNS")] = split;
    const QJsonObject system = d.value(QStringLiteral("SystemDNS")).toObject();
    m[QStringLiteral("systemNameservers")] = strings(system.value(QStringLiteral("Nameservers")));
    m[QStringLiteral("systemSearchDomains")] = strings(system.value(QStringLiteral("SearchDomains")));
    return m;
}

QVariantMap lockStatus(const QByteArray &json)
{
    bool valid = false;
    const QJsonObject l = object(json, &valid);
    QVariantMap m;
    m[QStringLiteral("valid")] = valid;
    m[QStringLiteral("enabled")] = l.value(QStringLiteral("Enabled")).toBool();
    const QString publicKey = l.value(QStringLiteral("PublicKey")).toString();
    m[QStringLiteral("publicKey")] = publicKey;
    m[QStringLiteral("nodeKey")] = l.value(QStringLiteral("NodeKey")).toString();
    m[QStringLiteral("nodeKeySigned")] = l.value(QStringLiteral("NodeKeySigned")).toBool();
    bool trusted = false;
    for (const QJsonValue &k : l.value(QStringLiteral("TrustedKeys")).toArray())
        trusted |= k.toObject().value(QStringLiteral("Key")).toString() == publicKey;
    m[QStringLiteral("trusted")] = trusted;
    return m;
}

QVariantMap pingLine(const QString &line)
{
    // "pong from <name> (<ip>[, <port>]) via <endpoint | DERP(xxx) | peer-relay(x)> in <latency>"
    static const QRegularExpression re(QStringLiteral("^pong from (\\S+) \\(([^,)]+)[^)]*\\) via (.+) in (\\S+)$"));
    const QRegularExpressionMatch match = re.match(line.trimmed());
    QVariantMap m;
    m[QStringLiteral("ok")] = match.hasMatch();
    if (!match.hasMatch())
        return m;
    const QString via = match.captured(3);
    m[QStringLiteral("host")] = match.captured(1);
    m[QStringLiteral("address")] = match.captured(2);
    m[QStringLiteral("direct")] = !via.startsWith(QLatin1String("DERP(")) && !via.startsWith(QLatin1String("peer-relay("));
    QString region = via;
    static const QRegularExpression inner(QStringLiteral("^\\w[\\w-]*\\((.*)\\)$"));
    const QRegularExpressionMatch im = inner.match(via);
    if (im.hasMatch())
        region = im.captured(1);
    m[QStringLiteral("via")] = region;
    m[QStringLiteral("latency")] = match.captured(4);
    return m;
}

QString loginUrl(const QString &output)
{
    const int visit = output.indexOf(QLatin1String("visit"), 0, Qt::CaseInsensitive);
    if (visit < 0)
        return QString();
    static const QRegularExpression url(QStringLiteral("https?://\\S+"));
    const QRegularExpressionMatch match = url.match(output, visit);
    return match.hasMatch() ? match.captured(0) : QString();
}

}
