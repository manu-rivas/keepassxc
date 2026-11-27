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

#include "CategoryListDelegate.h"

#include <QEvent>
#include <QListWidget>
#include <QPainter>
#include <QPainterPath>

namespace ModernUI
{
    namespace
    {
        constexpr int SideInset = 8; // gap between the list edge and the selection pill
        constexpr int VerticalInset = 2;
        constexpr int IconPadding = 12;
        constexpr int IconSize = 18;
        constexpr int IconGap = 10;
        constexpr int TrailingPadding = 14;
        constexpr int MinimumWidth = 168;

        // Upstream category icons are monochrome; tint their shape to a theme color.
        QPixmap tinted(const QIcon& icon, const QColor& color, qreal dpr)
        {
            QPixmap pixmap = icon.pixmap(QSize(IconSize, IconSize), dpr);
            if (pixmap.isNull()) {
                return pixmap;
            }
            QPainter painter(&pixmap);
            painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
            painter.fillRect(QRect(QPoint(0, 0), pixmap.deviceIndependentSize().toSize()), color);
            return pixmap;
        }
    } // namespace

    CategoryListDelegate::CategoryListDelegate(QListWidget* list)
        : QStyledItemDelegate(list)
        , m_list(list)
        , m_theme(Theme::current())
    {
        setObjectName(QStringLiteral("modernCategoryDelegate"));
        list->setMouseTracking(true);
        list->viewport()->setAttribute(Qt::WA_Hover);
        // CategoryListWidget replaces its item delegate on every resize. Re-install this one just before the
        // list paints, so the upstream delegate never draws a frame.
        list->viewport()->installEventFilter(this);
    }

    CategoryListDelegate* CategoryListDelegate::install(QListWidget* list, const Theme& theme)
    {
        if (!list) {
            return nullptr;
        }
        auto delegate = list->findChild<CategoryListDelegate*>(QStringLiteral("modernCategoryDelegate"),
                                                               Qt::FindDirectChildrenOnly);
        if (!delegate) {
            delegate = new CategoryListDelegate(list);
        }
        delegate->setTheme(theme);
        if (list->itemDelegate() != delegate) {
            list->setItemDelegate(delegate);
        }
        return delegate;
    }

    void CategoryListDelegate::setTheme(const Theme& theme)
    {
        m_theme = theme;
        // The upstream size hint is based on its stacked icon-over-label layout; rows need more width.
        if (auto container = m_list->parentWidget()) {
            container->setMinimumWidth(preferredWidth());
        }
        m_list->viewport()->update();
    }

    int CategoryListDelegate::preferredWidth() const
    {
        const QFontMetrics metrics(Theme::font(TextStyle::BodyStrong));
        int text = 0;
        for (int row = 0; row < m_list->count(); ++row) {
            text = qMax(text, metrics.horizontalAdvance(m_list->item(row)->text()));
        }
        return qMax(MinimumWidth, 2 * SideInset + IconPadding + IconSize + IconGap + text + TrailingPadding);
    }

    bool CategoryListDelegate::eventFilter(QObject* watched, QEvent* event)
    {
        if (watched == m_list->viewport() && event->type() == QEvent::Paint && m_list->itemDelegate() != this) {
            m_list->setItemDelegate(this);
        }
        return QStyledItemDelegate::eventFilter(watched, event);
    }

    QSize CategoryListDelegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const
    {
        Q_UNUSED(option)
        Q_UNUSED(index)
        return {qMax(m_list->viewport()->width(), preferredWidth()), RowHeight};
    }

    void
    CategoryListDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
    {
        const auto& colors = m_theme.colors();
        const bool enabled = option.state & QStyle::State_Enabled;
        const bool selected = option.state & QStyle::State_Selected;
        const bool hovered = option.state & QStyle::State_MouseOver;

        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);

        const QRectF pill = QRectF(option.rect).adjusted(SideInset, VerticalInset, -SideInset, -VerticalInset);
        QPainterPath shape;
        shape.addRoundedRect(pill, Metrics::RadiusMd, Metrics::RadiusMd);
        if (selected) {
            painter->fillPath(shape, colors.surfaceSelected);
        } else if (hovered && enabled) {
            painter->fillPath(shape, colors.surfaceHover);
        }
        if (selected && m_list->hasFocus()) {
            painter->setPen(QPen(colors.focusRing, 1.5));
            painter->drawPath(shape);
        }

        // Icon
        const QColor iconColor = !enabled ? colors.textTertiary : selected ? colors.accent : colors.textSecondary;
        const auto icon = index.data(Qt::DecorationRole).value<QIcon>();
        const qreal dpr = qMax<qreal>(1.0, painter->device()->devicePixelRatioF());
        const QPixmap pixmap = tinted(icon, iconColor, dpr);
        const int iconLeft = qRound(pill.left()) + IconPadding;
        if (!pixmap.isNull()) {
            painter->drawPixmap(QRect(iconLeft, option.rect.center().y() - IconSize / 2 + 1, IconSize, IconSize),
                                pixmap);
        }

        // Label
        const QFont font = Theme::font(selected ? TextStyle::BodyStrong : TextStyle::Body);
        painter->setFont(font);
        painter->setPen(enabled ? colors.textPrimary : colors.textTertiary);
        const QRect textRect(iconLeft + IconSize + IconGap,
                             option.rect.top(),
                             qRound(pill.right()) - (iconLeft + IconSize + IconGap) - IconPadding,
                             option.rect.height());
        const auto text =
            QFontMetrics(font).elidedText(index.data(Qt::DisplayRole).toString(), Qt::ElideRight, textRect.width());
        painter->drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft, text);

        painter->restore();
    }
} // namespace ModernUI
