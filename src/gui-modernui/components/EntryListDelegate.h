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

#ifndef KEEPASSXC_MODERNUI_ENTRYLISTDELEGATE_H
#define KEEPASSXC_MODERNUI_ENTRYLISTDELEGATE_H

#include <QStyledItemDelegate>

#include "gui-modernui/theme/Theme.h"

class EntryView;

namespace ModernUI
{
    /**
     * Two-line entry row: icon tile, title, secondary line (username, else URL).
     *
     * Reads only display data the existing EntryModel already exposes, so
     * GUI/HideUsernames and placeholder resolution behave as in the Classic UI.
     * Never requests passwords. Entries with the default icon get an initial
     * avatar. The hovered row shows quick-copy buttons that only *request* a
     * copy (copyRequested); the actual copy goes through DatabaseWidget.
     */
    class EntryListDelegate : public QStyledItemDelegate
    {
        Q_OBJECT

    public:
        EntryListDelegate(EntryView* entryView, QObject* parent = nullptr);

        enum class CopyField
        {
            Username,
            Password
        };

        void setTheme(const Theme& theme);
        void setCopyToolTips(const QString& username, const QString& password);

        void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
        QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;
        bool editorEvent(QEvent* event,
                         QAbstractItemModel* model,
                         const QStyleOptionViewItem& option,
                         const QModelIndex& index) override;
        bool helpEvent(QHelpEvent* event,
                       QAbstractItemView* view,
                       const QStyleOptionViewItem& option,
                       const QModelIndex& index) override;

    signals:
        void copyRequested(const QModelIndex& index, CopyField field);

    private:
        QRect copyButtonRect(const QRect& itemRect, CopyField field) const;
        bool hasUsername(const QModelIndex& index) const;

        EntryView* m_entryView;
        Theme m_theme;
        QIcon m_copyUsernameIcon;
        QIcon m_copyPasswordIcon;
        QString m_copyUsernameToolTip;
        QString m_copyPasswordToolTip;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_ENTRYLISTDELEGATE_H
