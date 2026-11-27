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
#include <QJsonDocument>
#include <QJsonObject>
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
        const Names<TagStyle> TagStyleNames{{{TagStyle::Subtle, QStringLiteral("subtle")},
                                             {TagStyle::Filled, QStringLiteral("filled")},
                                             {TagStyle::Outline, QStringLiteral("outline")}}};
        const Names<TagTint> TagTintNames{
            {{TagTint::Neutral, QStringLiteral("neutral")}, {TagTint::Accent, QStringLiteral("accent")}}};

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
            a.tagStyle = TagStyleNames.fromString(config()->get(Config::GUI_ModernTagStyle).toString(), a.tagStyle);
            a.tagTint = TagTintNames.fromString(config()->get(Config::GUI_ModernTagTint).toString(), a.tagTint);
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
        config()->set(Config::GUI_ModernTagStyle, TagStyleNames.toString(tagStyle));
        config()->set(Config::GUI_ModernTagTint, TagTintNames.toString(tagTint));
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
    namespace
    {
        const QString ThemeFormat = QStringLiteral("keepassxc-modern-theme");
        constexpr int ThemeVersion = 1;
        const QRegularExpression HexColor(QStringLiteral("^#[0-9a-fA-F]{6}$"));

        QJsonObject colorsToJson(const ColorMap& colors)
        {
            QJsonObject object;
            for (const auto role : Appearance::colorRoles()) {
                if (colors.contains(role)) {
                    object.insert(RoleNames.toString(role), colors.value(role).name());
                }
            }
            return object;
        }

        ColorMap colorsFromJson(const QJsonObject& object)
        {
            ColorMap colors;
            for (const auto role : Appearance::colorRoles()) {
                const auto value = object.value(RoleNames.toString(role)).toString();
                if (HexColor.match(value).hasMatch()) {
                    colors.insert(role, QColor(value));
                }
            }
            return colors;
        }

        template <typename Enum>
        Enum enumFromJson(const QJsonObject& object, const char* key, const Names<Enum>& names, Enum fallback)
        {
            return names.fromString(object.value(QLatin1String(key)).toString(), fallback);
        }
    } // namespace

    QByteArray Appearance::toThemeFile(const QString& name) const
    {
        QJsonObject object;
        object.insert(QStringLiteral("format"), ThemeFormat);
        object.insert(QStringLiteral("version"), ThemeVersion);
        object.insert(QStringLiteral("name"), name.left(MaxThemeNameLength));
        object.insert(QStringLiteral("accent"), hasCustomAccent() ? QColor(accent).name() : accentPreset(accent).id);
        object.insert(QStringLiteral("density"), DensityNames.toString(density));
        object.insert(QStringLiteral("corners"), CornerNames.toString(corners));
        object.insert(QStringLiteral("avatars"), AvatarNames.toString(avatarStyle));
        object.insert(QStringLiteral("secondaryLine"), showSecondaryLine);
        object.insert(QStringLiteral("tagStyle"), TagStyleNames.toString(tagStyle));
        object.insert(QStringLiteral("tagTint"), TagTintNames.toString(tagTint));
        object.insert(QStringLiteral("light"), colorsToJson(colorsLight));
        object.insert(QStringLiteral("dark"), colorsToJson(colorsDark));
        return QJsonDocument(object).toJson(QJsonDocument::Indented);
    }

    std::optional<Appearance> Appearance::fromThemeFile(const QByteArray& data, QString* name, QString* error)
    {
        auto fail = [error](const QString& message) -> std::optional<Appearance> {
            if (error) {
                *error = message;
            }
            return std::nullopt;
        };
        if (data.size() > MaxThemeFileSize) {
            return fail(QObject::tr("The theme file is too large."));
        }
        QJsonParseError parseError;
        const auto document = QJsonDocument::fromJson(data, &parseError);
        if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
            return fail(QObject::tr("The file is not a valid theme."));
        }
        const auto object = document.object();
        if (object.value(QStringLiteral("format")).toString() != ThemeFormat) {
            return fail(QObject::tr("The file is not a KeePassXC theme."));
        }
        if (object.value(QStringLiteral("version")).toInt() != ThemeVersion) {
            return fail(QObject::tr("This theme was made for a different version of KeePassXC."));
        }

        Appearance appearance = current(); // keeps the custom style sheet (a theme never sets it)
        const auto accentValue = object.value(QStringLiteral("accent")).toString();
        if (HexColor.match(accentValue).hasMatch()) {
            appearance.accent = accentValue.toLower();
        } else {
            appearance.accent = accentPreset(accentValue).id; // unknown ids fall back to the default accent
        }
        appearance.density = enumFromJson(object, "density", DensityNames, Density::Comfortable);
        appearance.corners = enumFromJson(object, "corners", CornerNames, Corners::Default);
        appearance.avatarStyle = enumFromJson(object, "avatars", AvatarNames, AvatarStyle::Initials);
        appearance.showSecondaryLine = object.value(QStringLiteral("secondaryLine")).toBool(true);
        appearance.tagStyle = enumFromJson(object, "tagStyle", TagStyleNames, TagStyle::Subtle);
        appearance.tagTint = enumFromJson(object, "tagTint", TagTintNames, TagTint::Neutral);
        appearance.colorsLight = colorsFromJson(object.value(QStringLiteral("light")).toObject());
        appearance.colorsDark = colorsFromJson(object.value(QStringLiteral("dark")).toObject());
        if (name) {
            // Plain text, one line, bounded
            *name = object.value(QStringLiteral("name")).toString().simplified().left(MaxThemeNameLength);
        }
        return appearance;
    }

    void Appearance::generatePanelColors(const QColor& tint, qreal intensity)
    {
        const qreal k = qBound(0.0, intensity, 1.0);
        const qreal hue = tint.isValid() && tint.hslHueF() >= 0 ? tint.hslHueF() : 0.0;
        auto hsl = [hue](qreal saturation, qreal lightness) { return QColor::fromHslF(hue, saturation, lightness); };
        // Lightness ladders follow the built-in palettes (sidebar < cards < content in light, reversed in dark)
        colorsLight = {{ColorRole::TopBar, hsl(0.30 * k, 0.975 - 0.02 * k)},
                       {ColorRole::Sidebar, hsl(0.32 * k, 0.958 - 0.03 * k)},
                       {ColorRole::List, hsl(0.25 * k, 0.995 - 0.015 * k)},
                       {ColorRole::Details, hsl(0.22 * k, 1.0 - 0.012 * k)},
                       {ColorRole::Cards, hsl(0.28 * k, 0.978 - 0.02 * k)}};
        colorsDark = {{ColorRole::TopBar, hsl(0.22 * k, 0.11 + 0.02 * k)},
                      {ColorRole::Sidebar, hsl(0.24 * k, 0.12 + 0.025 * k)},
                      {ColorRole::List, hsl(0.20 * k, 0.088 + 0.02 * k)},
                      {ColorRole::Details, hsl(0.18 * k, 0.082 + 0.018 * k)},
                      {ColorRole::Cards, hsl(0.22 * k, 0.13 + 0.025 * k)}};
        for (auto* map : {&colorsLight, &colorsDark}) {
            for (auto it = map->begin(); it != map->end(); ++it) {
                it.value() = QColor(it.value().rgb()); // opaque, as stored
            }
        }
    }
} // namespace ModernUI
