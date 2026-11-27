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

#include "Theme.h"

#include <QApplication>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <cmath>

#include "gui-modernui/theme/Appearance.h"
#include "gui/Application.h"
#include "gui/Font.h"

// Q_INIT_RESOURCE must be used from the global namespace; resources in static libraries
// are not registered automatically.
static void initModernUiResources()
{
    Q_INIT_RESOURCE(modernui);
}

namespace ModernUI
{
    namespace
    {
        // Light palette. Text/background pairs meet WCAG AA (>= 4.5:1) on `content` and `surface`.
        ThemeColors lightColors()
        {
            ThemeColors c;
            c.sidebar = QColor(0xF5F5F7);
            c.content = QColor(0xFFFFFF);
            c.surface = QColor(0xFAFAFB);
            c.surfaceHover = QColor(0xEDEDF0);
            c.surfaceSelected = QColor(0xE0F0E8);
            c.surfaceSelectedInactive = QColor(0xEAEAED);
            c.textPrimary = QColor(0x1D1D1F);
            c.textSecondary = QColor(0x606066);
            c.textTertiary = QColor(0x6E6E73);
            c.textOnAccent = QColor(0xFFFFFF);
            c.accent = QColor(0x0E7A57);
            c.accentHover = QColor(0x0B6A4B);
            c.accentPressed = QColor(0x095A40);
            c.border = QColor(0xE6E6EA);
            c.borderStrong = QColor(0xD1D1D6);
            c.focusRing = QColor(0x0E7A57);
            c.warning = QColor(0x8A5300);
            c.warningSurface = QColor(0xFFF6E0);
            c.error = QColor(0xC0392B);
            c.errorSurface = QColor(0xFDECEA);
            c.success = QColor(0x0E7A57);
            c.cardText = c.textPrimary;
            c.cardTextSecondary = c.textSecondary;
            return c;
        }

        ThemeColors darkColors()
        {
            ThemeColors c;
            c.sidebar = QColor(0x1E1E21);
            c.content = QColor(0x161618);
            c.surface = QColor(0x1F1F23);
            c.surfaceHover = QColor(0x2A2A2F);
            c.surfaceSelected = QColor(0x183A2D);
            c.surfaceSelectedInactive = QColor(0x2C2C31);
            c.textPrimary = QColor(0xF2F2F4);
            c.textSecondary = QColor(0xA3A3AA);
            c.textTertiary = QColor(0x8E8E96);
            c.textOnAccent = QColor(0x04241A);
            c.accent = QColor(0x3CC492);
            c.accentHover = QColor(0x55D0A2);
            c.accentPressed = QColor(0x31AD80);
            c.border = QColor(0x2A2A2F);
            c.borderStrong = QColor(0x3A3A40);
            c.focusRing = QColor(0x3CC492);
            c.warning = QColor(0xF0C35A);
            c.warningSurface = QColor(0x2E2614);
            c.error = QColor(0xFF7B6E);
            c.errorSurface = QColor(0x3A1D1B);
            c.success = QColor(0x3CC492);
            c.cardText = c.textPrimary;
            c.cardTextSecondary = c.textSecondary;
            return c;
        }

