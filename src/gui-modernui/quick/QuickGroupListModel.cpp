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

#include "QuickGroupListModel.h"

#include <QItemSelectionModel>

#include "core/Group.h"
#include "gui/group/GroupModel.h"

namespace ModernUI
{
    QuickGroupListModel::QuickGroupListModel(GroupModel* groups, QItemSelectionModel* selection, QObject* parent)
        : QAbstractListModel(parent)
        , m_groups(groups)
        , m_selection(selection)
    {
        if (groups) {
            // Groups are few and change rarely: any change of the tree's shape lists it again
            auto relist = [this] {
                if (!m_toggling) {
                    beginResetModel();
                    rebuild();
                    endResetModel();
                    emit currentRowChanged();
                }
            };
            connect(groups, &QAbstractItemModel::modelReset, this, relist);
            connect(groups, &QAbstractItemModel::rowsInserted, this, relist);
            connect(groups, &QAbstractItemModel::rowsRemoved, this, relist);
            connect(groups, &QAbstractItemModel::rowsMoved, this, relist);
            connect(groups, &QAbstractItemModel::layoutChanged, this, relist);
            connect(groups,
                    &QAbstractItemModel::dataChanged,
                    this,
                    [this](const QModelIndex& topLeft, const QModelIndex& bottomRight) {
                        ++m_revision;
                        for (int sourceRow = topLeft.row(); sourceRow <= bottomRight.row(); ++sourceRow) {
                            const int row = rowOf(topLeft.sibling(sourceRow, 0));
                            if (row >= 0) {
                                emit dataChanged(index(row, 0), index(row, 0));
                            }
                        }
                    });
        }
        if (selection) {
            connect(selection,
                    &QItemSelectionModel::currentChanged,
                    this,
                    [this](const QModelIndex& current, const QModelIndex& previous) {
                        for (const auto& changed : {current, previous}) {
                            const int row = rowOf(changed);
                            if (row >= 0) {
                                emit dataChanged(index(row, 0), index(row, 0), {CurrentRole});
                            }
                        }
                        emit currentRowChanged();
                    });
        }
        rebuild();
    }

    QHash<int, QByteArray> QuickGroupListModel::roleNames() const
    {
        return {{Qt::DisplayRole, "display"},
                {DepthRole, "depth"},
                {HasChildrenRole, "hasChildren"},
                {ExpandedRole, "expanded"},
                {CurrentRole, "current"},
                {GroupIndexRole, "groupIndex"},
                {RevisionRole, "revision"}};
    }

    int QuickGroupListModel::rowCount(const QModelIndex& parent) const
    {
        return parent.isValid() ? 0 : m_rows.size();
    }

    QVariant QuickGroupListModel::data(const QModelIndex& index, int role) const
    {
        if (!index.isValid() || index.model() != this || index.row() < 0 || index.row() >= m_rows.size() || !m_groups) {
            return {};
        }
        const auto& row = m_rows.at(index.row());
        const QModelIndex source = row.index;
        if (!source.isValid()) {
            // A group on its way out: typed, empty values
            switch (role) {
            case Qt::DisplayRole:
                return QString();
            case DepthRole:
            case RevisionRole:
                return 0;
            case GroupIndexRole:
                return QModelIndex();
            default:
                return false;
            }
        }
        switch (role) {
        case Qt::DisplayRole:
            return source.data(Qt::DisplayRole).toString();
        case DepthRole:
            return row.depth;
        case HasChildrenRole:
            return m_groups->rowCount(source) > 0;
        case ExpandedRole:
            return isExpanded(source);
        case CurrentRole:
            return m_selection && m_selection->currentIndex() == source;
        case GroupIndexRole:
            return source;
        case RevisionRole:
            return m_revision;
        default:
            return {};
        }
    }

    bool QuickGroupListModel::isExpanded(const QModelIndex& index) const
    {
        const auto group = m_groups && index.isValid() ? m_groups->groupFromIndex(index) : nullptr;
        return group && group->isExpanded();
    }

    void QuickGroupListModel::append(const QModelIndex& parent, int depth, QList<Row>& rows) const
    {
        const int count = m_groups->rowCount(parent);
        for (int i = 0; i < count; ++i) {
            const auto child = m_groups->index(i, 0, parent);
            rows.append({QPersistentModelIndex(child), depth});
            if (isExpanded(child)) {
                append(child, depth + 1, rows);
            }
        }
    }

    void QuickGroupListModel::rebuild()
    {
        m_rows.clear();
        // The root group is the only top-level row of GroupModel; its groups are the first level here
        if (m_groups && m_groups->rowCount() > 0) {
            append(m_groups->index(0, 0), 0, m_rows);
        }
    }

    int QuickGroupListModel::rowOf(const QModelIndex& index) const
    {
        if (!index.isValid()) {
            return -1;
        }
        for (int row = 0; row < m_rows.size(); ++row) {
            if (m_rows.at(row).index == index) {
                return row;
            }
        }
        return -1;
    }

    int QuickGroupListModel::descendants(int row) const
    {
        int count = 0;
        for (int next = row + 1; next < m_rows.size() && m_rows.at(next).depth > m_rows.at(row).depth; ++next) {
            ++count;
        }
        return count;
    }

    int QuickGroupListModel::currentRow() const
    {
        return m_selection ? rowOf(m_selection->currentIndex()) : -1;
    }

    void QuickGroupListModel::toggle(int row)
    {
        if (row >= 0 && row < m_rows.size()) {
            setExpanded(row, !isExpanded(m_rows.at(row).index));
        }
    }

    void QuickGroupListModel::setExpanded(int row, bool expanded)
    {
        if (!m_groups || row < 0 || row >= m_rows.size()) {
            return;
        }
        const QModelIndex source = m_rows.at(row).index;
        auto group = source.isValid() ? m_groups->groupFromIndex(source) : nullptr;
        if (!group || group->isExpanded() == expanded || m_groups->rowCount(source) == 0) {
            return;
        }
        // Only the rows below the group come or go: the list keeps its place
        m_toggling = true;
        if (expanded) {
            group->setExpanded(true);
            QList<Row> added;
            append(source, m_rows.at(row).depth + 1, added);
            if (!added.isEmpty()) {
                beginInsertRows({}, row + 1, row + added.size());
                for (int i = 0; i < added.size(); ++i) {
                    m_rows.insert(row + 1 + i, added.at(i));
                }
                endInsertRows();
            }
        } else {
            const int count = descendants(row);
            if (count > 0) {
                beginRemoveRows({}, row + 1, row + count);
                m_rows.erase(m_rows.begin() + row + 1, m_rows.begin() + row + 1 + count);
                endRemoveRows();
            }
            group->setExpanded(false);
        }
        m_toggling = false;
        emit dataChanged(index(row, 0), index(row, 0), {ExpandedRole});
        emit currentRowChanged();
    }

    void QuickGroupListModel::select(int row)
    {
        if (m_selection && row >= 0 && row < m_rows.size() && m_rows.at(row).index.isValid()) {
            m_selection->setCurrentIndex(m_rows.at(row).index, QItemSelectionModel::ClearAndSelect);
        }
    }

    int QuickGroupListModel::parentRow(int row) const
    {
        if (row < 0 || row >= m_rows.size()) {
            return -1;
        }
        for (int above = row - 1; above >= 0; --above) {
            if (m_rows.at(above).depth < m_rows.at(row).depth) {
                return above;
            }
        }
        return -1;
    }
} // namespace ModernUI
