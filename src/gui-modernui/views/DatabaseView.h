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

#ifndef KEEPASSXC_MODERNUI_DATABASEVIEW_H
#define KEEPASSXC_MODERNUI_DATABASEVIEW_H

#include <QList>
#include <QPointer>
#include <QWidget>

class DatabaseWidget;
class Entry;
class EntryView;
class Group;
class GroupView;
class QBoxLayout;
class QSplitter;
class QStackedWidget;
class TagView;

namespace ModernUI
{
    class CopyToast;
    class EntryDetailsPanel;
    class EntryEditorPanel;
    class EntryListPanel;
    class QuickDatabaseView;
    class Sidebar;

    /**
     * Modern UI three-column presentation of a database (sidebar | entries | details).
     *
     * Installed into DatabaseWidget's existing view page; the DatabaseWidget keeps
     * owning the database, lock lifecycle, models, actions and integrations.
     */
    class DatabaseView : public QWidget
    {
        Q_OBJECT

    public:
        /**
         * Single integration point, called from the DatabaseWidget constructor in Modern mode.
         * Hides the Classic splitter (whose EntryView stays alive as the source of model,
         * selection and sort state) and adds the Modern view to the same page layout.
         */
        static DatabaseView* install(DatabaseWidget* dbWidget,
                                     QBoxLayout* pageLayout,
                                     QWidget* classicView,
                                     GroupView* groupView,
                                     TagView* tagView,
                                     EntryView* entryView);

        void openEditor(Entry* entry);
        void openCreator(Group* parent);
        EntryEditorPanel* editor() const;
        // Qt Quick rendering of the columns ("modern-quick" mode), or nullptr when the Widgets columns are used
        QuickDatabaseView* quickView() const;

    protected:
        void changeEvent(QEvent* event) override;

    private:
        DatabaseView(DatabaseWidget* dbWidget, GroupView* groupView, TagView* tagView, EntryView* entryView);
        void applyTheme();
        void interceptClassicEditor();
        void showEditor(EntryEditorPanel* editor);
        void closeEditor(Entry* select);
        void onSelectionChanged();
        void openClassicEditor(Entry* entry);

        QPointer<QWidget> m_unlockWidget;
        QList<QPointer<QWidget>> m_secondaryPages;

        QSplitter* m_splitter;
        Sidebar* m_sidebar;
        EntryListPanel* m_entryList;
        EntryDetailsPanel* m_details;
        QStackedWidget* m_detailsStack;
        CopyToast* m_copyToast;
        QuickDatabaseView* m_quickView = nullptr;
        QPointer<EntryEditorPanel> m_editor;
        QPointer<DatabaseWidget> m_dbWidget;
        QPointer<EntryView> m_entryView;
        bool m_allowClassicEditor = false;
        // "Advanced" in the Qt Quick group editor: let the standard group editor open once
        bool m_allowClassicGroupEditor = false;
        bool interceptClassicGroupEditor();
        int m_appliedDark = -1; // appearance key: revision << 1 | dark
        bool m_applyingTheme = false;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_DATABASEVIEW_H
