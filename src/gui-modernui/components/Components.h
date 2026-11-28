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

#ifndef KEEPASSXC_MODERNUI_COMPONENTS_H
#define KEEPASSXC_MODERNUI_COMPONENTS_H

#include <QIcon>
#include <QPixmap>
#include <QWidget>

#include "gui-modernui/theme/Theme.h"

/**
 * Modern UI helpers shared by the Qt Quick interface (icons, avatars) and the styling of the standard pages
 * that remain reachable (message banners, password generator).
 */
class Entry;
class QPainter;

namespace ModernUI
{
    QIcon themedIcon(const QString& name, const QColor& color);

    /**
     * Entry avatar: a soft tinted tile with the title's initial for entries using a built-in icon,
     * or the entry's own custom icon on a neutral tile. Expired entries get a small badge.
     * Uses only title and icon metadata (never secret fields).
     */
    void paintEntryAvatar(QPainter* painter,
                          const QRect& rect,
                          const Entry* entry,
                          const QString& title,
                          const Theme& theme);
    QPixmap
    entryAvatarPixmap(const Entry* entry, const QString& title, int size, const Theme& theme, qreal devicePixelRatio);

    /**
     * Gives every KMessageWidget under root (and root itself) the Modern look: a slim tinted card with
     * an accent edge instead of the saturated gradient bar. KMessageWidget re-applies its own style sheet on
     * every message; an event filter restores the Modern one. Text, actions and behavior are unchanged.
     */
    void styleMessageWidgets(QWidget* root);

    /**
     * Modern look for an upstream PasswordGeneratorWidget (style sheet and layout margins only; options and
     * generation are unchanged). `card` frames it as a card, for the main window page.
     */
    void stylePasswordGenerator(QWidget* generator, const Theme& theme, bool card);
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_COMPONENTS_H
