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

#include "QuickDisplayText.h"

#include <algorithm>

#include <QCoreApplication>

#include "core/Config.h"
#include "core/Entry.h"
#include "core/EntryAttachments.h"
#include "core/EntryAttributes.h"
#include "core/EntryPlaceholders.h"
#include "core/Global.h"
#include "core/Group.h"
#include "gui/entry/EntryModel.h"
#include "gui/entry/EntryView.h"

namespace ModernUI
{
    QuickEntryModel::QuickEntryModel(EntryView* entryView, int imageKey, QObject* parent)
        : QAbstractListModel(parent)
        , m_entryView(entryView)
        , m_source(entryView->model())
        , m_imageKey(imageKey)
    {
        // Structure changes of the Classic model are repeated here, row for row (it is a flat list)
        auto source = m_source.data();
        // A reset that leaves the very same rows is not passed on as one. The Classic search runs twice for
        // a tag or saved search (at once, and again half a second later from the search field's typing
        // timer); rebuilding the list for the second, identical result shows as a flicker.
        connect(source, &QAbstractItemModel::modelAboutToBeReset, this, [this] { m_rowsBeforeReset = rowEntries(); });
        connect(source, &QAbstractItemModel::modelReset, this, [this] {
            auto before = m_rowsBeforeReset;
            m_rowsBeforeReset.clear();
            const int rows = rowCount();
            // Same entries, in whatever order: the search hands them over unsorted and the view sorts them
            // afterwards, so the order seen here says nothing. Every row is refreshed below anyway.
            auto after = rowEntries();
            std::sort(before.begin(), before.end());
            std::sort(after.begin(), after.end());
            if (rows > 0 && before == after) {
                emit dataChanged(index(0, 0), index(rows - 1, 0));
                return;
            }
            // The rows are read from the Classic model, which has already changed: announce it as one step
            beginResetModel();
            endResetModel();
        });
        connect(source,
                &QAbstractItemModel::rowsAboutToBeInserted,
                this,
                [this](const QModelIndex&, int first, int last) { beginInsertRows({}, first, last); });
        connect(source, &QAbstractItemModel::rowsInserted, this, [this] { endInsertRows(); });
        connect(source,
                &QAbstractItemModel::rowsAboutToBeRemoved,
                this,
                [this](const QModelIndex&, int first, int last) { beginRemoveRows({}, first, last); });
        connect(source, &QAbstractItemModel::rowsRemoved, this, [this] { endRemoveRows(); });
        connect(source,
                &QAbstractItemModel::rowsAboutToBeMoved,
                this,
                [this](const QModelIndex&, int first, int last, const QModelIndex&, int destination) {
                    m_moving = beginMoveRows({}, first, last, {}, destination);
                });
        connect(source, &QAbstractItemModel::rowsMoved, this, [this] {
            if (m_moving) {
                m_moving = false;
                endMoveRows();
            }
        });
        // Sorting: the rows change places. The change is passed on with its hint and the persistent indexes
        // are moved with their rows (as a proxy would), so the list view keeps its position and selection.
        connect(source,
                &QAbstractItemModel::layoutAboutToBeChanged,
                this,
                [this](const QList<QPersistentModelIndex>&, QAbstractItemModel::LayoutChangeHint hint) {
                    emit layoutAboutToBeChanged({}, hint);
                    m_layoutIndexes = persistentIndexList();
                    m_layoutSources.clear();
                    for (const auto& index : asConst(m_layoutIndexes)) {
                        m_layoutSources << QPersistentModelIndex(m_source->index(index.row(), 0));
                    }
                });
        connect(source,
                &QAbstractItemModel::layoutChanged,
                this,
                [this](const QList<QPersistentModelIndex>&, QAbstractItemModel::LayoutChangeHint hint) {
                    QModelIndexList to;
                    for (const auto& sourceIndex : asConst(m_layoutSources)) {
                        to << (sourceIndex.isValid() ? index(sourceIndex.row(), 0) : QModelIndex());
                    }
                    changePersistentIndexList(m_layoutIndexes, to);
                    m_layoutIndexes.clear();
                    m_layoutSources.clear();
                    emit layoutChanged({}, hint);
                });
        // Rows are delegates bound to column 0; changes in any column refresh the whole row.
        connect(source, &QAbstractItemModel::dataChanged, this, &QuickEntryModel::forwardDataChanged);
    }

