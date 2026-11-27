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

#ifndef KEEPASSXC_MODERNUI_SIDEBARITEMDELEGATE_H
#define KEEPASSXC_MODERNUI_SIDEBARITEMDELEGATE_H

#include <QStyledItemDelegate>

#include "gui-modernui/theme/Theme.h"

namespace ModernUI
{
    /**
     * Presentation delegate for the reused GroupView and TagView in the Modern sidebar.
     *
     * Replaces the colorful built-in database icons with Modern line icons (folder, recycle bin,
     * tag, saved search) and sets a comfortable row height. Groups with a custom icon keep it.
     * Item data, editing, drag and drop and selection stay with the existing views and models.
     */
    class SidebarItemDelegate : public QStyledItemDelegate
    {
        Q_OBJECT

    public:
        enum class Kind
        {
            Groups,
            Tags
        };

        SidebarItemDelegate(Kind kind, QObject* parent = nullptr);

        void setTheme(const Theme& theme);
        QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;
        void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;

    protected:
        void initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const override;

    private:
        QString iconName(const QModelIndex& index, bool* keepOriginal) const;

        Kind m_kind;
        Theme m_theme;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_SIDEBARITEMDELEGATE_H
