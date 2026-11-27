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

#include "MainWindowChrome.h"

#include <QAction>
#include <QEvent>
#include <QHash>
#include <QLayout>
#include <QMainWindow>
#include <QPointer>
#include <QStatusBar>
#include <QTabWidget>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>

#include "gui-modernui/components/Components.h"
#include "gui-modernui/theme/Appearance.h"
#include "gui-modernui/theme/Theme.h"
#include "gui/SearchWidget.h"

#include "config-keepassx.h"
#include "gui-modernui/InterfaceMode.h"
#ifdef KPXC_FEATURE_MODERNUI_QUICK
#include "gui-modernui/quick/QuickBridge.h"
#include "gui-modernui/quick/QuickDatabaseView.h"
#include "gui-modernui/quick/QuickTopBar.h"
#include "gui/DatabaseTabWidget.h"
#include "gui/DatabaseWidget.h"
#endif

namespace ModernUI::MainWindowChrome
{
    namespace
    {
        // Toolbar actions kept in Modern mode, in display order around the search field.
        const QStringList LeadingActions = {QStringLiteral("actionDatabaseOpen"),
                                            QStringLiteral("actionDatabaseSave"),
                                            QStringLiteral("actionLockDatabaseToolbar")};
        const QStringList TrailingActions = {QStringLiteral("actionPasswordGenerator"),
                                             QStringLiteral("actionEntryNew")};
        constexpr int SearchMinWidth = 220;
        constexpr int SearchMaxWidth = 560;
        constexpr int GeneratorMaxWidth = 820;

        // Modern line icon for each kept toolbar action (KeePassXC icon name, resolved by themedIcon)
        const QHash<QString, QString> ActionIcons = {
            {QStringLiteral("actionDatabaseOpen"), QStringLiteral("document-open")},
            {QStringLiteral("actionDatabaseSave"), QStringLiteral("document-save")},
            {QStringLiteral("actionLockDatabaseToolbar"), QStringLiteral("database-lock")},
            {QStringLiteral("actionPasswordGenerator"), QStringLiteral("password-generator")},
            {QStringLiteral("actionEntryNew"), QStringLiteral("entry-new")},
        };

        void setButtonIcon(QToolButton* button, const QString& actionName)
        {
            const auto colors = Theme::forPanel(ColorRole::TopBar).colors();
            const bool primary = actionName == QStringLiteral("actionEntryNew");
            QColor color = primary ? colors.textOnAccent : colors.textSecondary;
            if (!button->isEnabled() && !primary) {
                color = colors.borderStrong;
            }
            button->setIcon(themedIcon(ActionIcons.value(actionName), color));
        }

        void setPrimaryIcon(QToolButton* button)
        {
            setButtonIcon(button, QStringLiteral("actionEntryNew"));
        }

