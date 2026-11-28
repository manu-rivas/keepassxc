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

#ifndef KEEPASSXC_MODERNUI_QUICKTHEME_H
#define KEEPASSXC_MODERNUI_QUICKTHEME_H

#include <QColor>
#include <QFont>
#include <QObject>

#include <optional>

#include "gui-modernui/theme/Appearance.h"

namespace ModernUI
{
    class Theme;

    /**
     * One panel's colors for QML (the Theme tokens plus the panel background). A value type: QML reads
     * e.g. theme.sidebar.textPrimary.
     */
    struct QuickPalette
    {
        Q_GADGET
        Q_PROPERTY(QColor background MEMBER background)
        Q_PROPERTY(bool dark MEMBER dark)
        Q_PROPERTY(QColor sidebar MEMBER sidebar)
        Q_PROPERTY(QColor content MEMBER content)
        Q_PROPERTY(QColor surface MEMBER surface)
        Q_PROPERTY(QColor surfaceHover MEMBER surfaceHover)
        Q_PROPERTY(QColor surfaceSelected MEMBER surfaceSelected)
        Q_PROPERTY(QColor surfaceSelectedInactive MEMBER surfaceSelectedInactive)
        Q_PROPERTY(QColor textPrimary MEMBER textPrimary)
        Q_PROPERTY(QColor textSecondary MEMBER textSecondary)
        Q_PROPERTY(QColor textTertiary MEMBER textTertiary)
        Q_PROPERTY(QColor textOnAccent MEMBER textOnAccent)
        Q_PROPERTY(QColor accent MEMBER accent)
        Q_PROPERTY(QColor accentHover MEMBER accentHover)
        Q_PROPERTY(QColor accentPressed MEMBER accentPressed)
        Q_PROPERTY(QColor border MEMBER border)
        Q_PROPERTY(QColor borderStrong MEMBER borderStrong)
        Q_PROPERTY(QColor focusRing MEMBER focusRing)
        Q_PROPERTY(QColor warning MEMBER warning)
        Q_PROPERTY(QColor warningSurface MEMBER warningSurface)
        Q_PROPERTY(QColor error MEMBER error)
        Q_PROPERTY(QColor errorSurface MEMBER errorSurface)
        Q_PROPERTY(QColor success MEMBER success)
        Q_PROPERTY(QColor cardText MEMBER cardText)
        Q_PROPERTY(QColor cardTextSecondary MEMBER cardTextSecondary)

    public:
        static QuickPalette fromTheme(const Theme& theme, bool sidebarBackground);

        QColor background;
        bool dark = false;
        QColor sidebar;
        QColor content;
        QColor surface;
        QColor surfaceHover;
        QColor surfaceSelected;
        QColor surfaceSelectedInactive;
        QColor textPrimary;
        QColor textSecondary;
        QColor textTertiary;
        QColor textOnAccent;
        QColor accent;
        QColor accentHover;
        QColor accentPressed;
        QColor border;
        QColor borderStrong;
        QColor focusRing;
        QColor warning;
        QColor warningSurface;
        QColor error;
        QColor errorSurface;
        QColor success;
        QColor cardText;
        QColor cardTextSecondary;
    };

    /**
     * Design tokens for the Qt Quick renderer, derived from the same Theme and Appearance as the
     * Widgets Modern UI (no second source of truth). Exposed to QML as the context property "theme".
     * Presentation data only.
     */
    class QuickTheme : public QObject
    {
        Q_OBJECT
        Q_PROPERTY(bool dark READ dark NOTIFY changed)
        // Bumped on every change; part of theme-dependent image URLs so they are rendered again
        Q_PROPERTY(int revision READ revision NOTIFY changed)
        Q_PROPERTY(ModernUI::QuickPalette main READ main NOTIFY changed)
        Q_PROPERTY(ModernUI::QuickPalette sidebar READ sidebar NOTIFY changed)
        Q_PROPERTY(ModernUI::QuickPalette list READ list NOTIFY changed)
        Q_PROPERTY(ModernUI::QuickPalette details READ details NOTIFY changed)
        Q_PROPERTY(int radiusSm READ radiusSm NOTIFY changed)
        Q_PROPERTY(int radiusMd READ radiusMd NOTIFY changed)
        Q_PROPERTY(int radiusLg READ radiusLg NOTIFY changed)
        Q_PROPERTY(int entryRowHeight READ entryRowHeight NOTIFY changed)
        Q_PROPERTY(int avatarSize READ avatarSize NOTIFY changed)
        Q_PROPERTY(int sidebarRowHeight READ sidebarRowHeight NOTIFY changed)
        Q_PROPERTY(bool showSecondaryLine READ showSecondaryLine NOTIFY changed)
        // Tag chips: "subtle" | "filled" | "outline"; tags without a color of their own use "neutral" | "accent"
        Q_PROPERTY(QString tagStyle READ tagStyle NOTIFY changed)
        Q_PROPERTY(QString tagTint READ tagTint NOTIFY changed)
        Q_PROPERTY(QFont headlineFont READ headlineFont NOTIFY changed)
        Q_PROPERTY(QFont titleFont READ titleFont NOTIFY changed)
        Q_PROPERTY(QFont bodyFont READ bodyFont NOTIFY changed)
        Q_PROPERTY(QFont bodyStrongFont READ bodyStrongFont NOTIFY changed)
        Q_PROPERTY(QFont captionFont READ captionFont NOTIFY changed)
        Q_PROPERTY(QFont sectionFont READ sectionFont NOTIFY changed)
        Q_PROPERTY(QFont monoFont READ monoFont NOTIFY changed)

    public:
        explicit QuickTheme(QObject* parent = nullptr);

        // Re-reads Theme::current() and the Appearance settings
        void refresh();
        // A theme of its own instead of the application's: the style of one database (QuickDatabaseStyle.h).
        // No appearance: the application's; dark not set: as the application.
        void setOverride(const std::optional<Appearance>& appearance, std::optional<bool> dark);
        const Appearance& appearance() const;

        bool dark() const;
        int revision() const;
        QuickPalette main() const;
        QuickPalette sidebar() const;
        QuickPalette list() const;
        QuickPalette details() const;
        int radiusSm() const;
        int radiusMd() const;
        int radiusLg() const;
        int entryRowHeight() const;
        int avatarSize() const;
        int sidebarRowHeight() const;
        bool showSecondaryLine() const;
        QString tagStyle() const;
        QString tagTint() const;
        QFont headlineFont() const;
        QFont titleFont() const;
        QFont bodyFont() const;
        QFont bodyStrongFont() const;
        QFont captionFont() const;
        QFont sectionFont() const;
        QFont monoFont() const;

    signals:
        void changed();

    private:
        std::optional<Appearance> m_appearance;
        std::optional<bool> m_darkOverride;
        bool m_dark = false;
        int m_revision = 0;
        QuickPalette m_main;
        QuickPalette m_sidebar;
        QuickPalette m_list;
        QuickPalette m_details;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_QUICKTHEME_H
