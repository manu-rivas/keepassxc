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

#include "QuickThemeEditor.h"

#include "QuickDatabaseStyle.h"
#include "QuickSession.h"
#include "core/Database.h"
#include "gui/DatabaseWidget.h"

#include <QAction>
#include <QColorDialog>
#include <QTimer>

#include "QuickDatabaseView.h"
#include "QuickTheme.h"
#include "core/Config.h"
#include "gui-modernui/theme/Appearance.h"
#include "gui-modernui/theme/Theme.h"
#include "gui-modernui/theme/ThemeFiles.h"
#include "gui/Application.h"
#include "gui/osutils/OSUtils.h"

namespace ModernUI
{
    namespace
    {
        // Time for the scene to put a frame in the new theme on screen before the application restyles itself
        constexpr int ThemeSwitchDelayMs = 60;

        const QHash<QString, ColorRole> AreaRoles = {{QStringLiteral("topbar"), ColorRole::TopBar},
                                                     {QStringLiteral("sidebar"), ColorRole::Sidebar},
                                                     {QStringLiteral("list"), ColorRole::List},
                                                     {QStringLiteral("details"), ColorRole::Details},
                                                     {QStringLiteral("cards"), ColorRole::Cards}};

        QString areaId(ColorRole role)
        {
            return AreaRoles.key(role);
        }

        template <typename Enum> QString enumName(Enum value, const QList<QPair<Enum, QString>>& names)
        {
            for (const auto& [v, name] : names) {
                if (v == value) {
                    return name;
                }
            }
            return names.first().second;
        }

        const QList<QPair<Density, QString>> DensityIds = {{Density::Compact, QStringLiteral("compact")},
                                                           {Density::Comfortable, QStringLiteral("comfortable")},
                                                           {Density::Spacious, QStringLiteral("spacious")}};
        const QList<QPair<Corners, QString>> CornerIds = {{Corners::Square, QStringLiteral("square")},
                                                          {Corners::Default, QStringLiteral("default")},
                                                          {Corners::Round, QStringLiteral("round")}};
        const QList<QPair<AvatarStyle, QString>> AvatarIds = {{AvatarStyle::Initials, QStringLiteral("initials")},
                                                              {AvatarStyle::Icons, QStringLiteral("icons")}};
        const QList<QPair<TagStyle, QString>> TagStyleIds = {{TagStyle::Subtle, QStringLiteral("subtle")},
                                                             {TagStyle::Filled, QStringLiteral("filled")},
                                                             {TagStyle::Outline, QStringLiteral("outline")}};
        const QList<QPair<TagTint, QString>> TagTintIds = {{TagTint::Neutral, QStringLiteral("neutral")},
                                                           {TagTint::Accent, QStringLiteral("accent")}};

        template <typename Enum> Enum enumValue(const QString& name, const QList<QPair<Enum, QString>>& names)
        {
            for (const auto& [v, n] : names) {
                if (n == name) {
                    return v;
                }
            }
            return names.first().first;
        }
    } // namespace

    QuickThemeEditor::QuickThemeEditor(QWidget* host, QObject* parent)
        : QObject(parent)
        , m_host(host)
        , m_themeName(tr("My theme"))
    {
        connect(Appearance::notifier(), &AppearanceNotifier::changed, this, &QuickThemeEditor::changed);
        // The application theme can also change from View > Theme or the system
        connect(QuickDatabaseView::sharedTheme(), &QuickTheme::changed, this, &QuickThemeEditor::changed);
        // host is the database widget when the page is opened from a database
        m_dbWidget = qobject_cast<DatabaseWidget*>(host);
        if (m_dbWidget) {
            connect(m_dbWidget, &DatabaseWidget::databaseModified, this, &QuickThemeEditor::changed);
        }
        // A database with a style of its own opens on it
        m_databaseScope = databaseHasStyle();
    }

    template <typename F> void QuickThemeEditor::update(F&& change)
    {
        Appearance appearance = working();
        change(appearance);
        if (m_databaseScope && database()) {
            // Only this database: kept in the file, picked up by its view (QuickDatabaseView)
            auto style = DatabaseStyle::read(database());
            style.appearance = appearance;
            DatabaseStyle::write(database(), style);
            emit changed();
        } else {
            appearance.save(); // applies everywhere and emits Appearance::notifier()->changed()
        }
        setMessage({});
    }

    QSharedPointer<Database> QuickThemeEditor::database() const
    {
        return m_dbWidget && !m_dbWidget->isLocked() ? m_dbWidget->database() : QSharedPointer<Database>();
    }

