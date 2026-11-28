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

#include <QEvent>
#include <QLayout>
#include <QMainWindow>
#include <QPointer>
#include <QStatusBar>
#include <QTabWidget>
#include <QTimer>
#include <QToolBar>

#include "gui-modernui/InterfaceMode.h"
#include "gui-modernui/components/Components.h"
#include "gui-modernui/quick/QuickBridge.h"
#include "gui-modernui/quick/QuickDatabaseView.h"
#include "gui-modernui/quick/QuickStartScreen.h"
#include "gui-modernui/quick/QuickTopBar.h"
#include "gui-modernui/theme/Appearance.h"
#include "gui-modernui/theme/Theme.h"
#include "gui/DatabaseTabWidget.h"
#include "gui/DatabaseWidget.h"
#include "gui/WelcomeWidget.h"

namespace ModernUI::MainWindowChrome
{
    namespace
    {
        constexpr int GeneratorMaxWidth = 820;

        void styleToolBar(QToolBar* toolBar)
        {
            const auto theme = Theme::forPanel(ColorRole::TopBar);

            // Idempotent: unchanged sheets and palettes are not re-applied (no restyle loops).
            // The Qt Quick top bar fills the toolbar edge to edge.
            const auto sheet =
                theme.styleSheet()
                + QStringLiteral("\nQToolBar { padding: 0px; margin: 0px; border: none; spacing: 0px; }");
            if (toolBar->styleSheet() != sheet) {
                toolBar->setStyleSheet(sheet);
            }

            auto mainWindow = qobject_cast<QMainWindow*>(toolBar->window());
            if (!mainWindow) {
                return;
            }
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

            // Standard password generator page (shown by the standard editor's "More options"): a centered card
            if (auto generator = mainWindow->findChild<QWidget*>(QStringLiteral("passwordGeneratorWidget"))) {
                stylePasswordGenerator(generator, Theme::current(), true);
                generator->setMaximumWidth(GeneratorMaxWidth);
                if (auto page = generator->parentWidget(); page && page->layout()) {
                    page->layout()->setAlignment(generator, Qt::AlignHCenter);
                }
            }

            // Status bar: what it shows (the entry count, the clipboard countdown) is in the view itself, as
            // the count next to the list title and the copy notice. An empty strip would be left: hidden.
            auto statusBar = mainWindow->statusBar();
            statusBar->setProperty("modernChrome", true);
            if (statusBar->styleSheet() != sheet) {
                statusBar->setStyleSheet(sheet);
            }
            if (!statusBar->isHidden()) {
                statusBar->hide();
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
        // The top bar is a QML scene driving the same actions and search widget
        QuickChrome::install(toolBar, tabWidget);
        // No database open: the Modern start page, over the standard welcome page
        QuickStartScreen::install(toolBar->window()->findChild<WelcomeWidget*>());
        if (!toolBar->property("modernChrome").toBool()) {
            toolBar->setProperty("modernChrome", true);
            new ThemeWatcher(toolBar);
        }
        // Applying settings lays the menu bar out again: its menus open from the Modern scenes
        QuickChrome::shared()->foldMenuBar();
        // Settings changes re-apply the user's tool button style; keep the Modern look.
        toolBar->setToolButtonStyle(Qt::ToolButtonIconOnly);
        styleToolBar(toolBar);
        styleMessageWidgets(toolBar->window());
    }

    bool openPage(QWidget* mainWindow, const QString& page)
    {
        if (!mainWindow || currentMode() != InterfaceMode::Modern) {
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
    }
} // namespace ModernUI::MainWindowChrome