        QString loadTemplate()
        {
            Theme::ensureResources();
            QFile file(QStringLiteral(":/modernui/modern.qss"));
            if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
                qWarning("Modern UI: failed to load style sheet template.");
                return {};
            }
            return QString::fromUtf8(file.readAll());
        }
    } // namespace

    Theme::Theme(bool dark, ThemeColors colors)
        : m_dark(dark)
        , m_colors(std::move(colors))
    {
    }

    void Theme::ensureResources()
    {
        static const bool initialized = [] {
            initModernUiResources();
            return true;
        }();
        Q_UNUSED(initialized)
    }

    Theme Theme::light()
    {
        return {false, lightColors()};
    }

    Theme Theme::dark()
    {
        return {true, darkColors()};
    }

    namespace
    {
        QColor blend(const QColor& a, const QColor& b, qreal t)
        {
            // t of a, (1 - t) of b
            return QColor::fromRgbF(a.redF() * t + b.redF() * (1 - t),
                                    a.greenF() * t + b.greenF() * (1 - t),
                                    a.blueF() * t + b.blueF() * (1 - t));
        }

        qreal luminance(const QColor& c)
        {
            auto channel = [](qreal v) { return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
            return 0.2126 * channel(c.redF()) + 0.7152 * channel(c.greenF()) + 0.0722 * channel(c.blueF());
        }

        qreal contrast(const QColor& a, const QColor& b)
        {
            const qreal la = luminance(a);
            const qreal lb = luminance(b);
            return (qMax(la, lb) + 0.05) / (qMin(la, lb) + 0.05);
        }

        // Dark if white text reads better than black on it
        bool isDarkColor(const QColor& c)
        {
            return contrast(c, Qt::white) > contrast(c, Qt::black);
        }

        // Moves `color` towards `target` until it reaches `minimum` contrast on `background`.
        QColor ensureContrast(const QColor& color, const QColor& background, const QColor& target, qreal minimum)
        {
            QColor result = color;
            for (int step = 1; step <= 20 && contrast(result, background) < minimum; ++step) {
                result = blend(target, color, step / 20.0);
            }
            return result;
        }

        void applyAccent(ThemeColors& colors, const QColor& accent, bool dark)
        {
            colors.accent = accent;
            colors.accentHover = dark ? accent.lighter(112) : accent.darker(115);
            colors.accentPressed = dark ? accent.darker(110) : accent.darker(130);
            colors.focusRing = accent;
            colors.surfaceSelected = blend(accent, colors.content, dark ? 0.22 : 0.13);
            // White or near-black, whichever has the higher WCAG contrast on the accent
            const QColor nearBlack(0x0B0F0D);
            colors.textOnAccent =
                contrast(accent, Qt::white) >= contrast(accent, nearBlack) ? QColor(Qt::white) : nearBlack;
        }

        /**
         * Palette for an area with a user-chosen background: text, borders, hover and selection come from
         * the light or dark base palette (whichever suits the background) and are mixed from the background,
         * then nudged until they meet WCAG contrast (4.5:1 text, 3:1 tertiary/accent glyphs).
         */
        ThemeColors deriveColors(const QColor& background,
                                 bool sidebarArea,
                                 const ThemeColors& lightBase,
                                 const ThemeColors& darkBase)
        {
            const bool dark = isDarkColor(background);
            ThemeColors c = dark ? darkBase : lightBase;
            const QColor ink = c.textPrimary;
            const QColor strongInk = dark ? QColor(Qt::white) : QColor(Qt::black);
            c.content = background;
            c.sidebar = sidebarArea ? background : blend(ink, background, 0.045);
            c.surface = blend(ink, background, dark ? 0.045 : 0.025);
            c.surfaceHover = blend(ink, background, dark ? 0.09 : 0.065);
            c.surfaceSelectedInactive = blend(ink, background, dark ? 0.12 : 0.09);
            c.border = blend(ink, background, dark ? 0.11 : 0.10);
            c.borderStrong = blend(ink, background, dark ? 0.19 : 0.18);
            c.warningSurface = blend(c.warning, background, dark ? 0.14 : 0.10);
            c.errorSurface = blend(c.error, background, dark ? 0.14 : 0.08);
            c.textPrimary = ensureContrast(c.textPrimary, background, strongInk, 7.0);
            c.textSecondary = ensureContrast(c.textSecondary, background, c.textPrimary, 4.5);
            c.textTertiary = ensureContrast(c.textTertiary, background, c.textPrimary, 4.5);
            c.warning = ensureContrast(c.warning, background, c.textPrimary, 4.5);
            c.error = ensureContrast(c.error, background, c.textPrimary, 4.5);
            c.success = ensureContrast(c.success, background, c.textPrimary, 4.5);
            c.cardText = c.textPrimary;
            c.cardTextSecondary = c.textSecondary;
            const auto& appearance = Appearance::current();
            applyAccent(c, ensureContrast(appearance.accentColor(dark), background, c.textPrimary, 4.5), dark);
            return c;
        }
    } // namespace

    Theme Theme::current()
    {
        const bool dark = kpxcApp && kpxcApp->isDarkTheme();
        ThemeColors colors = dark ? darkColors() : lightColors();
        // User accent (Appearance panel). A custom accent may be any color: keep links readable.
        QColor accent = Appearance::current().accentColor(dark);
        if (Appearance::current().hasCustomAccent()) {
            accent = ensureContrast(accent, colors.content, colors.textPrimary, 4.5);
        }
        applyAccent(colors, accent, dark);
        colors.cardText = colors.textPrimary;
        colors.cardTextSecondary = colors.textSecondary;
        return {dark, colors};
    }

    bool Theme::isPanelCustomized(ColorRole role)
    {
        const bool dark = kpxcApp && kpxcApp->isDarkTheme();
        const auto& appearance = Appearance::current();
        return appearance.panelColor(role, dark).isValid()
               || (role == ColorRole::Details && appearance.panelColor(ColorRole::Cards, dark).isValid());
    }

    Theme Theme::forPanel(ColorRole role)
    {
        Theme theme = current();
        const auto& appearance = Appearance::current();
        const QColor background = appearance.panelColor(role, theme.m_dark);
        if (background.isValid()) {
            ThemeColors light = lightColors();
            ThemeColors dark = darkColors();
            theme.m_colors = deriveColors(background, role == ColorRole::Sidebar, light, dark);
            theme.m_dark = isDarkColor(background);
        }
        if (role == ColorRole::Details) {
            // Cards: surface color plus text that reads on it
            const QColor card = appearance.panelColor(ColorRole::Cards, kpxcApp && kpxcApp->isDarkTheme());
            if (card.isValid()) {
                auto& c = theme.m_colors;
                const auto cardColors = deriveColors(card, false, lightColors(), darkColors());
                c.surface = card;
                c.cardText = cardColors.textPrimary;
                c.cardTextSecondary = cardColors.textSecondary;
            }
        }
        return theme;
    }

    qreal Theme::contrastRatio(const QColor& a, const QColor& b)
    {
        return contrast(a, b);
    }

    bool Theme::isDark() const
    {
        return m_dark;
    }

    const ThemeColors& Theme::colors() const
    {
        return m_colors;
    }

    QString Theme::styleSheet() const
    {
        static const QString qssTemplate = loadTemplate();

        const QHash<QString, QColor> tokens = {
            {"sidebar", m_colors.sidebar},
            {"content", m_colors.content},
            {"surface", m_colors.surface},
            {"surfaceHover", m_colors.surfaceHover},
            {"surfaceSelected", m_colors.surfaceSelected},
            {"surfaceSelectedInactive", m_colors.surfaceSelectedInactive},
            {"textPrimary", m_colors.textPrimary},
            {"textSecondary", m_colors.textSecondary},
            {"textTertiary", m_colors.textTertiary},
            {"textOnAccent", m_colors.textOnAccent},
            {"accent", m_colors.accent},
            {"accentHover", m_colors.accentHover},
            {"accentPressed", m_colors.accentPressed},
            {"border", m_colors.border},
            {"borderStrong", m_colors.borderStrong},
            {"focusRing", m_colors.focusRing},
            {"warning", m_colors.warning},
            {"warningSurface", m_colors.warningSurface},
            {"error", m_colors.error},
            {"errorSurface", m_colors.errorSurface},
            {"success", m_colors.success},
            {"cardText", m_colors.cardText},
            {"cardTextSecondary", m_colors.cardTextSecondary},
        };

        const auto& appearance = Appearance::current();
        QString qss = qssTemplate;
        if (!appearance.customStyleSheet.isEmpty()) {
            // User style sheet on top of the Modern one; it may use the same color tokens.
            static QString cachedPath;
            static QDateTime cachedModified;
            static QString cachedSheet;
            const QFileInfo info(appearance.customStyleSheet);
            if (cachedPath != appearance.customStyleSheet || cachedModified != info.lastModified()) {
                cachedPath = appearance.customStyleSheet;
                cachedModified = info.lastModified();
                cachedSheet = Appearance::loadCustomStyleSheet(cachedPath);
            }
            qss += QStringLiteral("\n/* ---- user style sheet ---- */\n") + cachedSheet;
        }
        static const QRegularExpression tokenPattern(QStringLiteral("@([A-Za-z]+)@"));
        QString result;
        result.reserve(qss.size());
        qsizetype last = 0;
        auto it = tokenPattern.globalMatch(qss);
        while (it.hasNext()) {
            const auto match = it.next();
            result += QStringView(qss).mid(last, match.capturedStart() - last);
            const auto color = tokens.value(match.captured(1));
            if (color.isValid()) {
                result += color.name(QColor::HexRgb);
            } else {
                qWarning("Modern UI: unknown style token @%s@", qPrintable(match.captured(1)));
                result += match.captured(0);
            }
            last = match.capturedEnd();
        }
        result += QStringView(qss).mid(last);

        // Radii and density paddings are injected as plain numbers
        auto px = [](int value) { return QStringLiteral("%1px").arg(value); };
        result.replace(QStringLiteral("$radiusSm$"), px(appearance.radius(Metrics::RadiusSm)));
        result.replace(QStringLiteral("$radiusMd$"), px(appearance.radius(Metrics::RadiusMd)));
        result.replace(QStringLiteral("$radiusLg$"), px(appearance.radius(Metrics::RadiusLg)));
        result.replace(QStringLiteral("$radiusXl$"), px(appearance.radius(16)));
        result.replace(QStringLiteral("$radiusPill$"), px(appearance.radius(10)));
        result.replace(QStringLiteral("$ctlPad$"), px(appearance.controlPadding()));
        result.replace(QStringLiteral("$btnPad$"), px(appearance.buttonPadding()));
        result.replace(QStringLiteral("$navPad$"), px(appearance.navPadding()));
        return result;
    }

    QFont Theme::font(TextStyle style)
    {
        QFont font = QApplication::font();
        const qreal base = font.pointSizeF() > 0 ? font.pointSizeF() : 13.0;

        switch (style) {
        case TextStyle::Headline:
            font.setPointSizeF(base + 7);
            font.setWeight(QFont::DemiBold);
            break;
        case TextStyle::Title:
            font.setPointSizeF(base + 2);
            font.setWeight(QFont::DemiBold);
            break;
        case TextStyle::Body:
            break;
        case TextStyle::BodyStrong:
            font.setWeight(QFont::DemiBold);
            break;
        case TextStyle::Caption:
            font.setPointSizeF(qMax<qreal>(base - 2, 9));
            break;
        case TextStyle::SectionLabel:
            font.setPointSizeF(qMax<qreal>(base - 2, 9));
            font.setWeight(QFont::DemiBold);
            font.setLetterSpacing(QFont::PercentageSpacing, 104);
            break;
        case TextStyle::Mono:
            font = Font::fixedFont();
            font.setPointSizeF(base);
            break;
        }
        return font;
    }
} // namespace ModernUI
