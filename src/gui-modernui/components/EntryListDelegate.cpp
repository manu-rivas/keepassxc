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

#include "EntryListDelegate.h"

#include <QAbstractItemView>
#include <QHelpEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QToolTip>

#include "core/Entry.h"
#include "gui-modernui/components/Components.h"
#include "gui-modernui/theme/Appearance.h"
#include "gui/Icons.h"
#include "gui/entry/EntryModel.h"
#include "gui/entry/EntryView.h"

namespace ModernUI
{
    namespace
    {
        constexpr int RowMarginH = 6;
        constexpr int RowMarginV = 1;
        constexpr int ContentPadding = 10;
        constexpr int CopyButtonSize = 26;
        constexpr int CopyButtonGap = 2;
    } // namespace

    EntryListDelegate::EntryListDelegate(EntryView* entryView, QObject* parent)
        : QStyledItemDelegate(parent)
        , m_entryView(entryView)
        , m_theme(Theme::current())
    {
        setTheme(m_theme);
    }

    void EntryListDelegate::setTheme(const Theme& theme)
    {
        m_theme = theme;
        m_copyUsernameIcon = themedIcon(QStringLiteral("username-copy"), theme.colors().textSecondary);
        m_copyPasswordIcon = themedIcon(QStringLiteral("password-copy"), theme.colors().textSecondary);
    }

    void EntryListDelegate::setCopyToolTips(const QString& username, const QString& password)
    {
        m_copyUsernameToolTip = username;
        m_copyPasswordToolTip = password;
    }

    QSize EntryListDelegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const
    {
        Q_UNUSED(index)
        const QFontMetrics titleMetrics(Theme::font(TextStyle::BodyStrong));
        const QFontMetrics captionMetrics(Theme::font(TextStyle::Caption));
        const auto& appearance = Appearance::current();
        const int text = titleMetrics.height() + (appearance.showSecondaryLine ? captionMetrics.height() : 0);
        const int height = qMax(appearance.entryRowHeight(), text + 2 * ContentPadding + 2 * RowMarginV);
        return {option.rect.width(), height};
    }

    QRect EntryListDelegate::copyButtonRect(const QRect& itemRect, CopyField field) const
    {
        const QRect row = itemRect.adjusted(RowMarginH, RowMarginV, -RowMarginH, -RowMarginV);
        const int top = row.center().y() - CopyButtonSize / 2 + 1;
        int right = row.right() - ContentPadding + 4;
        if (field == CopyField::Username) {
            right -= CopyButtonSize + CopyButtonGap;
        }
        return {right - CopyButtonSize + 1, top, CopyButtonSize, CopyButtonSize};
    }

    bool EntryListDelegate::hasUsername(const QModelIndex& index) const
    {
        return !index.siblingAtColumn(EntryModel::Username).data(Qt::DisplayRole).toString().isEmpty();
    }

    void EntryListDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
    {
        const auto& colors = m_theme.colors();
        const auto& appearance = Appearance::current();
        const int radius = appearance.radius(Metrics::RadiusMd);
        const int tileSize = appearance.avatarSize();
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);

        const QRect row = option.rect.adjusted(RowMarginH, RowMarginV, -RowMarginH, -RowMarginV);
        const bool selected = option.state & QStyle::State_Selected;
        const bool hovered = option.state & QStyle::State_MouseOver;
        const bool active = option.state & QStyle::State_Active;

        if (selected || hovered) {
            QColor fill = colors.surfaceHover;
            if (selected) {
                fill = active ? colors.surfaceSelected : colors.surfaceSelectedInactive;
            }
            QPainterPath path;
            path.addRoundedRect(row, radius, radius);
            painter->fillPath(path, fill);
        }

