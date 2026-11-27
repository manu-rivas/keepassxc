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

#ifndef KEEPASSXC_MODERNUI_CATEGORYLISTDELEGATE_H
#define KEEPASSXC_MODERNUI_CATEGORYLISTDELEGATE_H

#include <QStyledItemDelegate>

#include "gui-modernui/theme/Theme.h"

class QListWidget;

namespace ModernUI
{
    /**
     * Modern look for the page tabs of the existing editors (entry, group, database settings): compact
     * rows with a small tinted icon beside the label and a rounded selection, like the Modern sidebar.
     * Presentation only; the list, its items and the page switching stay upstream's.
     */
    class CategoryListDelegate : public QStyledItemDelegate
    {
        Q_OBJECT

    public:
        static constexpr int RowHeight = 36;

        // Installs (once) and re-themes the delegate on an upstream CategoryListWidget's list.
        static CategoryListDelegate* install(QListWidget* list, const Theme& theme);

        void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
        QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;

    protected:
        bool eventFilter(QObject* watched, QEvent* event) override;

    private:
        explicit CategoryListDelegate(QListWidget* list);
        void setTheme(const Theme& theme);
        int preferredWidth() const;

        QListWidget* m_list;
        Theme m_theme;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_CATEGORYLISTDELEGATE_H
