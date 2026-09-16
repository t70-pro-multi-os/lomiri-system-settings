/*
 * This file is part of system-settings
 *
 * Copyright (C) 2016 Canonical Ltd.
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

#include "launcher_impl.h"

#include <QGuiApplication>
#include <QScreen>

LauncherPanelPluginImpl::LauncherPanelPluginImpl(QObject *parent)
    : LauncherPanelPlugin(parent)
{
    connect(qApp, &QGuiApplication::screenAdded,
            this, [this]() { Q_EMIT screensChanged(screens()); });
    connect(qApp, &QGuiApplication::screenRemoved,
            this, [this]() { Q_EMIT screensChanged(screens()); });
}

QRect LauncherPanelPluginImpl::screenGeometry(const int &screen) const
{
    return QGuiApplication::screens().at(screen)->geometry();
}

int LauncherPanelPluginImpl::getCurrentScreenNumber() const
{
    return QGuiApplication::screens().indexOf(QGuiApplication::primaryScreen());
}

int LauncherPanelPluginImpl::screens() const
{
    return QGuiApplication::screens().count();
}
