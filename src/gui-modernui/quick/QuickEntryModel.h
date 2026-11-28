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

#ifndef KEEPASSXC_MODERNUI_QUICKENTRYMODEL_H
#define KEEPASSXC_MODERNUI_QUICKENTRYMODEL_H

#include <QAbstractListModel>
#include <QPointer>

class Entry;
class EntryView;

namespace ModernUI
{
    /**
     * Row/role view of the existing entry list model for QML ListView.
     *
     * Source: the (hidden) Classic EntryView's model, so sorting, filtering, search and the current group are
     * exactly the Classic ones. Each row exposes display data of the title, username and URL columns plus
     * non-secret metadata, through the roles below and nothing else.
     *
     * This is a list model of its own, not a proxy: QML gets one column and these roles only. The Classic
     * model (with its password and notes columns) is not reachable from it: there is no sourceModel property,
     * and data() answers no other role or column.
     */
    class QuickEntryModel : public QAbstractListModel
    {
        Q_OBJECT

    public:
        enum Role
        {
            TitleRole = Qt::UserRole + 100,
            UsernameRole,
            UrlRole,
            SecondaryRole, // username, else URL (list subtitle)
            AvatarRole, // image provider id of the avatar ("avatar/<view>/<uuid>/<revision>")
            ExpiredRole,
            HasTotpRole,
            HasAttachmentsRole,
            TextColorRole, // entry text color ("" = theme color), as the Classic entry table shows it
            BackgroundColorRole // entry background color ("" = none)
        };

        QuickEntryModel(EntryView* entryView, int imageKey, QObject* parent = nullptr);

        QHash<int, QByteArray> roleNames() const override;
        int rowCount(const QModelIndex& parent = {}) const override;
        QVariant data(const QModelIndex& index, int role) const override;

        Entry* entryAt(int row) const;
        int rowOf(const Entry* entry) const;
        // Refreshes the row of an entry whose change the Classic model does not announce (see .cpp)
        void refreshEntry(const Entry* entry);

    private:
        QString columnText(const QModelIndex& index, int column) const;
        void forwardDataChanged(const QModelIndex& topLeft, const QModelIndex& bottomRight);

        QPointer<EntryView> m_entryView;
        QPointer<QAbstractItemModel> m_source;
        // State between the two halves of a layout change or a move of the Classic model
        QModelIndexList m_layoutIndexes;
        QList<QPersistentModelIndex> m_layoutSources;
        bool m_moving = false;
        // The entries row by row, taken when the Classic model announces a reset (see the constructor)
        QList<const Entry*> m_rowsBeforeReset;
        QList<const Entry*> rowEntries() const;
        int m_imageKey;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_QUICKENTRYMODEL_H
