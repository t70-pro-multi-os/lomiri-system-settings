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

#ifndef LSS_NETWORK_TAILSCALEPARSE_H
#define LSS_NETWORK_TAILSCALEPARSE_H

#include <QByteArray>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

/* What the tailscale CLI prints, as QML values. Kept apart from the
 * process handling so that it can be tested against captured output. */
namespace TailscaleParse {

/* `tailscale status --json`:
 * {valid, state (BackendState), version, tailnet, magicDNSSuffix,
 *  magicDNSEnabled, health [text], authUrl, self (a peer), peers [peer]}.
 * A peer: {id, name (the computed name: the first label of its MagicDNS
 * name), hostName, dnsName, os, addresses, ipv4, ipv6, online, active,
 * lastSeen (ISO 8601, "" if never or now), keyExpiry ("" if none), created,
 * exitNodeOption, exitNode (in use), mine (same user as this device), user
 * (display name), loginName, tags, location {country, countryCode, city,
 * cityCode, priority} or {}, mullvad, taildrop (can receive files),
 * taildropStatus (ipnstate's code, -1 if not given), noFileSharingReason, connection ("direct", "relay" or ""), relay (DERP
 * region), curAddr, rxBytes, txBytes, primaryRoutes}, sorted by name. */
QVariantMap status(const QByteArray &json);

/* `tailscale debug prefs`: {valid, controlURL, wantRunning, loggedOut,
 * exitNodeID, exitNodeIP, autoExitNode, exitNodeAllowLANAccess, corpDNS,
 * routeAll, runSSH, runWebClient, shieldsUp, hostname, advertiseRoutes
 * (without the exit node routes), advertiseExitNode, autoUpdateCheck,
 * autoUpdateApply, operatorUser, loginName, displayName}. Keys are never
 * read. */
QVariantMap prefs(const QByteArray &json);

/* `tailscale switch --list --json`: [{id, nickname, tailnet, account,
 * selected}]. */
QVariantList profiles(const QByteArray &json);

/* `tailscale exit-node suggest`: the suggested node's name, without the
 * trailing dot; "" if none. */
QString suggestion(const QString &text);

/* `tailscale dns status --json`: {valid, tailscaleDNS, magicDNSEnabled,
 * magicDNSSuffix, selfDNSName, resolvers [addr], searchDomains,
 * splitDNS [{domain, resolvers}], systemNameservers, systemSearchDomains}. */
QVariantMap dnsStatus(const QByteArray &json);

/* `tailscale lock status --json`: {valid, enabled, publicKey, nodeKey,
 * nodeKeySigned, trusted}. */
QVariantMap lockStatus(const QByteArray &json);

/* One line of `tailscale ping`: {ok, host, address, direct, via, latency};
 * ok false for any other line. */
QVariantMap pingLine(const QString &line);

/* The page a login waits on ("To authenticate, visit: <url>"), "" until
 * tailscale has printed it. */
QString loginUrl(const QString &output);

}

#endif
