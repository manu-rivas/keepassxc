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

#ifndef KEEPASSXC_MODERNUI_QUICKTOPBAR_H
#define KEEPASSXC_MODERNUI_QUICKTOPBAR_H

#include <QDialog>
#include <QPointer>
#include <QVariantList>
#include <QVariantMap>

class DatabaseTabWidget;
class QAction;
class QLineEdit;
class QTabWidget;
class QToolBar;
class SearchWidget;

namespace ModernUI
{
    class QuickChromeTip;
    class QuickPanel;
    class QuickTheme;
    class QuickPasswordGenerator;

    /**
     * Window-level state of the Qt Quick renderer (context property "chrome" of every Modern scene: the
     * database views, the unlock screen and the tab strip).
     *
     * Presentation only. Buttons trigger the existing MainWindow QActions (state, shortcuts and menus are
     * unchanged). The search field (in the entry list of each view) drives the existing SearchWidget, which
     * stays in the toolbar with no size: its text is mirrored into SearchWidget's line edit,
     * Escape/Down/Return/Copy are forwarded to it, and focus changes are reported to it, so search timers,
     * Cmd+F, clear-on-lock and the search options keep their upstream behavior.
     *
     * The open databases mirror DatabaseTabWidget, whose own tab bar is hidden. They are shown either as a
     * menu at the top of the sidebar (the default) or as a tab strip above the view (databaseTabs); the
     * toolbar holds that strip and has no height otherwise.
     */
    class QuickChrome : public QObject
    {
        Q_OBJECT
        // {action object name: {enabled, text, shortcut}}
        Q_PROPERTY(QVariantMap actions READ actions NOTIFY actionsChanged)
        Q_PROPERTY(QString searchText READ searchText NOTIFY searchTextChanged)
        Q_PROPERTY(bool searchEnabled READ searchEnabled NOTIFY searchEnabledChanged)
        // [{title, locked, modified, color}]
        Q_PROPERTY(QVariantList tabs READ tabs NOTIFY tabsChanged)
        Q_PROPERTY(int currentTab READ currentTab NOTIFY tabsChanged)
        // Recent databases that are not open: [{path, name, folder}] (file paths only)
        Q_PROPERTY(QVariantList recent READ recent NOTIFY tabsChanged)
        // Open databases as a tab strip above the view instead of a menu in the sidebar (a preference of
        // the Modern UI, kept in its own settings file)
        Q_PROPERTY(bool databaseTabs READ databaseTabs WRITE setDatabaseTabs NOTIFY databaseTabsChanged)
        // A group selected in the sidebar lists the entries of its subgroups too (as databaseTabs, a
        // preference of the Modern UI)
        Q_PROPERTY(bool includeSubgroups READ includeSubgroups WRITE setIncludeSubgroups NOTIFY includeSubgroupsChanged)
        // The menu bar of the window is folded away and its menus open from a button of the Modern scenes
        // (not on macOS, where the menu bar is the system's, at the top of the screen)
        Q_PROPERTY(bool menuButton READ menuButton CONSTANT)
        // macOS: height of the window's title bar when the scene on screen reaches under it (the window
        // buttons are then drawn over the scene, which keeps that strip free); 0 otherwise
        Q_PROPERTY(int titleInset READ titleInset NOTIFY titleInsetChanged)

    public:
        QuickChrome(QToolBar* toolBar, QTabWidget* tabWidget, SearchWidget* search, QObject* parent = nullptr);

        // Replaces the toolbar contents with the Qt Quick top bar (idempotent)
        static void install(QToolBar* toolBar, QTabWidget* tabWidget);
        // The chrome of the main window; without one (a view outside a main window), an inert stand-in, so
        // that scenes always have a "chrome" to bind to
        static QuickChrome* shared();

        QVariantMap actions() const;
        QString searchText() const;
        bool searchEnabled() const;
        QVariantList tabs() const;
        int currentTab() const;
        QVariantList recent() const;
        bool databaseTabs() const;
        void setDatabaseTabs(bool tabs);
        bool includeSubgroups() const;
        void setIncludeSubgroups(bool include);
        bool menuButton() const;
        // The menus of the menu bar, as one menu at the mouse position
        Q_INVOKABLE void showMainMenu();
        // Folds the menu bar away (again: the main window lays it out anew when settings are applied)
        void foldMenuBar();
        int titleInset() const;
        // The strip under the title bar behaves like one: it moves the window, a double click zooms it
        Q_INVOKABLE void moveWindow();
        Q_INVOKABLE void zoomWindow();

        // Opens a database of the recent list (asks for its key, as opening it from the menu does)
        Q_INVOKABLE void openRecent(const QString& path);
        Q_INVOKABLE void trigger(const QString& actionName);
        Q_INVOKABLE void openGenerator();
        Q_INVOKABLE void setSearchText(const QString& text);
        // Qt key code; returns true when SearchWidget handled it
        Q_INVOKABLE bool searchKey(int key, int modifiers);
        Q_INVOKABLE void searchFocusChanged(bool focused);
        // Position of the anchor in scene coordinates of the database view on screen
        Q_INVOKABLE void showSearchOptions(qreal x, qreal y);
        Q_INVOKABLE void showSearchHelp(qreal x, qreal y);
        Q_INVOKABLE void showToolTip(const QString& text, qreal x, qreal y);
        Q_INVOKABLE void hideToolTip();
        Q_INVOKABLE void selectTab(int index);
        Q_INVOKABLE void closeTab(int index);

        void setPanel(QuickPanel* panel);

    signals:
        void actionsChanged();
        void searchTextChanged();
        void searchEnabledChanged();
        void tabsChanged();
        void databaseTabsChanged();
        void titleInsetChanged();
        void includeSubgroupsChanged();
        void focusSearchRequested();

    protected:
        bool eventFilter(QObject* watched, QEvent* event) override;

    private:
        QAction* action(const QString& name) const;
        void applyDatabaseStyle();
        void updateBarHeight();
        void setupTitleBar();
        void updateTitleBar();
        // The scene the user is looking at: the database view on screen, else the tab strip
        QWidget* sceneWidget() const;
        QPoint globalPos(qreal x, qreal y) const;

        QPointer<QToolBar> m_toolBar;
        QPointer<DatabaseTabWidget> m_tabWidget;
        QPointer<SearchWidget> m_search;
        QPointer<QLineEdit> m_searchEdit;
        QPointer<QuickPanel> m_panel;
        QPointer<QuickChromeTip> m_tip;
        // The bar follows the style of the database on screen (its own theme, not the shared one)
        QuickTheme* m_theme;
        QByteArray m_styleSignature;
        bool m_forwarding = false;
        bool m_databaseTabs = false;
        bool m_includeSubgroups = true;
        // Title bar integration (macOS)
        bool m_titleBarManaged = false;
        int m_titleInset = 0;
        QPointer<QWidget> m_titleStrip;
    };

    // Standalone password generator in a small window (the QML generator, without a target input)
    class QuickGeneratorDialog : public QDialog
    {
        Q_OBJECT

    public:
        explicit QuickGeneratorDialog(QWidget* parent = nullptr);
        static QuickGeneratorDialog* open(QWidget* parent);
        // The window follows the generator's height (advanced options, passphrase)
        Q_INVOKABLE void fitHeight(int height);

    private:
        QuickPasswordGenerator* m_generator;
        QuickPanel* m_panel;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_QUICKTOPBAR_H
