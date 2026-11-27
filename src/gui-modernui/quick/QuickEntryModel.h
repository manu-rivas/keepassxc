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

#include <QIdentityProxyModel>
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
     * non-secret metadata. The password column, notes and attribute values are never mapped.
     */
    class QuickEntryModel : public QIdentityProxyModel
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
        QVariant data(const QModelIndex& index, int role) const override;

        Entry* entryAt(int row) const;
        int rowOf(const Entry* entry) const;

    private:
        QString columnText(const QModelIndex& index, int column) const;
        void forwardDataChanged(const QModelIndex& topLeft, const QModelIndex& bottomRight);

        QPointer<EntryView> m_entryView;
        int m_imageKey;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_QUICKENTRYMODEL_H
