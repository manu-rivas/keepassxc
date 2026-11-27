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

#include "QuickEntryModel.h"

#include "core/Entry.h"
#include "core/EntryAttachments.h"
#include "gui/entry/EntryModel.h"
#include "gui/entry/EntryView.h"

namespace ModernUI
{
    QuickEntryModel::QuickEntryModel(EntryView* entryView, int imageKey, QObject* parent)
        : QIdentityProxyModel(parent)
        , m_entryView(entryView)
        , m_imageKey(imageKey)
    {
        setSourceModel(entryView->model());
        // Rows are delegates bound to column 0; changes in any column refresh the whole row.
        connect(entryView->model(), &QAbstractItemModel::dataChanged, this, &QuickEntryModel::forwardDataChanged);
    }

    QHash<int, QByteArray> QuickEntryModel::roleNames() const
    {
        return {
            {TitleRole, "title"},
            {UsernameRole, "username"},
            {UrlRole, "url"},
            {SecondaryRole, "secondary"},
            {AvatarRole, "avatar"},
            {ExpiredRole, "expired"},
            {HasTotpRole, "hasTotp"},
            {HasAttachmentsRole, "hasAttachments"},
            {TextColorRole, "textColor"},
            {BackgroundColorRole, "backgroundColor"},
        };
    }

    QString QuickEntryModel::columnText(const QModelIndex& index, int column) const
    {
        // EntryModel resolves references and honors "hide usernames"; reuse its display text.
        return sourceModel()->index(index.row(), column).data(Qt::DisplayRole).toString();
    }

    QVariant QuickEntryModel::data(const QModelIndex& index, int role) const
    {
        if (!index.isValid() || role < TitleRole) {
            return QIdentityProxyModel::data(index, role);
        }
        switch (role) {
        case TitleRole:
            return columnText(index, EntryModel::Title);
        case UsernameRole:
            return columnText(index, EntryModel::Username);
        case UrlRole:
            return columnText(index, EntryModel::Url);
        case SecondaryRole: {
            const auto username = columnText(index, EntryModel::Username);
            return username.isEmpty() ? columnText(index, EntryModel::Url) : username;
        }
        default:
            break;
        }

        const Entry* entry = entryAt(index.row());
        if (!entry) {
            return {};
        }
        switch (role) {
        case AvatarRole:
            // The modification time changes with title/icon edits, so the image is requested again.
            return QStringLiteral("avatar/%1/%2/%3")
                .arg(QString::number(m_imageKey),
                     entry->uuidToHex(),
                     QString::number(entry->timeInfo().lastModificationTime().toSecsSinceEpoch()));
        case ExpiredRole:
            return entry->isExpired();
        case HasTotpRole:
            return entry->hasTotp();
        case HasAttachmentsRole:
            return !entry->attachments()->isEmpty();
        case TextColorRole: {
            const QColor color(entry->foregroundColor());
            return color.isValid() ? color.name() : QString();
        }
        case BackgroundColorRole: {
            const QColor color(entry->backgroundColor());
            return color.isValid() ? color.name() : QString();
        }
        default:
            return {};
        }
    }

    Entry* QuickEntryModel::entryAt(int row) const
    {
        if (!m_entryView || row < 0 || row >= rowCount()) {
            return nullptr;
        }
        return m_entryView->entryFromIndex(sourceModel()->index(row, 0));
    }

    int QuickEntryModel::rowOf(const Entry* entry) const
    {
        if (!m_entryView || !entry) {
            return -1;
        }
        const auto index = m_entryView->indexFromEntry(const_cast<Entry*>(entry));
        return index.isValid() ? index.row() : -1;
    }

    void QuickEntryModel::forwardDataChanged(const QModelIndex& topLeft, const QModelIndex& bottomRight)
    {
        if (topLeft.isValid() && bottomRight.isValid()) {
            emit dataChanged(index(topLeft.row(), 0), index(bottomRight.row(), 0));
        }
    }
} // namespace ModernUI