    // What is being edited: the style of this database, or the appearance of the application
    Appearance QuickThemeEditor::working() const
    {
        if (m_databaseScope && database()) {
            if (const auto style = DatabaseStyle::read(database()); style.appearance) {
                return *style.appearance;
            }
        }
        return Appearance::current();
    }

    bool QuickThemeEditor::databaseAvailable() const
    {
        return !database().isNull();
    }

    bool QuickThemeEditor::databaseScope() const
    {
        return m_databaseScope && databaseAvailable();
    }

    void QuickThemeEditor::setDatabaseScope(bool scope)
    {
        if (scope != m_databaseScope) {
            m_databaseScope = scope;
            setMessage({});
            emit changed();
        }
    }

    bool QuickThemeEditor::databaseHasStyle() const
    {
        return database() && DatabaseStyle::read(database()).isSet();
    }

    void QuickThemeEditor::removeDatabaseStyle()
    {
        if (database()) {
            DatabaseStyle::write(database(), DatabaseStyle());
            setMessage(tr("This database uses the application's appearance again."));
            emit changed();
        }
    }

    bool QuickThemeEditor::appIsDark() const
    {
        if (m_databaseScope && database()) {
            const auto mode = DatabaseStyle::read(database()).mode;
            if (mode != QLatin1String("auto")) {
                return mode == QLatin1String("dark");
            }
        }
        // Follows a light/dark choice that is still being applied (see setMode)
        return Theme::current().isDark();
    }

    QVariantList QuickThemeEditor::accentPresets() const
    {
        QVariantList list;
        for (const auto& preset : Appearance::accentPresets()) {
            list << QVariantMap{{QStringLiteral("id"), preset.id},
                                {QStringLiteral("name"), preset.name},
                                {QStringLiteral("color"), appIsDark() ? preset.dark : preset.light}};
        }
        return list;
    }

    QVariantList QuickThemeEditor::palettePresets() const
    {
        QVariantList list;
        const bool dark = appIsDark();
        for (const auto& preset : Appearance::palettePresets()) {
            const auto& colors = dark ? preset.dark : preset.light;
            QVariantList swatches;
            // Areas the preset leaves alone show the base theme's color
            const auto base = (dark ? Theme::dark() : Theme::light()).colors();
            const QHash<ColorRole, QColor> fallback = {{ColorRole::Sidebar, base.sidebar},
                                                       {ColorRole::List, base.content},
                                                       {ColorRole::Details, base.content},
                                                       {ColorRole::Cards, base.surface}};
            for (const auto role : {ColorRole::Sidebar, ColorRole::List, ColorRole::Details, ColorRole::Cards}) {
                swatches << colors.value(role, fallback.value(role));
            }
            list << QVariantMap{{QStringLiteral("id"), preset.id},
                                {QStringLiteral("name"), preset.name},
                                {QStringLiteral("swatches"), swatches}};
        }
        return list;
    }

    QVariantList QuickThemeEditor::areas() const
    {
        QVariantList list;
        const auto appearance = working();
        const bool dark = appIsDark();
        for (const auto role : Appearance::colorRoles()) {
            const QColor custom = appearance.panelColor(role, dark);
            const auto theme = Theme::forPanel(role == ColorRole::Cards ? ColorRole::Details : role, appearance, dark);
            const QColor shown = custom.isValid()             ? custom
                                 : role == ColorRole::Cards   ? theme.colors().surface
                                 : role == ColorRole::Sidebar ? theme.colors().sidebar
                                                              : theme.colors().content;
            list << QVariantMap{{QStringLiteral("id"), areaId(role)},
                                {QStringLiteral("name"), Appearance::colorRoleName(role)},
                                {QStringLiteral("color"), shown},
                                {QStringLiteral("custom"), custom.isValid()}};
        }
        return list;
    }

