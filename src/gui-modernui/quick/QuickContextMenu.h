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

#ifndef KEEPASSXC_MODERNUI_QUICKCONTEXTMENU_H
#define KEEPASSXC_MODERNUI_QUICKCONTEXTMENU_H

#include <QList>
#include <QObject>
#include <QPointer>
#include <QVariantList>

class QAction;
class QMenu;

namespace ModernUI
{
    /**
     * Mirror of an existing QMenu for a Qt Quick menu (presentation only).
     *
     * open() emits aboutToShow on the menu and its submenus, so MainWindow fills the dynamic submenus
     * (attributes, tags, Auto-Type) and takes its context-menu focus lock, then describes the visible actions:
     * [{id, text, shortcut, icon, enabled, checkable, checked, separator, items}]. trigger(id) triggers the
     * same QAction after the Qt Quick menu has closed; close() emits aboutToHide. Nothing is copied from the
     * actions except their text and state.
     */
    class QuickContextMenu : public QObject
    {
        Q_OBJECT

    public:
        explicit QuickContextMenu(QObject* parent = nullptr);

        QVariantList open(QMenu* menu);
        void trigger(int id);
        void close();
        bool isOpen() const;

        // MainWindow's entry context menu (an entry is selected) or its "new entry" menu (none selected)
        static QMenu* entryMenu(QObject* mainWindow, bool entrySelected);
        static QMenu* groupMenu(QObject* mainWindow);

    private:
        QVariantList describe(QMenu* menu);

        QPointer<QMenu> m_menu;
        QList<QPointer<QMenu>> m_shown;
        QList<QPointer<QAction>> m_actions;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_QUICKCONTEXTMENU_H
