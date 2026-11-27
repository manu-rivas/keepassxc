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

#ifndef KEEPASSXC_MODERNUI_SIDEBAR_H
#define KEEPASSXC_MODERNUI_SIDEBAR_H

#include <QPointer>
#include <QWidget>

class DatabaseWidget;
class GroupView;
class QLabel;
class QPushButton;
class TagView;

namespace ModernUI
{
    class SidebarItemDelegate;
    class Theme;

    /**
     * Left column: database header, navigation, groups and tags.
     *
     * Hosts the existing GroupView and TagView instances (reparented, not
     * duplicated) so group semantics, drag and drop, context menus and saved
     * searches are unchanged. Navigation items only call existing
     * DatabaseWidget / MainWindow slots.
     */
    class Sidebar : public QWidget
    {
        Q_OBJECT

    public:
        Sidebar(DatabaseWidget* dbWidget, GroupView* groupView, TagView* tagView, QWidget* parent = nullptr);

        void applyTheme(const Theme& theme);

    private slots:
        void refresh();
        void showAllEntries();
        void hideRedundantSearches();

    private:
        QPointer<DatabaseWidget> m_dbWidget;
        QPointer<GroupView> m_groupView;
        QPointer<TagView> m_tagView;
        QLabel* m_databaseName;
        SidebarItemDelegate* m_groupDelegate = nullptr;
        SidebarItemDelegate* m_tagDelegate = nullptr;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_SIDEBAR_H
