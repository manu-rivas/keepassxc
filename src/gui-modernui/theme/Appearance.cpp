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

#include "Appearance.h"

#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

#include "core/Config.h"

namespace ModernUI
{
    namespace
    {
        template <typename Enum> struct Names
        {
            QList<QPair<Enum, QString>> values;

            QString toString(Enum value) const
            {
                for (const auto& [v, name] : values) {
                    if (v == value) {
                        return name;
                    }
                }
                return values.first().second;
            }

            Enum fromString(const QString& name, Enum fallback) const
            {
                for (const auto& [v, n] : values) {
                    if (n == name) {
                        return v;
                    }
                }
                return fallback;
            }
        };

        const Names<Density> DensityNames{{{Density::Compact, QStringLiteral("compact")},
                                           {Density::Comfortable, QStringLiteral("comfortable")},
                                           {Density::Spacious, QStringLiteral("spacious")}}};
        const Names<Corners> CornerNames{{{Corners::Square, QStringLiteral("square")},
                                          {Corners::Default, QStringLiteral("default")},
                                          {Corners::Round, QStringLiteral("round")}}};
        const Names<ColorRole> RoleNames{{{ColorRole::TopBar, QStringLiteral("topbar")},
                                          {ColorRole::Sidebar, QStringLiteral("sidebar")},
                                          {ColorRole::List, QStringLiteral("list")},
                                          {ColorRole::Details, QStringLiteral("details")},
                                          {ColorRole::Cards, QStringLiteral("cards")}}};
        const Names<AvatarStyle> AvatarNames{
            {{AvatarStyle::Initials, QStringLiteral("initials")}, {AvatarStyle::Icons, QStringLiteral("icons")}}};

        Appearance& storage()
        {
            static Appearance appearance;
            return appearance;
        }

        int& revisionCounter()
        {
            static int revision = 0;
            return revision;
        }

        Appearance loadFromConfig()
        {
            Appearance a;
            const auto accent = config()->get(Config::GUI_ModernAccent).toString();
            // A custom accent is stored as "#rrggbb"; anything else must name a preset
            a.accent = QColor::isValidColorName(accent) && accent.startsWith(QLatin1Char('#'))
                           ? QColor(accent).name()
                           : Appearance::accentPreset(accent).id;
            a.density = DensityNames.fromString(config()->get(Config::GUI_ModernDensity).toString(), a.density);
            a.corners = CornerNames.fromString(config()->get(Config::GUI_ModernCorners).toString(), a.corners);
            a.avatarStyle =
                AvatarNames.fromString(config()->get(Config::GUI_ModernAvatarStyle).toString(), a.avatarStyle);
            a.showSecondaryLine = config()->get(Config::GUI_ModernShowSecondaryLine).toBool();
            a.customStyleSheet = config()->get(Config::GUI_ModernCustomStyleSheet).toString();
            a.colorsLight = Appearance::parseColors(config()->get(Config::GUI_ModernColorsLight).toString());
            a.colorsDark = Appearance::parseColors(config()->get(Config::GUI_ModernColorsDark).toString());
            return a;
        }
    } // namespace

    const QList<AccentPreset>& Appearance::accentPresets()
    {
        // Every preset keeps >= 5:1 contrast for links on the content color and for text on buttons.
        static const QList<AccentPreset> presets = {
            {QStringLiteral("emerald"), QObject::tr("Emerald"), QColor(0x0E7A57), QColor(0x3CC492)},
            {QStringLiteral("teal"), QObject::tr("Teal"), QColor(0x0F766E), QColor(0x2DD4BF)},
            {QStringLiteral("blue"), QObject::tr("Blue"), QColor(0x1D63D8), QColor(0x5AA2FF)},
            {QStringLiteral("indigo"), QObject::tr("Indigo"), QColor(0x4F46E5), QColor(0x8B93FA)},
            {QStringLiteral("violet"), QObject::tr("Violet"), QColor(0x7C3AED), QColor(0xA98BFA)},
            {QStringLiteral("pink"), QObject::tr("Pink"), QColor(0xC21D6B), QColor(0xF472B6)},
            {QStringLiteral("orange"), QObject::tr("Orange"), QColor(0xC2410C), QColor(0xFB923C)},
            {QStringLiteral("graphite"), QObject::tr("Graphite"), QColor(0x4A4F59), QColor(0xA7ADB8)},
        };
        return presets;
    }

    const AccentPreset& Appearance::accentPreset(const QString& id)
    {
        for (const auto& preset : accentPresets()) {
            if (preset.id == id) {
                return preset;
            }
        }
        return accentPresets().first();
    }