    QVariantList QuickThemeEditor::contrast() const
    {
        // WCAG checks of the colors actually in use: 4.5:1 for text, 3:1 for icons and controls
        QVariantList list;
        auto add = [&list](const QString& label, const QColor& fg, const QColor& bg, qreal minimum) {
            const qreal ratio = Theme::contrastRatio(fg, bg);
            list << QVariantMap{{QStringLiteral("label"), label},
                                {QStringLiteral("ratio"), ratio},
                                {QStringLiteral("minimum"), minimum},
                                {QStringLiteral("pass"), ratio >= minimum},
                                {QStringLiteral("foreground"), fg},
                                {QStringLiteral("background"), bg}};
        };
        const auto sidebar = Theme::forPanel(ColorRole::Sidebar, working(), appIsDark()).colors();
        const auto entries = Theme::forPanel(ColorRole::List, working(), appIsDark()).colors();
        const auto details = Theme::forPanel(ColorRole::Details, working(), appIsDark()).colors();
        add(tr("Sidebar text"), sidebar.textPrimary, sidebar.sidebar, 4.5);
        add(tr("Entry list text"), entries.textPrimary, entries.content, 4.5);
        add(tr("Secondary text"), entries.textSecondary, entries.content, 4.5);
        add(tr("Card text"), details.cardText, details.surface, 4.5);
        add(tr("Links and accent"), details.accent, details.content, 4.5);
        add(tr("Text on accent buttons"), details.textOnAccent, details.accent, 4.5);
        add(tr("Warnings"), details.warning, details.content, 3.0);
        return list;
    }

    QString QuickThemeEditor::accent() const
    {
        return working().accent;
    }

    QColor QuickThemeEditor::accentColor() const
    {
        return working().accentColor(appIsDark());
    }

    bool QuickThemeEditor::customAccent() const
    {
        return working().hasCustomAccent();
    }

    QString QuickThemeEditor::palette() const
    {
        return working().matchingPalette();
    }

    QString QuickThemeEditor::density() const
    {
        return enumName(working().density, DensityIds);
    }

    QString QuickThemeEditor::corners() const
    {
        return enumName(working().corners, CornerIds);
    }

    QString QuickThemeEditor::avatarStyle() const
    {
        return enumName(working().avatarStyle, AvatarIds);
    }

    bool QuickThemeEditor::secondaryLine() const
    {
        return working().showSecondaryLine;
    }

    QString QuickThemeEditor::tagStyle() const
    {
        return enumName(working().tagStyle, TagStyleIds);
    }

    QString QuickThemeEditor::tagTint() const
    {
        return enumName(working().tagTint, TagTintIds);
    }

    bool QuickThemeEditor::editingDark() const
    {
        return appIsDark();
    }

    QString QuickThemeEditor::mode() const
    {
        if (m_databaseScope && database()) {
            return DatabaseStyle::read(database()).mode;
        }
        if (!m_pendingMode.isEmpty()) {
            return m_pendingMode;
        }
        const auto theme = config()->get(Config::GUI_ApplicationTheme).toString();
        return theme == QLatin1String("light") || theme == QLatin1String("dark") ? theme : QStringLiteral("auto");
    }

    QString QuickThemeEditor::themeName() const
    {
        return m_themeName;
    }

    void QuickThemeEditor::setThemeName(const QString& name)
    {
        const auto cleaned = name.left(Appearance::MaxThemeNameLength);
        if (cleaned != m_themeName) {
            m_themeName = cleaned;
            emit themeNameChanged();
        }
    }

    QString QuickThemeEditor::message() const
    {
        return m_message;
    }

    void QuickThemeEditor::setMessage(const QString& message)
    {
        if (m_message != message) {
            m_message = message;
            emit messageChanged();
        }
    }

    void QuickThemeEditor::setAccent(const QString& id)
    {
        update([&id](Appearance& a) { a.accent = Appearance::accentPreset(id).id; });
    }

    void QuickThemeEditor::setCustomAccent(const QColor& color)
    {
        if (color.isValid()) {
            update([&color](Appearance& a) { a.accent = QColor(color.rgb()).name(); });
        }
    }

    void QuickThemeEditor::applyPalette(const QString& id)
    {
        update([&id](Appearance& a) {
            if (id.isEmpty()) {
                a.colorsLight.clear();
                a.colorsDark.clear();
            } else {
                a.applyPalette(id);
            }
        });
    }

    void QuickThemeEditor::generate(const QColor& tint, qreal intensity)
    {
        update([&](Appearance& a) { a.generatePanelColors(tint, intensity); });
    }

    void QuickThemeEditor::setAreaColor(const QString& area, const QColor& color)
    {
        if (!AreaRoles.contains(area) || !color.isValid()) {
            return;
        }
        const bool dark = appIsDark();
        update([&](Appearance& a) { a.setPanelColor(AreaRoles.value(area), dark, color); });
    }

    void QuickThemeEditor::resetArea(const QString& area)
    {
        if (!AreaRoles.contains(area)) {
            return;
        }
        const bool dark = appIsDark();
        update([&](Appearance& a) { a.setPanelColor(AreaRoles.value(area), dark, QColor()); });
    }

