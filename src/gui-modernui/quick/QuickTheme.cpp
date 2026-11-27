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

#include "QuickTheme.h"

#include "gui-modernui/theme/Appearance.h"
#include "gui-modernui/theme/Theme.h"

namespace ModernUI
{
    QuickPalette QuickPalette::fromTheme(const Theme& theme, bool sidebarBackground)
    {
        const auto& colors = theme.colors();
        QuickPalette palette;
        palette.background = sidebarBackground ? colors.sidebar : colors.content;
        palette.dark = theme.isDark();
        palette.sidebar = colors.sidebar;
        palette.content = colors.content;
        palette.surface = colors.surface;
        palette.surfaceHover = colors.surfaceHover;
        palette.surfaceSelected = colors.surfaceSelected;
        palette.surfaceSelectedInactive = colors.surfaceSelectedInactive;
        palette.textPrimary = colors.textPrimary;
        palette.textSecondary = colors.textSecondary;
        palette.textTertiary = colors.textTertiary;
        palette.textOnAccent = colors.textOnAccent;
        palette.accent = colors.accent;
        palette.accentHover = colors.accentHover;
        palette.accentPressed = colors.accentPressed;
        palette.border = colors.border;
        palette.borderStrong = colors.borderStrong;
        palette.focusRing = colors.focusRing;
        palette.warning = colors.warning;
        palette.warningSurface = colors.warningSurface;
        palette.error = colors.error;
        palette.errorSurface = colors.errorSurface;
        palette.success = colors.success;
        palette.cardText = colors.cardText;
        palette.cardTextSecondary = colors.cardTextSecondary;
        return palette;
    }

    QuickTheme::QuickTheme(QObject* parent)
        : QObject(parent)
    {
        connect(Appearance::notifier(), &AppearanceNotifier::changed, this, &QuickTheme::refresh);
        refresh();
    }

    void QuickTheme::refresh()
    {
        const auto theme = Theme::current();
        m_dark = theme.isDark();
        m_main = QuickPalette::fromTheme(theme, false);
        // Panel colors customized in the Appearance panel get their derived theme (as in the Widgets UI)
        m_sidebar = QuickPalette::fromTheme(Theme::forPanel(ColorRole::Sidebar), true);
        m_list = QuickPalette::fromTheme(Theme::forPanel(ColorRole::List), false);
        m_details = QuickPalette::fromTheme(Theme::forPanel(ColorRole::Details), false);
        ++m_revision;
        emit changed();
    }

    bool QuickTheme::dark() const
    {
        return m_dark;
    }

    int QuickTheme::revision() const
    {
        return m_revision;
    }

    QuickPalette QuickTheme::main() const
    {
        return m_main;
    }

    QuickPalette QuickTheme::sidebar() const
    {
        return m_sidebar;
    }

    QuickPalette QuickTheme::list() const
    {
        return m_list;
    }

    QuickPalette QuickTheme::details() const
    {
        return m_details;
    }

    int QuickTheme::radiusSm() const
    {
        return Appearance::current().radius(Metrics::RadiusSm);
    }

    int QuickTheme::radiusMd() const
    {
        return Appearance::current().radius(Metrics::RadiusMd);
    }

    int QuickTheme::radiusLg() const
    {
        return Appearance::current().radius(Metrics::RadiusLg);
    }

    int QuickTheme::entryRowHeight() const
    {
        return Appearance::current().entryRowHeight();
    }

    int QuickTheme::avatarSize() const
    {
        return Appearance::current().avatarSize();
    }

    int QuickTheme::sidebarRowHeight() const
    {
        return Appearance::current().sidebarRowHeight();
    }

    bool QuickTheme::showSecondaryLine() const
    {
        return Appearance::current().showSecondaryLine;
    }

    QString QuickTheme::tagStyle() const
    {
        switch (Appearance::current().tagStyle) {
        case TagStyle::Filled:
            return QStringLiteral("filled");
        case TagStyle::Outline:
            return QStringLiteral("outline");
        default:
            return QStringLiteral("subtle");
        }
    }

    QString QuickTheme::tagTint() const
    {
        return Appearance::current().tagTint == TagTint::Accent ? QStringLiteral("accent") : QStringLiteral("neutral");
    }

    QFont QuickTheme::headlineFont() const
    {
        return Theme::font(TextStyle::Headline);
    }

    QFont QuickTheme::titleFont() const
    {
        return Theme::font(TextStyle::Title);
    }

    QFont QuickTheme::bodyFont() const
    {
        return Theme::font(TextStyle::Body);
    }

    QFont QuickTheme::bodyStrongFont() const
    {
        return Theme::font(TextStyle::BodyStrong);
    }

    QFont QuickTheme::captionFont() const
    {
        return Theme::font(TextStyle::Caption);
    }

    QFont QuickTheme::sectionFont() const
    {
        return Theme::font(TextStyle::SectionLabel);
    }

    QFont QuickTheme::monoFont() const
    {
        return Theme::font(TextStyle::Mono);
    }
} // namespace ModernUI
