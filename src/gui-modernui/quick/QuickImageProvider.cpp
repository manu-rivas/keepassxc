/*
 *  Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 2 or (at your option)
 *  version 3 of the License.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "QuickImageProvider.h"

#include "QuickDisplayText.h"

#include <QHash>
#include <QIcon>
#include <QPointer>

#include "core/Database.h"
#include "core/Entry.h"
#include "core/Group.h"
#include "core/Metadata.h"
#include "core/Tools.h"
#include "gui-modernui/components/Components.h"
#include "gui-modernui/theme/Theme.h"
#include "gui/DatabaseIcons.h"
#include "gui/DatabaseWidget.h"
#include "gui/Icons.h"

namespace ModernUI
{
    namespace
    {
        constexpr int DefaultSize = 20;

        QSize sizeFor(const QSize& requested)
        {
            const int width = requested.width() > 0 ? requested.width() : DefaultSize;
            const int height = requested.height() > 0 ? requested.height() : width;
            return {width, height};
        }

        QHash<int, QPointer<DatabaseWidget>>& registry()
        {
            static QHash<int, QPointer<DatabaseWidget>> databases;
            return databases;
        }
    } // namespace

    QuickImageProvider::QuickImageProvider()
        : QQuickImageProvider(QQuickImageProvider::Pixmap)
    {
    }

    int QuickImageProvider::registerDatabase(DatabaseWidget* dbWidget)
    {
        static int nextKey = 0;
        registry().insert(++nextKey, dbWidget);
        return nextKey;
    }

    void QuickImageProvider::unregisterDatabase(int key)
    {
        registry().remove(key);
    }

    QPixmap QuickImageProvider::requestPixmap(const QString& id, QSize* size, const QSize& requestedSize)
    {
        const auto parts = id.split(QLatin1Char('/'));
        const QSize target = sizeFor(requestedSize);
        QPixmap pixmap;

        if (parts.size() == 2 && parts[0] == QLatin1String("dbicon")) {
            bool ok = false;
            const int number = parts[1].toInt(&ok);
            if (ok && number >= 0 && number < databaseIcons()->count()) {
                pixmap = databaseIcons()
                             ->icon(number, IconSize::Large)
                             .scaled(target, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            }
        } else if (parts.size() == 1 && parts[0] == QLatin1String("appicon")) {
            // The application's own logo, as the standard welcome page shows it
            pixmap = icons()->applicationIcon().pixmap(target);
        } else if (parts.size() >= 3 && parts[0] == QLatin1String("icon")) {
            const QColor color(QLatin1Char('#') + parts[2]);
            pixmap = themedIcon(parts[1], color.isValid() ? color : QColor(Qt::black)).pixmap(target);
        } else if (parts.size() >= 3) {
            auto dbWidget = registry().value(parts[1].toInt());
            auto root = dbWidget && dbWidget->database() ? dbWidget->database()->rootGroup() : nullptr;
            const auto uuid = Tools::hexToUuid(parts[2]);
            if (parts[0] == QLatin1String("avatar") && root) {
                if (auto entry = root->findEntryByUuid(uuid)) {
                    // The avatar draws the title's initial: not the first character of a secret
                    pixmap = entryAvatarPixmap(entry,
                                               DisplayText::resolve(entry, entry->title()),
                                               target.width(),
                                               Theme::forPanel(ColorRole::List),
                                               1.0);
                }
            } else if (parts[0] == QLatin1String("customicon") && dbWidget && dbWidget->database()) {
                if (dbWidget->database()->metadata()->hasCustomIcon(uuid)) {
                    pixmap = Icons::customIconPixmap(dbWidget->database().data(), uuid, IconSize::Large)
                                 .scaled(target, Qt::KeepAspectRatio, Qt::SmoothTransformation);
                }
            } else if (parts[0] == QLatin1String("group") && root) {
                if (auto group = root->findGroupByUuid(uuid)) {
                    pixmap = Icons::groupIconPixmap(group, IconSize::Large)
                                 .scaled(target, Qt::KeepAspectRatio, Qt::SmoothTransformation);
                }
            }
        }

        if (pixmap.isNull()) {
            pixmap = QPixmap(target);
            pixmap.fill(Qt::transparent);
        }
        if (size) {
            *size = pixmap.size();
        }
        return pixmap;
    }
} // namespace ModernUI
