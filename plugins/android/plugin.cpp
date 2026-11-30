/*
 * Copyright (C) 2026 lexia lim
 *
 * This program is free software: you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 3, as published
 * by the Free Software Foundation.
 */

#include "plugin.h"
#include "waydroidmanager.h"

#include <QtQml/QtQml>

void BackendPlugin::registerTypes(const char *uri)
{
    Q_ASSERT(uri == QLatin1String("Lomiri.SystemSettings.Android"));
    qmlRegisterType<WaydroidManager>(uri, 1, 0, "WaydroidManager");
}
