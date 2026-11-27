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

#ifndef KEEPASSXC_MODERNUI_QUICKDATABASEVIEW_H
#define KEEPASSXC_MODERNUI_QUICKDATABASEVIEW_H

#include <QWidget>

class DatabaseWidget;
class EntryView;
class GroupView;
class TagView;
class QQuickWidget;

namespace ModernUI
{
    class QuickBridge;
    class QuickTheme;

    /**
     * Qt Quick rendering of the Modern three-column view (sidebar | entries | details), hosted in a
     * QQuickWidget inside the Widgets DatabaseView. Used in the "modern-quick" interface mode.
     *
     * The QML scene only presents data and sends requests through QuickBridge; the DatabaseWidget keeps
     * owning the database, models, selection, actions and lock lifecycle. If the scene fails to load,
     * isReady() is false and DatabaseView keeps its Widgets columns.
     */
    class QuickDatabaseView : public QWidget
    {
        Q_OBJECT

    public:
        QuickDatabaseView(DatabaseWidget* dbWidget,
                          GroupView* groupView,
                          TagView* tagView,
                          EntryView* entryView,
                          QWidget* parent = nullptr);

        bool isReady() const;
        void applyTheme();

        QQuickWidget* quickWidget() const;
        QuickBridge* bridge() const;

    private:
        QQuickWidget* m_quick;
        QuickBridge* m_bridge;
        QuickTheme* m_theme;
        bool m_ready = false;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_QUICKDATABASEVIEW_H