    int QuickEntryModel::rowCount(const QModelIndex& parent) const
    {
        return parent.isValid() || !m_source ? 0 : m_source->rowCount();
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
            {SectionRole, "section"},
            {FavoriteRole, "favorite"},
            {SubgroupRole, "subgroup"},
        };
    }

    // The text of a column as the Classic list shows it (EntryModel::data(), DisplayRole): references are
    // resolved and marked, "hide usernames" is honored. One difference: placeholders that yield a secret
    // are masked in every field (see QuickDisplayText.h). These are ordinary strings in the scene, and a
    // username such as "{PASSWORD}" would otherwise carry the password into it.
    QString QuickEntryModel::columnText(const QModelIndex& index, int column) const
    {
        const Entry* entry = entryAt(index.row());
        if (!entry) {
            return {};
        }
        const auto shown = [entry](const QString& raw) { return DisplayText::resolve(entry, raw); };
        QString text;
        QString key;
        switch (column) {
        case EntryModel::Title:
            text = shown(entry->title());
            key = EntryAttributes::TitleKey;
            break;
        case EntryModel::Username:
            if (entry->username().isEmpty()) {
                return {};
            }
            text = config()->get(Config::GUI_HideUsernames).toBool() ? QString(QChar(0x25cf)).repeated(6)
                                                                     : shown(entry->username());
            key = EntryAttributes::UserNameKey;
            break;
        case EntryModel::Url:
            text = shown(entry->url());
            key = EntryAttributes::URLKey;
            break;
        default:
            return {};
        }
        if (entry->attributes()->isReference(key)) {
            text.prepend(QCoreApplication::translate("EntryModel", "Ref: ", "Reference abbreviation"));
        }
        return text;
    }

    QVariant QuickEntryModel::data(const QModelIndex& index, int role) const
    {
        // Only the roles of this model, on its single column: nothing of the Classic model passes through
        if (!index.isValid() || index.model() != this || index.column() != 0 || role < TitleRole
            || role > SubgroupRole) {
            return {};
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
        case SectionRole: {
            const auto title = columnText(index, EntryModel::Title).trimmed();
            return !title.isEmpty() && title.at(0).isLetter() ? QString(title.at(0).toUpper()) : QStringLiteral("#");
        }
        default:
            break;
        }

        const Entry* entry = entryAt(index.row());
        if (!entry) {
            // A row on its way out (removed or moved to another group): typed, empty values, so a delegate
            // that is still alive for a moment does not get "undefined"
            switch (role) {
            case ExpiredRole:
            case HasTotpRole:
            case HasAttachmentsRole:
            case FavoriteRole:
                return false;
            default:
                return QString();
            }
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
        case FavoriteRole:
            return entry->tagList().contains(QStringLiteral("Favorite"));
        case SubgroupRole:
            return m_listedGroup && entry->group() && entry->group() != m_listedGroup ? entry->group()->name()
                                                                                      : QString();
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

    void QuickEntryModel::setListedGroup(const Group* group)
    {
        if (group == m_listedGroup) {
            return;
        }
        m_listedGroup = group;
        if (rowCount() > 0) {
            emit dataChanged(index(0, 0), index(rowCount() - 1, 0), {SubgroupRole});
        }
    }

    Entry* QuickEntryModel::entryAt(int row) const
    {
        if (!m_entryView || row < 0 || row >= rowCount()) {
            return nullptr;
        }
        return m_source ? m_entryView->entryFromIndex(m_source->index(row, 0)) : nullptr;
    }

    QList<const Entry*> QuickEntryModel::rowEntries() const
    {
        QList<const Entry*> entries;
        const int rows = rowCount();
        entries.reserve(rows);
        for (int row = 0; row < rows; ++row) {
            entries << entryAt(row);
        }
        return entries;
    }

    int QuickEntryModel::rowOf(const Entry* entry) const
    {
        if (!m_entryView || !entry) {
            return -1;
        }
        const auto index = m_entryView->indexFromEntry(const_cast<Entry*>(entry));
        return index.isValid() ? index.row() : -1;
    }

    // Entry only announces changes of its default attributes and icon (Entry::entryDataChanged). Colors,
    // expiry, tags, one-time password and attachments change silently, and a row shows all of them.
    void QuickEntryModel::refreshEntry(const Entry* entry)
    {
        const int row = rowOf(entry);
        if (row >= 0 && row < rowCount()) {
            emit dataChanged(index(row, 0), index(row, 0));
        }
    }

    void QuickEntryModel::forwardDataChanged(const QModelIndex& topLeft, const QModelIndex& bottomRight)
    {
        if (topLeft.isValid() && bottomRight.isValid()) {
            emit dataChanged(index(topLeft.row(), 0), index(bottomRight.row(), 0));
        }
    }
} // namespace ModernUI
