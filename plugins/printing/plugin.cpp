/*
 * Copyright (C) 2025 UBports Foundation
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
*/

#include "plugin.h"

#include <QtQml>
#include <QtQml/QQmlContext>
#include "printinghelper.h"

namespace {

PrintingHelper *s = nullptr;

QObject* printingHelper(QQmlEngine* engine, QJSEngine* /* scriptEngine */)
{
    if(!s) {
        s = new PrintingHelper(engine);
        QQmlEngine::setObjectOwnership(s, QQmlEngine::CppOwnership);
    }

    return s;
}

}

void BackendPlugin::registerTypes(const char *uri)
{
    Q_ASSERT(uri == QLatin1String("Lomiri.SystemSettings.Printing"));
    qmlRegisterSingletonType<PrintingHelper>(uri, 1, 0, "PrintingHelper", printingHelper);
}

void BackendPlugin::initializeEngine(QQmlEngine *engine, const char *uri)
{
    QQmlExtensionPlugin::initializeEngine(engine, uri);
}
