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

#ifndef KEEPASSXC_MODERNUI_ENTRYDETAILSPANEL_H
#define KEEPASSXC_MODERNUI_ENTRYDETAILSPANEL_H

#include <QPointer>
#include <QTimer>
#include <QWidget>

class DatabaseWidget;
class Entry;
class QLabel;
class QScrollArea;
class QStackedWidget;
class QVBoxLayout;

namespace ModernUI
{
    class EmptyState;
    class TotpRing;
    class FieldRow;
    class Theme;

    /**
     * Right column: details of the selected entry.
     *
     * Security notes:
     *  - Holds only a QPointer to the Entry; values are read on demand.
     *  - Passwords, protected attributes and (per settings) usernames, notes
     *    and TOTP codes are masked until explicitly revealed.
     *  - All copy actions call existing DatabaseWidget slots, so clipboard
     *    expiration and minimize-on-copy behave exactly as in the Classic UI.
     *  - The content widget tree is destroyed whenever the selection changes
     *    or the database locks, so no revealed value outlives its context.
     */
    class EntryDetailsPanel : public QWidget
    {
        Q_OBJECT

    public:
        explicit EntryDetailsPanel(DatabaseWidget* dbWidget, QWidget* parent = nullptr);

        void applyTheme(const Theme& theme);

    private slots:
        void updateFromSelection();
        void clear();
        void scheduleRebuild();
        void rebuild();
        void updateTotp();

    private:
        void setEntry(Entry* entry);
        bool isCurrent() const;
        QWidget* buildContent(Entry* entry);
        void applyShortcutToolTips(QWidget* content);

        QPointer<DatabaseWidget> m_dbWidget;
        QPointer<Entry> m_entry;
        QStackedWidget* m_stack;
        EmptyState* m_emptyState;
        QScrollArea* m_scrollArea;
        QPointer<QWidget> m_content;
        QPointer<FieldRow> m_totpRow;
        QPointer<QLabel> m_totpRemaining;
        QPointer<TotpRing> m_totpRing;
        QTimer m_totpTimer;
        bool m_rebuildPending = false;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_ENTRYDETAILSPANEL_H
