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

#ifndef KEEPASSXC_MODERNUI_QUICKGROUPLISTMODEL_H
#define KEEPASSXC_MODERNUI_QUICKGROUPLISTMODEL_H

#include <QAbstractListModel>
#include <QPersistentModelIndex>
#include <QPointer>

class GroupModel;
class QItemSelectionModel;

namespace ModernUI
{
    /**
     * The group tree as a list, for the sidebar (QML's own TreeView needs a newer Qt than the application).
     *
     * A view of the existing GroupModel and of its selection model: one row per group that is on screen, that
     * is, the groups inside the root group and, below each expanded group, its own. The root group itself is
     * not a row. Expansion is the groups' own (Group::isExpanded), as in the Classic tree. Nothing is stored
     * here but the indexes of the rows.
     *
     * Roles: display (the name), depth (0 for the first level), hasChildren, expanded, current (the group
     * selected in the Classic tree), groupIndex (the group's index in GroupModel, for QuickBridge's requests)
     * and revision (bumped when the group changes, so that its icon and color are asked for again).
     */
    class QuickGroupListModel : public QAbstractListModel
    {
        Q_OBJECT
        // Row of the selected group, -1 when it is not on screen (the root group, a group inside a
        // collapsed one)
        Q_PROPERTY(int currentRow READ currentRow NOTIFY currentRowChanged)

    public:
        enum Role
        {
            DepthRole = Qt::UserRole + 200,
            HasChildrenRole,
            ExpandedRole,
            CurrentRole,
            GroupIndexRole,
            RevisionRole
        };

        QuickGroupListModel(GroupModel* groups, QItemSelectionModel* selection, QObject* parent = nullptr);

        QHash<int, QByteArray> roleNames() const override;
        int rowCount(const QModelIndex& parent = {}) const override;
        QVariant data(const QModelIndex& index, int role) const override;

        int currentRow() const;
        // Expands or collapses the group of a row (stored in the group)
        Q_INVOKABLE void toggle(int row);
        Q_INVOKABLE void setExpanded(int row, bool expanded);
        // Selects the group of a row, as a click on it in the Classic tree
        Q_INVOKABLE void select(int row);
        // Row of the parent group of a row, -1 on the first level
        Q_INVOKABLE int parentRow(int row) const;

    signals:
        void currentRowChanged();

    private:
        struct Row
        {
            QPersistentModelIndex index;
            int depth = 0;
        };

        void rebuild();
        void append(const QModelIndex& parent, int depth, QList<Row>& rows) const;
        bool isExpanded(const QModelIndex& index) const;
        int rowOf(const QModelIndex& index) const;
        // Rows below `row` that belong to it (its descendants on screen)
        int descendants(int row) const;

        QPointer<GroupModel> m_groups;
        QPointer<QItemSelectionModel> m_selection;
        QList<Row> m_rows;
        int m_revision = 0;
        bool m_toggling = false;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_QUICKGROUPLISTMODEL_H
