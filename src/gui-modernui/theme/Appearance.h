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

#ifndef KEEPASSXC_MODERNUI_APPEARANCE_H
#define KEEPASSXC_MODERNUI_APPEARANCE_H

#include <QColor>
#include <QHash>
#include <QList>
#include <QObject>
#include <QString>

#include <optional>

namespace ModernUI
{
    enum class Density
    {
        Compact,
        Comfortable,
        Spacious
    };

    enum class Corners
    {
        Square,
        Default,
        Round
    };

    enum class AvatarStyle
    {
        Initials,
        Icons
    };

    /// Look of tag chips: tinted background, solid color, or outline only
    enum class TagStyle
    {
        Subtle,
        Filled,
        Outline
    };

    /// Color of tags that have no color of their own
    enum class TagTint
    {
        Neutral,
        Accent
    };

    /// Areas whose background color the user can choose (Appearance panel, "Colors").
    enum class ColorRole
    {
        TopBar,
        Sidebar,
        List,
        Details,
        Cards
    };

    using ColorMap = QHash<ColorRole, QColor>;

    struct PalettePreset
    {
        QString id;
        QString name;
        ColorMap light;
        ColorMap dark;
    };

    struct AccentPreset
    {
        QString id;
        QString name;
        QColor light;
        QColor dark;
    };

    /// Emits changed() whenever the Modern appearance preferences change, so views restyle live.
    class AppearanceNotifier : public QObject
    {
        Q_OBJECT

    signals:
        void changed();
    };

    /**
     * User-customizable Modern UI appearance (Settings: Appearance panel).
     *
     * Persisted in the existing Config (GUI/Modern* keys). Only presentation: colors, spacing,
     * radii, list style and an optional local user style sheet appended to the Modern sheet.
     */
    class Appearance
    {
    public:
        static const QList<AccentPreset>& accentPresets();
        static const AccentPreset& accentPreset(const QString& id);
        /// Ready-made panel color sets; "default" clears all overrides.
        static const QList<PalettePreset>& palettePresets();
        static QList<ColorRole> colorRoles();
        static QString colorRoleName(ColorRole role);

        /// Current preferences (cached; refreshed by save() and reload()).
        static const Appearance& current();
        static void reload();
        static AppearanceNotifier* notifier();
        /// Incremented on every change; lets views skip redundant restyling.
        static int revision();

        /// Persist these preferences, make them current and notify views.
        void save() const;
        static Appearance defaults();

        // Derived metrics
        int radius(int base) const;
        int entryRowHeight() const;
        int avatarSize() const;
        int sidebarRowHeight() const;
        int controlPadding() const;
        int buttonPadding() const;
        int navPadding() const;

        /// Accent for light or dark backgrounds: a preset, or the custom "#rrggbb" color.
        QColor accentColor(bool dark) const;
        bool hasCustomAccent() const;
        /// User background for an area in light or dark mode; invalid when not customized.
        QColor panelColor(ColorRole role, bool dark) const;
        void setPanelColor(ColorRole role, bool dark, const QColor& color);
        bool hasPanelColors(bool dark) const;
        /// Id of the palette preset matching the current colors, or empty for a custom mix.
        QString matchingPalette() const;
        void applyPalette(const QString& id);

        static QString serializeColors(const ColorMap& colors);
        static ColorMap parseColors(const QString& text);

        /**
         * Loads a user style sheet: local file, at most MaxCustomStyleSheetSize bytes. Declarations that
         * could weaken password masking (lineedit-password-mask-delay) are removed. Returns an empty
         * string and sets error on failure.
         */
        static QString loadCustomStyleSheet(const QString& path, QString* error = nullptr);
        static constexpr qint64 MaxCustomStyleSheetSize = 256 * 1024;

        /**
         * Theme files (".kpxctheme"): a JSON snapshot of this appearance (accent, panel colors for light and
         * dark, density, corners, avatar style, secondary line, tag style) plus a display name. Data only: colors must
         * be "#rrggbb", names come from fixed lists, unknown keys are ignored, at most MaxThemeFileSize bytes.
         * A theme never sets the custom style sheet; the current one is kept. Text contrast is enforced by
         * Theme for any panel color, so a theme cannot hide text or warnings.
         */
        QByteArray toThemeFile(const QString& name) const;
        static std::optional<Appearance>
        fromThemeFile(const QByteArray& data, QString* name = nullptr, QString* error = nullptr);
        static constexpr qint64 MaxThemeFileSize = 64 * 1024;
        static constexpr int MaxThemeNameLength = 64;

        /**
         * Generates panel colors for light and dark from a tint: `intensity` 0 gives the neutral defaults,
         * 1 clearly tinted surfaces. The accent and the other settings are kept.
         */
        void generatePanelColors(const QColor& tint, qreal intensity);

        QString accent = QStringLiteral("emerald");
        Density density = Density::Comfortable;
        Corners corners = Corners::Default;
        AvatarStyle avatarStyle = AvatarStyle::Initials;
        bool showSecondaryLine = true;
        TagStyle tagStyle = TagStyle::Subtle;
        TagTint tagTint = TagTint::Neutral;
        QString customStyleSheet;
        ColorMap colorsLight;
        ColorMap colorsDark;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_APPEARANCE_H
