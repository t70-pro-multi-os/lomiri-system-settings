/*
 * Copyright (C) 2026 lexia lim
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * Times, sizes and system names for the Tailscale and WireGuard pages, as
 * the Tailscale and WireGuard apps word them. Not a library: i18n comes
 * from the page that imports it.
 */

// "5 minutes ago" for an ISO 8601 time or seconds since the epoch; "" for none.
function ago(time) {
    var then = typeof time === "number" ? time * 1000 : Date.parse(time);
    if (!then || isNaN(then))
        return "";
    var s = Math.max(0, Math.floor((Date.now() - then) / 1000));
    if (s < 60)
        return i18n.tr("%1 second ago", "%1 seconds ago", s).arg(s);
    var m = Math.floor(s / 60);
    if (m < 60)
        return i18n.tr("%1 minute ago", "%1 minutes ago", m).arg(m);
    var h = Math.floor(m / 60);
    if (h < 48)
        return i18n.tr("%1 hour ago", "%1 hours ago", h).arg(h);
    var d = Math.floor(h / 24);
    if (d < 60)
        return i18n.tr("%1 day ago", "%1 days ago", d).arg(d);
    var mo = Math.floor(d / 30);
    return i18n.tr("%1 month ago", "%1 months ago", mo).arg(mo);
}

// "in 5 days" (or "expired") for an ISO 8601 time; "" for none.
function until(time) {
    var then = Date.parse(time);
    if (!then || isNaN(then))
        return "";
    var s = Math.floor((then - Date.now()) / 1000);
    if (s <= 0)
        return i18n.tr("Expired");
    var m = Math.floor(s / 60);
    if (m < 1)
        return i18n.tr("in under a minute");
    if (m < 60)
        return i18n.tr("in %1 minute", "in %1 minutes", m).arg(m);
    var h = Math.floor(m / 60);
    if (h < 48)
        return i18n.tr("in %1 hour", "in %1 hours", h).arg(h);
    var d = Math.floor(h / 24);
    if (d < 60)
        return i18n.tr("in %1 day", "in %1 days", d).arg(d);
    var mo = Math.floor(d / 30);
    if (mo < 24)
        return i18n.tr("in %1 month", "in %1 months", mo).arg(mo);
    var y = Math.floor(mo / 12);
    return i18n.tr("in %1 year", "in %1 years", y).arg(y);
}

// The local date and time of an ISO 8601 time.
function date(time) {
    var then = Date.parse(time);
    return !then || isNaN(then) ? "" : new Date(then).toLocaleString(Qt.locale(), Locale.ShortFormat);
}

// "1.25 MiB" as the WireGuard app counts.
function bytes(n) {
    n = Number(n) || 0;
    if (n < 1024)
        return i18n.tr("%1 B").arg(n);
    if (n < 1024 * 1024)
        return i18n.tr("%1 KiB").arg((n / 1024).toFixed(2));
    if (n < 1024 * 1024 * 1024)
        return i18n.tr("%1 MiB").arg((n / 1024 / 1024).toFixed(2));
    if (n < 1024 * 1024 * 1024 * 1024)
        return i18n.tr("%1 GiB").arg((n / 1024 / 1024 / 1024).toFixed(2));
    return i18n.tr("%1 TiB").arg((n / 1024 / 1024 / 1024 / 1024).toFixed(2));
}

// tailscaled's runtime.GOOS and the app platforms, as people say them.
function osName(os) {
    switch (os) {
    case "linux": return "Linux";
    case "windows": return "Windows";
    case "macOS": case "darwin": return "macOS";
    case "iOS": return "iOS";
    case "android": return "Android";
    case "freebsd": return "FreeBSD";
    case "openbsd": return "OpenBSD";
    case "js": return i18n.tr("Web browser");
    case "tvOS": return "tvOS";
    default: return os || "";
    }
}

// A peer's status line: online, or when it was last seen.
function presence(peer) {
    if (peer.online)
        return i18n.tr("Online");
    var seen = ago(peer.lastSeen);
    return seen !== "" ? i18n.tr("Last seen %1").arg(seen) : i18n.tr("Offline");
}