        if (option.state & QStyle::State_HasFocus && selected) {
            painter->setPen(QPen(colors.focusRing, 1));
            painter->drawRoundedRect(QRectF(row).adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
        }

        const auto title = index.siblingAtColumn(EntryModel::Title).data(Qt::DisplayRole).toString();

        // Icon tile: every row gets the same footprint, whatever the icon's own shape
        const QRect tile(row.left() + ContentPadding - 2, row.center().y() - tileSize / 2 + 1, tileSize, tileSize);
        if (auto entry = m_entryView->entryFromIndex(index)) {
            paintEntryAvatar(painter, tile, entry, title, m_theme);
        }

        // Quick-copy buttons on the hovered row (mouse shortcut; keyboard users have the copy shortcuts)
        int textRightLimit = row.right() - ContentPadding;
        if (hovered && option.state & QStyle::State_Enabled) {
            QList<QPair<CopyField, const QIcon*>> buttons = {{CopyField::Password, &m_copyPasswordIcon}};
            if (hasUsername(index)) {
                buttons.prepend({CopyField::Username, &m_copyUsernameIcon});
            }
            const QPoint cursor = option.widget ? option.widget->mapFromGlobal(QCursor::pos()) : QPoint();
            for (const auto& [field, icon] : buttons) {
                const QRect r = copyButtonRect(option.rect, field);
                if (r.contains(cursor)) {
                    QPainterPath buttonPath;
                    buttonPath.addRoundedRect(r, Metrics::RadiusSm, Metrics::RadiusSm);
                    QColor fill = colors.textPrimary;
                    fill.setAlphaF(0.10);
                    painter->fillPath(buttonPath, fill);
                }
                icon->paint(painter, r.adjusted(5, 5, -5, -5));
                textRightLimit = qMin(textRightLimit, r.left() - CopyButtonGap);
            }
        }

        // Text
        QString secondary;
        if (appearance.showSecondaryLine) {
            secondary = index.siblingAtColumn(EntryModel::Username).data(Qt::DisplayRole).toString();
        }
        if (appearance.showSecondaryLine && secondary.isEmpty()) {
            secondary = index.siblingAtColumn(EntryModel::Url).data(Qt::DisplayRole).toString();
        }

        QFont titleFont = Theme::font(TextStyle::BodyStrong);
        const auto modelFont = index.siblingAtColumn(EntryModel::Title).data(Qt::FontRole);
        if (modelFont.isValid()) {
            // Expired entries are struck out by EntryModel
            titleFont.setStrikeOut(modelFont.value<QFont>().strikeOut());
        }
        const QFont captionFont = Theme::font(TextStyle::Caption);
        const QFontMetrics titleMetrics(titleFont);
        const QFontMetrics captionMetrics(captionFont);

        const int textLeft = tile.right() + ContentPadding;
        const int textWidth = qMax(0, textRightLimit - textLeft);
        const int blockHeight = titleMetrics.height() + (secondary.isEmpty() ? 0 : captionMetrics.height());
        int y = row.center().y() - blockHeight / 2;

        painter->setFont(titleFont);
        painter->setPen(colors.textPrimary);
        painter->drawText(QRect(textLeft, y, textWidth, titleMetrics.height()),
                          Qt::AlignLeft | Qt::AlignVCenter,
                          titleMetrics.elidedText(title, Qt::ElideRight, textWidth));
        y += titleMetrics.height();

        if (!secondary.isEmpty()) {
            painter->setFont(captionFont);
            painter->setPen(colors.textSecondary);
            painter->drawText(QRect(textLeft, y, textWidth, captionMetrics.height()),
                              Qt::AlignLeft | Qt::AlignVCenter,
                              captionMetrics.elidedText(secondary, Qt::ElideRight, textWidth));
        }

        painter->restore();
    }

    bool EntryListDelegate::editorEvent(QEvent* event,
                                        QAbstractItemModel* model,
                                        const QStyleOptionViewItem& option,
                                        const QModelIndex& index)
    {
        const auto type = event->type();
        if (type == QEvent::MouseButtonPress || type == QEvent::MouseButtonRelease
            || type == QEvent::MouseButtonDblClick) {
            auto mouse = static_cast<QMouseEvent*>(event);
            if (mouse->button() == Qt::LeftButton) {
                QList<CopyField> fields = {CopyField::Password};
                if (hasUsername(index)) {
                    fields << CopyField::Username;
                }
                for (auto field : fields) {
                    if (copyButtonRect(option.rect, field).contains(mouse->position().toPoint())) {
                        if (type == QEvent::MouseButtonRelease) {
                            emit copyRequested(index, field);
                        }
                        // Swallow the click: no selection change, drag or edit from the button
                        return true;
                    }
                }
            }
        }
        return QStyledItemDelegate::editorEvent(event, model, option, index);
    }

    bool EntryListDelegate::helpEvent(QHelpEvent* event,
                                      QAbstractItemView* view,
                                      const QStyleOptionViewItem& option,
                                      const QModelIndex& index)
    {
        if (event && view && index.isValid()) {
            if (copyButtonRect(option.rect, CopyField::Password).contains(event->pos())) {
                QToolTip::showText(event->globalPos(), m_copyPasswordToolTip, view);
                return true;
            }
            if (hasUsername(index) && copyButtonRect(option.rect, CopyField::Username).contains(event->pos())) {
                QToolTip::showText(event->globalPos(), m_copyUsernameToolTip, view);
                return true;
            }
        }
        return QStyledItemDelegate::helpEvent(event, view, option, index);
    }
} // namespace ModernUI
