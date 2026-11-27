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

#ifndef KEEPASSXC_MODERNUI_QUICKIMAGEPROVIDER_H
#define KEEPASSXC_MODERNUI_QUICKIMAGEPROVIDER_H

#include <QPointer>
#include <QQuickImageProvider>

class DatabaseWidget;

namespace ModernUI
{
    /**
     * Images for the QML view ("image://modern/..."), rendered on the GUI thread:
     *   icon/<name>/<rrggbb>               Modern UI icon tinted to a color
     *   avatar/<view>/<entry uuid>/<rev>   entry avatar (title initial or custom icon; no secret fields)
     *   group/<view>/<group uuid>          the group's icon
     *
     * One provider serves the shared QML engine; <view> is the key a QuickDatabaseView registered for its
     * DatabaseWidget, so tabs of different databases never mix.
     */
    class QuickImageProvider : public QQuickImageProvider
    {
    public:
        QuickImageProvider();

        static int registerDatabase(DatabaseWidget* dbWidget);
        static void unregisterDatabase(int key);

        QPixmap requestPixmap(const QString& id, QSize* size, const QSize& requestedSize) override;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_QUICKIMAGEPROVIDER_H
