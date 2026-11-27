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

#ifndef KEEPASSXC_MODERNUI_ENTRYLISTPANEL_H
#define KEEPASSXC_MODERNUI_ENTRYLISTPANEL_H

#include <QPointer>
#include <QWidget>

class DatabaseWidget;
class EntryView;
class QLabel;
class QListView;
class QStackedWidget;
class QToolButton;

namespace ModernUI
{
    class EmptyState;
    class EntryListDelegate;
    class Theme;

    /**
     * Middle column: header, entry list, empty state and item count.
     *
     * The list shares the model AND the selection model of the (hidden)
     * Classic EntryView. Selection, search results, sorting, context menus,
     * copy shortcuts and every entry action therefore keep running through the
     * existing DatabaseWidget code paths. No secret is read here.
     */
    class EntryListPanel : public QWidget
    {
        Q_OBJECT

    public:
        EntryListPanel(DatabaseWidget* dbWidget, EntryView* entryView, QWidget* parent = nullptr);

        QListView* listView() const;
        void applyTheme(const Theme& theme);

    protected:
        bool eventFilter(QObject* watched, QEvent* event) override;

    private slots:
        void refreshHeader();
        void refreshContent();
        void updateSortMenu();

    private:
        void sortBy(int column, Qt::SortOrder order);

        QPointer<DatabaseWidget> m_dbWidget;
        QPointer<EntryView> m_entryView;
        QLabel* m_title;
        QLabel* m_count;
        QToolButton* m_sortButton;
        QStackedWidget* m_stack;
        QListView* m_list;
        EmptyState* m_emptyState;
        EntryListDelegate* m_delegate;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_ENTRYLISTPANEL_H
