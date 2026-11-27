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
    class QuickPanel;
    class QuickPasswordGenerator;

    /**
     * Top bar of the Qt Quick renderer (context property "chrome" of TopBar.qml).
     *
     * Presentation only. Buttons trigger the existing MainWindow QActions (state, shortcuts and menus are
     * unchanged). The search field drives the existing SearchWidget, which stays in the toolbar with no size:
     * its text is mirrored into SearchWidget's line edit, Escape/Down/Return/Copy are forwarded to it, and
     * focus changes are reported to it, so search timers, Cmd+F, clear-on-lock and the search options keep
     * their upstream behavior. Tabs mirror DatabaseTabWidget, whose own tab bar is hidden.
     */
    class QuickChrome : public QObject
    {
        Q_OBJECT
        // {action object name: {enabled, text, shortcut}}
        Q_PROPERTY(QVariantMap actions READ actions NOTIFY actionsChanged)
        Q_PROPERTY(QString searchText READ searchText NOTIFY searchTextChanged)
        Q_PROPERTY(bool searchEnabled READ searchEnabled NOTIFY searchEnabledChanged)
        // [{title, locked}]
        Q_PROPERTY(QVariantList tabs READ tabs NOTIFY tabsChanged)
        Q_PROPERTY(int currentTab READ currentTab NOTIFY tabsChanged)

    public:
        QuickChrome(QToolBar* toolBar, QTabWidget* tabWidget, SearchWidget* search, QObject* parent = nullptr);

        // Replaces the toolbar contents with the Qt Quick top bar (idempotent)
        static void install(QToolBar* toolBar, QTabWidget* tabWidget);

        QVariantMap actions() const;
        QString searchText() const;
        bool searchEnabled() const;
        QVariantList tabs() const;
        int currentTab() const;

        Q_INVOKABLE void trigger(const QString& actionName);
        Q_INVOKABLE void openGenerator();
        Q_INVOKABLE void setSearchText(const QString& text);
        // Qt key code; returns true when SearchWidget handled it
        Q_INVOKABLE bool searchKey(int key, int modifiers);
        Q_INVOKABLE void searchFocusChanged(bool focused);
        // Global position of the anchor (scene coordinates of the top bar)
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
        void focusSearchRequested();

    protected:
        bool eventFilter(QObject* watched, QEvent* event) override;

    private:
        QAction* action(const QString& name) const;
        QPoint globalPos(qreal x, qreal y) const;

        QPointer<QToolBar> m_toolBar;
        QPointer<DatabaseTabWidget> m_tabWidget;
        QPointer<SearchWidget> m_search;
        QPointer<QLineEdit> m_searchEdit;
        QPointer<QuickPanel> m_panel;
        bool m_forwarding = false;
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