    const QList<PalettePreset>& Appearance::palettePresets()
    {
        using R = ColorRole;
        auto c = [](QRgb rgb) { return QColor(rgb); };
        // Original palettes. Text, hover, borders and selection are derived per area by Theme.
        static const QList<PalettePreset> presets = {
            {QStringLiteral("default"), QObject::tr("Default"), {}, {}},
            {QStringLiteral("sand"),
             QObject::tr("Sand"),
             {{R::TopBar, c(0xFAF7F2)},
              {R::Sidebar, c(0xF1ECE3)},
              {R::List, c(0xFAF7F2)},
              {R::Details, c(0xFFFDFA)},
              {R::Cards, c(0xF7F2EA)}},
             {{R::TopBar, c(0x1E1B17)},
              {R::Sidebar, c(0x24201B)},
              {R::List, c(0x1E1B17)},
              {R::Details, c(0x1A1714)},
              {R::Cards, c(0x26221D)}}},
            {QStringLiteral("mist"),
             QObject::tr("Mist"),
             {{R::TopBar, c(0xF6F8FB)},
              {R::Sidebar, c(0xEBF0F6)},
              {R::List, c(0xF6F8FB)},
              {R::Details, c(0xFFFFFF)},
              {R::Cards, c(0xF3F6FA)}},
             {{R::TopBar, c(0x151A21)},
              {R::Sidebar, c(0x1A2029)},
              {R::List, c(0x151A21)},
              {R::Details, c(0x11151B)},
              {R::Cards, c(0x1C232D)}}},
            {QStringLiteral("contrast"),
             QObject::tr("Dark sidebar"),
             {{R::TopBar, c(0xFFFFFF)}, {R::Sidebar, c(0x1F2125)}, {R::List, c(0xF7F7F8)}, {R::Details, c(0xFFFFFF)}},
             {{R::TopBar, c(0x111214)}, {R::Sidebar, c(0x0B0C0D)}, {R::List, c(0x17181B)}, {R::Details, c(0x1C1D20)}}},
            {QStringLiteral("forest"),
             QObject::tr("Forest"),
             {{R::TopBar, c(0xF5F8F5)},
              {R::Sidebar, c(0xE8EFE9)},
              {R::List, c(0xF5F8F5)},
              {R::Details, c(0xFFFFFF)},
              {R::Cards, c(0xF1F6F2)}},
             {{R::TopBar, c(0x131915)},
              {R::Sidebar, c(0x18201A)},
              {R::List, c(0x131915)},
              {R::Details, c(0x101511)},
              {R::Cards, c(0x1A231D)}}},
        };
        return presets;
    }

    QList<ColorRole> Appearance::colorRoles()
    {
        return {ColorRole::TopBar, ColorRole::Sidebar, ColorRole::List, ColorRole::Details, ColorRole::Cards};
    }

    QString Appearance::colorRoleName(ColorRole role)
    {
        switch (role) {
        case ColorRole::TopBar:
            return QObject::tr("Top bar");
        case ColorRole::Sidebar:
            return QObject::tr("Sidebar");
        case ColorRole::List:
            return QObject::tr("Entry list");
        case ColorRole::Details:
            return QObject::tr("Details panel");
        case ColorRole::Cards:
            return QObject::tr("Cards");
        }
        return {};
    }

    QColor Appearance::accentColor(bool dark) const
    {
        if (hasCustomAccent()) {
            return QColor(accent);
        }
        const auto& preset = accentPreset(accent);
        return dark ? preset.dark : preset.light;
    }

    bool Appearance::hasCustomAccent() const
    {
        return accent.startsWith(QLatin1Char('#')) && QColor::isValidColorName(accent);
    }

    QColor Appearance::panelColor(ColorRole role, bool dark) const
    {
        return (dark ? colorsDark : colorsLight).value(role);
    }

    void Appearance::setPanelColor(ColorRole role, bool dark, const QColor& color)
    {
        auto& map = dark ? colorsDark : colorsLight;
        if (color.isValid()) {
            map.insert(role, QColor(color.rgb())); // opaque only
        } else {
            map.remove(role);
        }
    }

    bool Appearance::hasPanelColors(bool dark) const
    {
        return !(dark ? colorsDark : colorsLight).isEmpty();
    }

    QString Appearance::matchingPalette() const
    {
        for (const auto& preset : palettePresets()) {
            if (preset.light == colorsLight && preset.dark == colorsDark) {
                return preset.id;
            }
        }
        return {};
    }

    void Appearance::applyPalette(const QString& id)
    {
        for (const auto& preset : palettePresets()) {
            if (preset.id == id) {
                colorsLight = preset.light;
                colorsDark = preset.dark;
                return;
            }
        }
    }

