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

#include <QIcon>

#include "core/Database.h"
#include "core/Entry.h"
#include "core/Group.h"
#include "core/Tools.h"
#include "gui-modernui/components/Components.h"
#include "gui-modernui/theme/Theme.h"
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
    } // namespace

    QuickImageProvider::QuickImageProvider(DatabaseWidget* dbWidget)
        : QQuickImageProvider(QQuickImageProvider::Pixmap)
        , m_dbWidget(dbWidget)
    {
    }

    QPixmap QuickImageProvider::requestPixmap(const QString& id, QSize* size, const QSize& requestedSize)
    {
        const auto parts = id.split(QLatin1Char('/'));
        const QSize target = sizeFor(requestedSize);
        QPixmap pixmap;

        if (parts.size() >= 3 && parts[0] == QLatin1String("icon")) {
            const QColor color(QLatin1Char('#') + parts[2]);
            pixmap = themedIcon(parts[1], color.isValid() ? color : QColor(Qt::black)).pixmap(target);
        } else if (parts.size() >= 2 && m_dbWidget && m_dbWidget->database()) {
            auto root = m_dbWidget->database()->rootGroup();
            const auto uuid = Tools::hexToUuid(parts[1]);
            if (parts[0] == QLatin1String("avatar") && root) {
                if (auto entry = root->findEntryByUuid(uuid)) {
                    pixmap = entryAvatarPixmap(entry,
                                               entry->resolveMultiplePlaceholders(entry->title()),
                                               target.width(),
                                               Theme::forPanel(ColorRole::List),
                                               1.0);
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
