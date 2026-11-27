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

#include "SidebarItemDelegate.h"

#include <QPainter>

#include "core/Database.h"
#include "core/Group.h"
#include "core/Metadata.h"
#include "gui-modernui/components/Components.h"
#include "gui-modernui/theme/Appearance.h"
#include "gui/group/GroupModel.h"

namespace ModernUI
{
    SidebarItemDelegate::SidebarItemDelegate(Kind kind, QObject* parent)
        : QStyledItemDelegate(parent)
        , m_kind(kind)
        , m_theme(Theme::current())
    {
    }

    void SidebarItemDelegate::setTheme(const Theme& theme)
    {
        m_theme = theme;
    }

    QSize SidebarItemDelegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const
    {
        auto size = QStyledItemDelegate::sizeHint(option, index);
        size.setHeight(qMax(size.height(), Appearance::current().sidebarRowHeight()));
        return size;
    }

    void
    SidebarItemDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
    {
        QStyledItemDelegate::paint(painter, option, index);
        // Same separator TagView's own delegate draws after the last built-in search
        if (m_kind == Kind::Tags && index.data(Qt::UserRole + 1).toBool()) {
            painter->save();
            painter->setPen(QPen(m_theme.colors().border, 1));
            const int y = option.rect.bottom();
            painter->drawLine(option.rect.left() + 8, y, option.rect.right() - 8, y);
            painter->restore();
        }
    }

    QString SidebarItemDelegate::iconName(const QModelIndex& index, bool* keepOriginal) const
    {
        *keepOriginal = false;
        if (m_kind == Kind::Tags) {
            const auto query = index.data(Qt::UserRole).toString();
            return query.startsWith(QLatin1String("tag:")) ? QStringLiteral("tag") : QStringLiteral("search");
        }

        auto model = qobject_cast<const GroupModel*>(index.model());
        auto group = model ? model->groupFromIndex(index) : nullptr;
        if (!group) {
            return QStringLiteral("folder");
        }
        if (!group->iconUuid().isNull() || Appearance::current().avatarStyle == AvatarStyle::Icons) {
            *keepOriginal = true; // the user's own custom icon, or original icons requested
            return {};
        }
        const auto db = group->database();
        if (db && db->metadata()->recycleBin() == group) {
            return QStringLiteral("trash");
        }
        return QStringLiteral("folder");
    }

    void SidebarItemDelegate::initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const
    {
        QStyledItemDelegate::initStyleOption(option, index);
        bool keepOriginal = false;
        const auto name = iconName(index, &keepOriginal);
        option->decorationSize = QSize(Metrics::IconSm, Metrics::IconSm);
        if (keepOriginal) {
            return;
        }
        const bool selected = option->state & QStyle::State_Selected;
        const auto& colors = m_theme.colors();
        option->icon = themedIcon(name, selected ? colors.accent : colors.textSecondary);
        // Selected state already shows the icon in the accent color; avoid the style's darkened variant
        option->features |= QStyleOptionViewItem::HasDecoration;
    }
} // namespace ModernUI