        void styleToolBar(QToolBar* toolBar)
        {
            const auto theme = Theme::forPanel(ColorRole::TopBar);

            QToolButton* primary = nullptr;
            for (auto action : toolBar->actions()) {
                if (action->objectName() == QStringLiteral("actionEntryNew")) {
                    primary = qobject_cast<QToolButton*>(toolBar->widgetForAction(action));
                }
            }
            if (primary) {
                // Set the role before the style sheet so the selector matches on polish
                primary->setProperty("modernRole", QStringLiteral("primary"));
                primary->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
                primary->setFont(Theme::font(TextStyle::BodyStrong));
                setPrimaryIcon(primary);
            }

            toolBar->setIconSize(QSize(18, 18));
            for (auto action : toolBar->actions()) {
                const auto name = action->objectName();
                auto button = qobject_cast<QToolButton*>(toolBar->widgetForAction(action));
                if (!button || !ActionIcons.contains(name)) {
                    continue;
                }
                setButtonIcon(button, name);
                if (name == QStringLiteral("actionLockDatabaseToolbar")) {
                    // No split arrow: click locks; press-and-hold still opens the "lock all" menu
                    button->setPopupMode(QToolButton::DelayedPopup);
                }
            }

            // Idempotent: unchanged sheets and palettes are not re-applied (no restyle loops)
            auto sheet = theme.styleSheet();
            if (toolBar->property("modernQuickChrome").toBool()) {
                // The Qt Quick top bar fills the toolbar edge to edge
                sheet += QStringLiteral("\nQToolBar { padding: 0px; margin: 0px; border: none; spacing: 0px; }");
            }
            if (toolBar->styleSheet() != sheet) {
                toolBar->setStyleSheet(sheet);
            }

            if (auto mainWindow = qobject_cast<QMainWindow*>(toolBar->window())) {
                // Window canvas behind the message banner and between bars: Modern content color.
                // Palette, not a style sheet: avoids switching every descendant page to QStyleSheetStyle.
                if (auto central = mainWindow->centralWidget()) {
                    const QColor content = Theme::current().colors().content;
                    auto palette = central->palette();
                    bool changed = false;
                    for (const auto group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
                        if (palette.color(group, QPalette::Window) != content) {
                            palette.setColor(group, QPalette::Window, content);
                            changed = true;
                        }
                    }
                    if (changed) {
                        central->setPalette(palette);
                    }
                    central->setAutoFillBackground(true);
                }

                // Password generator page: a centered Modern card
                if (auto generator = mainWindow->findChild<QWidget*>(QStringLiteral("passwordGeneratorWidget"))) {
                    stylePasswordGenerator(generator, Theme::current(), true);
                    generator->setMaximumWidth(GeneratorMaxWidth);
                    if (auto page = generator->parentWidget(); page && page->layout()) {
                        page->layout()->setAlignment(generator, Qt::AlignHCenter);
                    }
                }

                // Status bar: same surface as the top bar instead of the default grey strip
                auto statusBar = mainWindow->statusBar();
                statusBar->setProperty("modernChrome", true);
                if (statusBar->styleSheet() != sheet) {
                    statusBar->setStyleSheet(sheet);
                }
            }
        }

        // Re-applies colors when the application appearance changes.
        class ThemeWatcher : public QObject
        {
        public:
            explicit ThemeWatcher(QToolBar* toolBar)
                : QObject(toolBar)
                , m_toolBar(toolBar)
            {
                toolBar->installEventFilter(this);
                if (auto mainWindow = qobject_cast<QMainWindow*>(toolBar->window())) {
                    m_central = mainWindow->centralWidget();
                    if (m_central) {
                        m_central->installEventFilter(this);
                    }
                }
                QObject::connect(Appearance::notifier(), &AppearanceNotifier::changed, this, [this] {
                    if (m_toolBar) {
                        styleToolBar(m_toolBar);
                        styleMessageWidgets(m_toolBar->window());
                    }
                });
            }

        protected:
            bool eventFilter(QObject* watched, QEvent* event) override
            {
                // Application::applyTheme() replaces the palette and the style (even when re-applying the same
                // theme, e.g. on a system appearance change); the style polish can restore an older central
                // widget palette. Re-check after every such change; styleToolBar() is idempotent.
                const auto type = event->type();
                const bool relevant =
                    (watched == m_toolBar && (type == QEvent::PaletteChange || type == QEvent::StyleChange))
                    || (watched == m_central && type == QEvent::PaletteChange);
                if (relevant && !m_pending) {
                    m_pending = true;
                    // Deferred: isDarkTheme() is updated after the palette change
                    QTimer::singleShot(0, this, [this] {
                        m_pending = false;
                        if (m_toolBar) {
                            styleToolBar(m_toolBar);
                        }
                    });
                }
                return QObject::eventFilter(watched, event);
            }

        private:
            QPointer<QToolBar> m_toolBar;
            QPointer<QWidget> m_central;
            bool m_pending = false;
        };
    } // namespace

