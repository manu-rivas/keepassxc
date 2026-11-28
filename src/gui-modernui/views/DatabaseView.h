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
class EntryView;
class GroupView;
class QBoxLayout;
class TagView;

namespace ModernUI
{
    class QuickDatabaseView;

    /**
     * Modern UI presentation of a database: hosts the Qt Quick view (sidebar | entries | details).
     *
     * Installed into DatabaseWidget's existing view page; the DatabaseWidget keeps owning the database, lock
     * lifecycle, models, actions and integrations. The standard pages that remain reachable (unlock screen,
     * "More options" of the editors) get the Modern style sheet.
     */
    class DatabaseView : public QWidget
    {
        Q_OBJECT

    public:
        /**
         * Single integration point, called from the DatabaseWidget constructor in Modern mode.
         * Hides the Classic splitter (whose views stay alive as the source of models, selection and sort
         * state) and adds the Modern view to the same page layout. When the Qt Quick scene cannot be loaded
         * nothing is changed and the Classic view stays (returns nullptr).
         */
        static DatabaseView* install(DatabaseWidget* dbWidget,
                                     QBoxLayout* pageLayout,
                                     QWidget* classicView,
                                     GroupView* groupView,
                                     TagView* tagView,
                                     EntryView* entryView);

        QuickDatabaseView* quickView() const;

        // The Qt Quick entry or group editor of dbWidget is open / has unsaved changes. DatabaseWidget asks
        // these where it asks its own edit widgets (lock confirmation, reload), so the Qt Quick editors get
        // the same protection against silently losing edits.
        static bool isEditing(const DatabaseWidget* dbWidget);
        static bool isEditModified(const DatabaseWidget* dbWidget);

    protected:
        void changeEvent(QEvent* event) override;

    private:
        DatabaseView(DatabaseWidget* dbWidget, QuickDatabaseView* quickView, EntryView* entryView);
        void applyTheme();
        void interceptClassicEditor();
        bool interceptClassicGroupEditor();

        QPointer<QWidget> m_unlockWidget;
        QList<QPointer<QWidget>> m_secondaryPages;

        QuickDatabaseView* m_quickView;
        QPointer<DatabaseWidget> m_dbWidget;
        QPointer<EntryView> m_entryView;
        // "More options" in the Qt Quick editors: let the standard editor open once
        bool m_allowClassicEditor = false;
        bool m_allowClassicGroupEditor = false;
        int m_appliedDark = -1; // appearance key: revision << 1 | dark
        bool m_applyingTheme = false;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_DATABASEVIEW_H
