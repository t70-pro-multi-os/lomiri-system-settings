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

#include "developer-plugin.h"

#include <QGSettings>
#include <LomiriSystemSettings/ItemBase>

using namespace LomiriSystemSettings;

/* Developer options are in the list once they are turned on, as on
 * Android: by tapping the build number in System information seven times.
 * Turning them off in their page takes them away again. */
class DeveloperItem: public ItemBase
{
    Q_OBJECT

public:
    explicit DeveloperItem(const QVariantMap &staticData, QObject *parent = 0)
        : ItemBase(staticData, parent)
        , m_settings(new QGSettings("com.lomiri.lomiri-system-settings", QByteArray(), this))
    {
        update();
        connect(m_settings, &QGSettings::changed, this, [this](const QString &key) {
            if (key == QLatin1String("developerOptionsEnabled"))
                update();
        });
    }

private:
    void update()
    {
        setVisible(m_settings->get(QStringLiteral("developerOptionsEnabled")).toBool());
    }

    QGSettings *m_settings;
};

ItemBase *DeveloperPlugin::createItem(const QVariantMap &staticData, QObject *parent)
{
    return new DeveloperItem(staticData, parent);
}

#include "developer-plugin.moc"
