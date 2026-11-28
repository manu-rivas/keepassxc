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

#ifndef KEEPASSXC_MODERNUI_THEME_H
#define KEEPASSXC_MODERNUI_THEME_H

#include <QColor>
#include <QFont>
#include <QString>
#include <optional>

#include "gui-modernui/theme/Appearance.h"

/**
 * Modern UI design tokens.
 *
 * Single source of truth for colors, typography, spacing, radii and sizes.
 * Colors are applied through a generated style sheet scoped to Modern UI
 * widgets only; the Classic UI is never affected.
 */
namespace ModernUI
{
    struct ThemeColors
    {
        // Backgrounds
        QColor sidebar;
        QColor content;
        // Surfaces
        QColor surface;
        QColor surfaceHover;
        QColor surfaceSelected;
        QColor surfaceSelectedInactive;
        // Text
        QColor textPrimary;
        QColor textSecondary;
        QColor textTertiary;
        QColor textOnAccent;
        // Accent
        QColor accent;
        QColor accentHover;
        QColor accentPressed;
        // Borders and focus
        QColor border;
        QColor borderStrong;
        QColor focusRing;
        // Status
        QColor warning;
        QColor warningSurface;
        QColor error;
        QColor errorSurface;
        QColor success;
        // Text inside cards (differs from textPrimary only when the user picks a card color)
        QColor cardText;
        QColor cardTextSecondary;
    };

    namespace Metrics
    {
        // 4-pt spacing scale
        constexpr int SpaceXs = 4;
        constexpr int SpaceSm = 8;
        constexpr int SpaceMd = 12;
        constexpr int SpaceLg = 16;
        constexpr int SpaceXl = 24;
        constexpr int SpaceXxl = 32;
        // Corner radii
        constexpr int RadiusSm = 6;
        constexpr int RadiusMd = 8;
        constexpr int RadiusLg = 12;
        // Icon sizes
        constexpr int IconSm = 16;
        constexpr int IconMd = 20;
        constexpr int IconLg = 32;
        constexpr int IconXl = 48;
        // Component dimensions
        constexpr int SidebarWidth = 240;
        constexpr int SidebarMinWidth = 180;
        constexpr int EntryListWidth = 340;
        constexpr int EntryListMinWidth = 240;
        constexpr int DetailsMinWidth = 320;
        constexpr int EntryRowMinHeight = 60;
        constexpr int HeaderHeight = 48;
    } // namespace Metrics

    enum class TextStyle
    {
        Headline, // entry title in the details panel
        Title, // column titles
        Body,
        BodyStrong,
        Caption, // field labels, secondary lines
        SectionLabel, // uppercase sidebar section headers
        Mono // passwords, TOTP codes
    };

    class Theme
    {
    public:
        // Theme matching the current application appearance (light/dark).
        static Theme current();
        /// The theme of a given appearance in light or dark, whatever the application uses right now
        /// (a database can carry its own style, see QuickDatabaseStyle.h)
        static Theme current(const Appearance& appearance, bool dark);
        static Theme forPanel(ColorRole role, const Appearance& appearance, bool dark);
        /// Light or dark as the application is (or is about to be, see setPreviewDark)
        static bool applicationDark();
        /// Light or dark as it is about to be, ahead of Application::applyTheme(). That call restyles every
        /// widget of the application and blocks for a moment; with this the Qt Quick scene is repainted in the
        /// new theme first, so the switch is visible at once. Cleared (nullopt) when the application caught up.
        static void setPreviewDark(std::optional<bool> dark);
        static Theme light();
        static Theme dark();
        /// Current theme adapted to the user's color for one area (Appearance panel). Text, hover,
        /// border, selection and accent are derived from that background so contrast stays readable.
        /// Equals current() when the area is not customized.
        static Theme forPanel(ColorRole role);
        /// True when the user customized this area (or, for Details, its cards) in the current mode.
        static bool isPanelCustomized(ColorRole role);

        // Registers the Modern UI Qt resources (style sheet template, icons). Idempotent.
        static void ensureResources();

        bool isDark() const;
        const ThemeColors& colors() const;

        // Style sheet for Modern UI widgets with all tokens resolved.
        QString styleSheet() const;

        // Fonts are derived from the application font, so they follow the
        // system font and the GUI/FontSizeOffset preference.
        static QFont font(TextStyle style);
        // WCAG contrast ratio between two colors (1 to 21)
        static qreal contrastRatio(const QColor& a, const QColor& b);

    private:
        Theme(bool dark, ThemeColors colors);

        bool m_dark;
        ThemeColors m_colors;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_THEME_H