    void QuickThemeEditor::setDensity(const QString& density)
    {
        update([&](Appearance& a) { a.density = enumValue(density, DensityIds); });
    }

    void QuickThemeEditor::setCorners(const QString& corners)
    {
        update([&](Appearance& a) { a.corners = enumValue(corners, CornerIds); });
    }

    void QuickThemeEditor::setAvatarStyle(const QString& style)
    {
        update([&](Appearance& a) { a.avatarStyle = enumValue(style, AvatarIds); });
    }

    void QuickThemeEditor::setSecondaryLine(bool show)
    {
        update([show](Appearance& a) { a.showSecondaryLine = show; });
    }

    void QuickThemeEditor::setTagStyle(const QString& style)
    {
        update([&](Appearance& a) { a.tagStyle = enumValue(style, TagStyleIds); });
    }

    void QuickThemeEditor::setTagTint(const QString& tint)
    {
        update([&](Appearance& a) { a.tagTint = enumValue(tint, TagTintIds); });
    }

    void QuickThemeEditor::setMode(const QString& theme)
    {
        // The existing View > Theme action stores the setting, applies it and keeps the menu in sync
        static const QHash<QString, QString> actions = {{QStringLiteral("auto"), QStringLiteral("actionThemeAuto")},
                                                        {QStringLiteral("light"), QStringLiteral("actionThemeLight")},
                                                        {QStringLiteral("dark"), QStringLiteral("actionThemeDark")}};
        if (!actions.contains(theme) || mode() == theme) {
            return;
        }
        if (m_databaseScope && database()) {
            // Light or dark for this database only: nothing of the application changes
            auto style = DatabaseStyle::read(database());
            style.mode = theme;
            DatabaseStyle::write(database(), style);
            emit changed();
            return;
        }
        // Application::applyTheme() restyles every widget of the application, the Classic ones behind this
        // interface included, and blocks for the better part of a second. Paint the Qt Quick scene in the new
        // theme first and run that call once the frame is on screen, so the click answers at once.
        m_pendingMode = theme;
        const bool dark = theme == QLatin1String("auto") ? osUtils->isDarkMode() : theme == QLatin1String("dark");
        Theme::setPreviewDark(dark);
        QuickDatabaseView::refreshTheme();
        emit changed();
        QTimer::singleShot(ThemeSwitchDelayMs, this, [this, theme] {
            if (m_pendingMode != theme) {
                // Another choice was made meanwhile; its own timer applies it
                return;
            }
            auto window = m_host ? m_host->window() : nullptr;
            auto action = window ? window->findChild<QAction*>(actions.value(theme)) : nullptr;
            if (action) {
                action->trigger();
            } else if (kpxcApp) {
                config()->set(Config::GUI_ApplicationTheme, theme);
                kpxcApp->applyTheme();
            }
            m_pendingMode.clear();
            Theme::setPreviewDark(std::nullopt);
            QuickDatabaseView::refreshTheme();
            emit changed();
        });
    }

    QColor QuickThemeEditor::pickColor(const QColor& initial, const QString& title)
    {
        // Closed while one of the dialogs below was open (lock, reload, another page): stop there
        SessionCall call(this);
        const auto color = QColorDialog::getColor(initial, m_host, title);
        return call.abandoned() ? QColor() : color;
    }

    void QuickThemeEditor::importTheme()
    {
        // Closed while the dialog below was open (lock, another page): stop there
        SessionCall call(this);
        QString name;
        const bool imported = ThemeFiles::importWithDialog(m_host, &name);
        if (call.abandoned() || !imported) {
            return;
        }
        if (!name.isEmpty()) {
            setThemeName(name);
        }
        setMessage(tr("Theme \"%1\" imported.").arg(name.isEmpty() ? tr("Untitled") : name));
    }

    void QuickThemeEditor::exportTheme()
    {
        SessionCall call(this);
        const bool exported = ThemeFiles::exportWithDialog(m_host, m_themeName);
        if (!call.abandoned() && exported) {
            setMessage(tr("Theme exported."));
        }
    }

    void QuickThemeEditor::resetToDefaults()
    {
        if (m_databaseScope && database()) {
            update([](Appearance& a) { a = Appearance::defaults(); });
            return;
        }
        Appearance::defaults().save();
        setMessage({});
    }

    void QuickThemeEditor::close()
    {
        emit closeRequested();
    }

} // namespace ModernUI