    QString Appearance::serializeColors(const ColorMap& colors)
    {
        QStringList parts;
        for (const auto role : colorRoles()) {
            if (colors.contains(role)) {
                parts << RoleNames.toString(role) + QLatin1Char('=') + colors.value(role).name();
            }
        }
        return parts.join(QLatin1Char(';'));
    }

    ColorMap Appearance::parseColors(const QString& text)
    {
        ColorMap colors;
        for (const auto& part : text.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
            const auto pair = part.split(QLatin1Char('='));
            if (pair.size() != 2) {
                continue;
            }
            const auto name = pair.at(0).trimmed();
            const auto value = pair.at(1).trimmed();
            const auto role = RoleNames.fromString(name, ColorRole::TopBar);
            // Unknown names and anything but "#rrggbb" are ignored
            if (RoleNames.toString(role) != name || !value.startsWith(QLatin1Char('#'))
                || !QColor::isValidColorName(value)) {
                continue;
            }
            colors.insert(role, QColor(QColor(value).rgb()));
        }
        return colors;
    }

    const Appearance& Appearance::current()
    {
        static bool loaded = false;
        if (!loaded) {
            loaded = true;
            storage() = loadFromConfig();
        }
        return storage();
    }

    void Appearance::reload()
    {
        storage() = loadFromConfig();
        ++revisionCounter();
        emit notifier() -> changed();
    }

    AppearanceNotifier* Appearance::notifier()
    {
        static auto notifier = new AppearanceNotifier();
        return notifier;
    }

    int Appearance::revision()
    {
        return revisionCounter();
    }

    void Appearance::save() const
    {
        config()->set(Config::GUI_ModernAccent, hasCustomAccent() ? QColor(accent).name() : accentPreset(accent).id);
        config()->set(Config::GUI_ModernColorsLight, serializeColors(colorsLight));
        config()->set(Config::GUI_ModernColorsDark, serializeColors(colorsDark));
        config()->set(Config::GUI_ModernDensity, DensityNames.toString(density));
        config()->set(Config::GUI_ModernCorners, CornerNames.toString(corners));
        config()->set(Config::GUI_ModernAvatarStyle, AvatarNames.toString(avatarStyle));
        config()->set(Config::GUI_ModernShowSecondaryLine, showSecondaryLine);
        config()->set(Config::GUI_ModernCustomStyleSheet, customStyleSheet);
        reload();
    }

    Appearance Appearance::defaults()
    {
        return {};
    }

    int Appearance::radius(int base) const
    {
        switch (corners) {
        case Corners::Square:
            return qMin(base, 2);
        case Corners::Round:
            return base + base / 2;
        case Corners::Default:
            break;
        }
        return base;
    }

    int Appearance::entryRowHeight() const
    {
        const int base = density == Density::Compact ? 46 : density == Density::Spacious ? 70 : 60;
        return showSecondaryLine ? base : base - 12;
    }

    int Appearance::avatarSize() const
    {
        const int base = density == Density::Compact ? 28 : density == Density::Spacious ? 42 : 36;
        return showSecondaryLine ? base : base - 6;
    }

    int Appearance::sidebarRowHeight() const
    {
        return density == Density::Compact ? 26 : density == Density::Spacious ? 34 : 30;
    }

    int Appearance::controlPadding() const
    {
        return density == Density::Compact ? 4 : density == Density::Spacious ? 9 : 7;
    }

    int Appearance::buttonPadding() const
    {
        return density == Density::Compact ? 3 : density == Density::Spacious ? 8 : 6;
    }

    int Appearance::navPadding() const
    {
        return density == Density::Compact ? 4 : density == Density::Spacious ? 9 : 7;
    }

    QString Appearance::loadCustomStyleSheet(const QString& path, QString* error)
    {
        auto fail = [error](const QString& message) {
            if (error) {
                *error = message;
            }
            return QString();
        };
        if (path.isEmpty()) {
            return {};
        }
        const QFileInfo info(path);
        if (!info.exists() || !info.isFile()) {
            return fail(QObject::tr("The style sheet file does not exist."));
        }
        if (info.size() > MaxCustomStyleSheetSize) {
            return fail(QObject::tr("The style sheet file is too large (maximum 256 KB)."));
        }
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            return fail(QObject::tr("The style sheet file could not be read."));
        }
        auto qss = QString::fromUtf8(file.read(MaxCustomStyleSheetSize));
        // A theme must never weaken password masking: drop the "show typed character" delay.
        static const QRegularExpression maskDelay(QStringLiteral("lineedit-password-mask-delay\\s*:[^;}]*;?"),
                                                  QRegularExpression::CaseInsensitiveOption);
        qss.remove(maskDelay);
        if (error) {
            error->clear();
        }
        return qss;
    }
} // namespace ModernUI
