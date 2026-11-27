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

#include <QAction>
#include <QColorDialog>
#include <QDebug>
#include <QEvent>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWidget>
#include <QQuickWindow>
#include <QVBoxLayout>

#include "QuickDatabaseView.h"
#include "QuickTheme.h"
#include "core/Config.h"
#include "gui-modernui/theme/Appearance.h"
#include "gui-modernui/theme/Theme.h"
#include "gui-modernui/theme/ThemeFiles.h"
#include "gui-modernui/views/AppearanceDialog.h"
#include "gui/Application.h"

namespace ModernUI
{
    namespace
    {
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

    QuickThemeEditor::QuickThemeEditor(QWidget* dialog, QObject* parent)
        : QObject(parent)
        , m_dialog(dialog)
        , m_themeName(tr("My theme"))
    {
        connect(Appearance::notifier(), &AppearanceNotifier::changed, this, &QuickThemeEditor::changed);
    }

    QuickThemeEditor::~QuickThemeEditor()
    {
        endModePreview();
    }

    template <typename F> void QuickThemeEditor::update(F&& change)
    {
        Appearance appearance = Appearance::current();
        change(appearance);
        appearance.save(); // applies everywhere and emits Appearance::notifier()->changed()
        setMessage({});
    }

    bool QuickThemeEditor::appIsDark() const
    {
        return kpxcApp && kpxcApp->isDarkTheme();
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
            for (const auto role : {ColorRole::Sidebar, ColorRole::List, ColorRole::Details, ColorRole::Cards}) {
                swatches << colors.value(role, dark ? QColor(0x161618) : QColor(0xFFFFFF));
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
        const auto& appearance = Appearance::current();
        const bool dark = appIsDark();
        for (const auto role : Appearance::colorRoles()) {
            const QColor custom = appearance.panelColor(role, dark);
            const auto theme = Theme::forPanel(role == ColorRole::Cards ? ColorRole::Details : role);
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
        const auto sidebar = Theme::forPanel(ColorRole::Sidebar).colors();
        const auto entries = Theme::forPanel(ColorRole::List).colors();
        const auto details = Theme::forPanel(ColorRole::Details).colors();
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
        return Appearance::current().accent;
    }

    QColor QuickThemeEditor::accentColor() const
    {
        return Appearance::current().accentColor(appIsDark());
    }

    bool QuickThemeEditor::customAccent() const
    {
        return Appearance::current().hasCustomAccent();
    }

    QString QuickThemeEditor::palette() const
    {
        return Appearance::current().matchingPalette();
    }

    QString QuickThemeEditor::density() const
    {
        return enumName(Appearance::current().density, DensityIds);
    }

    QString QuickThemeEditor::corners() const
    {
        return enumName(Appearance::current().corners, CornerIds);
    }

    QString QuickThemeEditor::avatarStyle() const
    {
        return enumName(Appearance::current().avatarStyle, AvatarIds);
    }

    bool QuickThemeEditor::secondaryLine() const
    {
        return Appearance::current().showSecondaryLine;
    }

    bool QuickThemeEditor::editingDark() const
    {
        return appIsDark();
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

    void QuickThemeEditor::setApplicationTheme(const QString& theme)
    {
        // The existing View > Theme action stores the setting, applies it and keeps the menu in sync
        static const QHash<QString, QString> actions = {{QStringLiteral("auto"), QStringLiteral("actionThemeAuto")},
                                                        {QStringLiteral("light"), QStringLiteral("actionThemeLight")},
                                                        {QStringLiteral("dark"), QStringLiteral("actionThemeDark")}};
        if (config()->get(Config::GUI_ApplicationTheme).toString() == theme) {
            return;
        }
        auto window = m_dialog && m_dialog->parentWidget() ? m_dialog->parentWidget()->window() : nullptr;
        auto action = window ? window->findChild<QAction*>(actions.value(theme)) : nullptr;
        if (action) {
            action->trigger();
        } else if (kpxcApp) {
            config()->set(Config::GUI_ApplicationTheme, theme);
            kpxcApp->applyTheme();
        }
        QuickDatabaseView::refreshTheme();
        emit changed();
    }

    void QuickThemeEditor::setEditingDark(bool dark)
    {
        if (dark == appIsDark()) {
            return;
        }
        if (m_themeBeforePreview.isEmpty()) {
            m_themeBeforePreview = config()->get(Config::GUI_ApplicationTheme).toString();
        }
        setApplicationTheme(dark ? QStringLiteral("dark") : QStringLiteral("light"));
    }

    void QuickThemeEditor::endModePreview()
    {
        if (m_themeBeforePreview.isEmpty()) {
            return;
        }
        const auto original = m_themeBeforePreview;
        m_themeBeforePreview.clear();
        setApplicationTheme(original);
    }

    QColor QuickThemeEditor::pickColor(const QColor& initial, const QString& title)
    {
        return QColorDialog::getColor(initial, m_dialog, title);
    }

    void QuickThemeEditor::importTheme()
    {
        QString name;
        if (ThemeFiles::importWithDialog(m_dialog, &name)) {
            if (!name.isEmpty()) {
                setThemeName(name);
            }
            setMessage(tr("Theme \"%1\" imported.").arg(name.isEmpty() ? tr("Untitled") : name));
        }
    }

    void QuickThemeEditor::exportTheme()
    {
        if (ThemeFiles::exportWithDialog(m_dialog, m_themeName)) {
            setMessage(tr("Theme exported."));
        }
    }

    void QuickThemeEditor::resetToDefaults()
    {
        auto defaults = Appearance::defaults();
        defaults.customStyleSheet = Appearance::current().customStyleSheet;
        defaults.save();
        setMessage({});
    }

    void QuickThemeEditor::openAdvanced()
    {
        QWidget* dialog = m_dialog.data();
        AppearanceDialog::open(dialog && dialog->parentWidget() ? dialog->parentWidget() : dialog);
    }

    void QuickThemeEditor::close()
    {
        emit closeRequested();
    }

    // ---- Dialog

    QuickThemeEditorDialog::QuickThemeEditorDialog(QWidget* parent)
        : QDialog(parent)
        , m_quick(new QQuickWidget(QuickDatabaseView::sharedEngine(), this))
        , m_editor(new QuickThemeEditor(this, this))
        , m_context(new QQmlContext(QuickDatabaseView::sharedEngine()->rootContext(), this))
    {
        setObjectName(QStringLiteral("modernQuickThemeEditor"));
        QuickDatabaseView::acquireEngine();
        setWindowTitle(tr("Theme Editor"));
        setAttribute(Qt::WA_DeleteOnClose);
        resize(980, 700);
        setMinimumSize(760, 540);

        auto layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->addWidget(m_quick);
        m_quick->setFocusPolicy(Qt::StrongFocus);
        m_quick->installEventFilter(this);
        m_quick->setClearColor(QuickDatabaseView::sharedTheme()->main().background);
        connect(QuickDatabaseView::sharedTheme(), &QuickTheme::changed, this, [this] {
            m_quick->setClearColor(QuickDatabaseView::sharedTheme()->main().background);
        });
        connect(m_editor, &QuickThemeEditor::closeRequested, this, &QDialog::accept);

        m_context->setContextProperty(QStringLiteral("themeEditor"), m_editor);
        QQmlComponent component(QuickDatabaseView::sharedEngine(),
                                QUrl(QStringLiteral("qrc:/modernquick/ThemeEditor.qml")));
        QObject* object = component.isReady() ? component.create(m_context) : nullptr;
        m_root = qobject_cast<QQuickItem*>(object);
        if (m_root) {
            m_root->setParent(this);
            m_root->setParentItem(m_quick->quickWindow()->contentItem());
            m_root->setSize(m_quick->size());
        } else {
            delete object;
            for (const auto& error : component.errors()) {
                qWarning() << "Modern UI Qt Quick:" << error.toString();
            }
        }
    }

    QuickThemeEditorDialog::~QuickThemeEditorDialog()
    {
        delete m_root.data();
        delete m_quick;
        m_quick = nullptr;
        delete m_context;
        m_context = nullptr;
        QuickDatabaseView::releaseEngine();
    }

    QuickThemeEditorDialog* QuickThemeEditorDialog::open(QWidget* parent)
    {
        auto window = parent ? parent->window() : nullptr;
        if (auto existing = window ? window->findChild<QuickThemeEditorDialog*>() : nullptr) {
            existing->raise();
            existing->activateWindow();
            return existing;
        }
        auto dialog = new QuickThemeEditorDialog(window);
        dialog->setWindowModality(Qt::WindowModal);
        dialog->show();
        return dialog;
    }

    bool QuickThemeEditorDialog::isReady() const
    {
        return m_root;
    }

    QuickThemeEditor* QuickThemeEditorDialog::editor() const
    {
        return m_editor;
    }

    QQuickItem* QuickThemeEditorDialog::rootItem() const
    {
        return m_root;
    }

    QQuickWidget* QuickThemeEditorDialog::quickWidget() const
    {
        return m_quick;
    }

    bool QuickThemeEditorDialog::eventFilter(QObject* watched, QEvent* event)
    {
        if (watched == m_quick && event->type() == QEvent::Resize && m_root) {
            m_root->setSize(m_quick->size());
        }
        return QDialog::eventFilter(watched, event);
    }

    void QuickThemeEditorDialog::done(int result)
    {
        m_editor->endModePreview();
        QDialog::done(result);
    }
} // namespace ModernUI