    void apply(QToolBar* toolBar, QTabWidget* tabWidget)
    {
        if (!toolBar) {
            return;
        }

#ifdef KPXC_FEATURE_MODERNUI_QUICK
        // Qt Quick renderer: the top bar is a QML scene driving the same actions and search widget
        if (currentMode() == InterfaceMode::ModernQuick) {
            QuickChrome::install(toolBar, tabWidget);
            if (!toolBar->property("modernChrome").toBool()) {
                toolBar->setProperty("modernChrome", true);
                new ThemeWatcher(toolBar);
            }
            toolBar->setToolButtonStyle(Qt::ToolButtonIconOnly);
            styleToolBar(toolBar);
            styleMessageWidgets(toolBar->window());
            return;
        }
#endif

        if (!toolBar->property("modernChrome").toBool()) {
            toolBar->setProperty("modernChrome", true);

            QList<QAction*> leading;
            QList<QAction*> trailing;
            QAction* searchAction = nullptr;
            for (auto action : toolBar->actions()) {
                const auto name = action->objectName();
                if (qobject_cast<SearchWidget*>(toolBar->widgetForAction(action))) {
                    searchAction = action;
                } else if (LeadingActions.contains(name)) {
                    leading << action;
                } else if (TrailingActions.contains(name)) {
                    trailing << action;
                } else {
                    // Separators and secondary actions: removed from the toolbar only.
                    toolBar->removeAction(action);
                    if (action->isSeparator() && action->parent() == toolBar) {
                        action->deleteLater();
                    }
                }
            }

            // Order: leading actions | search | trailing actions
            for (auto action : trailing) {
                toolBar->removeAction(action);
            }
            std::sort(trailing.begin(), trailing.end(), [](QAction* a, QAction* b) {
                return TrailingActions.indexOf(a->objectName()) < TrailingActions.indexOf(b->objectName());
            });
            for (auto action : trailing) {
                toolBar->addAction(action);
            }
            // QToolButton re-copies the action icon on every QAction::changed (e.g. enabled state);
            // restore the Modern icon afterwards.
            for (auto action : toolBar->actions()) {
                const auto name = action->objectName();
                auto button = qobject_cast<QToolButton*>(toolBar->widgetForAction(action));
                if (button && ActionIcons.contains(name)) {
                    QObject::connect(
                        action, &QAction::changed, button, [button, name] { setButtonIcon(button, name); });
                }
            }

            if (searchAction) {
                if (auto search = toolBar->widgetForAction(searchAction)) {
                    // A comfortable, centered search field instead of one spanning the whole window
                    search->setSizePolicy(QSizePolicy::Expanding, search->sizePolicy().verticalPolicy());
                    search->setMinimumWidth(SearchMinWidth);
                    search->setMaximumWidth(SearchMaxWidth);
                    auto makeSpacer = [toolBar] {
                        auto spacer = new QWidget(toolBar);
                        spacer->setObjectName(QStringLiteral("modernToolbarSpacer"));
                        spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
                        return spacer;
                    };
                    toolBar->insertWidget(searchAction, makeSpacer());
                    QAction* afterSearch = trailing.isEmpty() ? nullptr : trailing.first();
                    if (afterSearch) {
                        toolBar->insertWidget(afterSearch, makeSpacer());
                    } else {
                        toolBar->addWidget(makeSpacer());
                    }
                }
            }

            new ThemeWatcher(toolBar);
        }

        // Settings changes re-apply the user's tool button style; keep the Modern look.
        toolBar->setToolButtonStyle(Qt::ToolButtonIconOnly);
        styleToolBar(toolBar);

        styleMessageWidgets(toolBar->window());

        if (tabWidget) {
            // A single open database needs no tab strip
            tabWidget->setTabBarAutoHide(true);
        }
    }

    bool openPage(QWidget* mainWindow, const QString& page)
    {
#ifdef KPXC_FEATURE_MODERNUI_QUICK
        if (!mainWindow || currentMode() != InterfaceMode::ModernQuick) {
            return false;
        }
        if (page == QLatin1String("passwordGenerator")) {
            QuickGeneratorDialog::open(mainWindow);
            return true;
        }
        if (page == QLatin1String("settings")) {
            auto tabs = mainWindow->findChild<DatabaseTabWidget*>();
            auto dbWidget = tabs ? tabs->currentDatabaseWidget() : nullptr;
            if (!dbWidget || dbWidget->isLocked()) {
                return false;
            }
            auto view = dbWidget->findChild<QuickDatabaseView*>();
            if (!view || !view->isReady() || !view->bridge()) {
                return false;
            }
            view->bridge()->openSettings();
            return true;
        }
        return false;
#else
        Q_UNUSED(mainWindow)
        Q_UNUSED(page)
        return false;
#endif
    }
} // namespace ModernUI::MainWindowChrome
