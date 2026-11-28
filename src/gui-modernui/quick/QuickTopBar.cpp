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

#include "QuickTopBar.h"

#include <QAction>
#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QKeyEvent>
#include <QLayout>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QPainter>
#include <QQuickItem>
#include <QQuickWidget>
#include <QScreen>
#include <QSettings>
#include <QTabBar>
#include <QTimer>
#include <QToolBar>
#include <QVBoxLayout>
#include <QWindow>

#include "QuickDatabaseStyle.h"
#include "QuickDatabaseView.h"
#ifdef Q_OS_MACOS
#include "QuickMacWindow.h"
#endif
#include "QuickNewDatabase.h"
#include "QuickPanel.h"
#include "QuickPasswordGenerator.h"
#include "QuickTheme.h"
#include "core/Config.h"
#include "core/Database.h"
#include "gui/DatabaseTabWidget.h"
#include "gui/DatabaseWidget.h"
#include "gui/SearchWidget.h"
#include "gui/widgets/PopupHelpWidget.h"
#include "gui/wizard/NewDatabaseWizard.h"

namespace ModernUI
{
    namespace
    {
        // Actions shown in the top bar, in display order (others stay in the menus with their shortcuts)
        const QStringList TopBarActions = {QStringLiteral("actionDatabaseOpen"),
                                           QStringLiteral("actionDatabaseNew"),
                                           QStringLiteral("actionDatabaseSave"),
                                           QStringLiteral("actionLockDatabaseToolbar"),
                                           QStringLiteral("actionPasswordGenerator"),
                                           QStringLiteral("actionEntryNew")};

        constexpr int TipDelay = 450;
        constexpr int TipRadius = 7;
        constexpr int TabStripHeight = 42;
        constexpr int MaxRecent = 6;

        QPointer<QuickChrome> s_chrome;

        // Preferences of the Modern UI that have no key in the application's configuration: a file of
        // their own next to it
        QString preferencesFile()
        {
            return QFileInfo(config()->getFileName()).absoluteDir().absoluteFilePath(QStringLiteral("modernui.ini"));
        }
        const QString DatabaseTabsKey = QStringLiteral("GUI/DatabaseTabs");
        const QString IncludeSubgroupsKey = QStringLiteral("GUI/IncludeSubgroups");
    } // namespace

    // Tooltip of the top bar in the Modern colors (a Qt Quick one cannot extend below the bar, and the native
    // one takes the colors of the Classic style). Shows action names only; never takes focus or the mouse.
    class QuickChromeTip : public QWidget
    {
    public:
        QuickChromeTip(QWidget* parent, QuickTheme* theme)
            : QWidget(parent, Qt::ToolTip | Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus)
            , m_theme(theme)
        {
            setObjectName(QStringLiteral("modernQuickTopBarTip"));
            setAttribute(Qt::WA_TranslucentBackground);
            setAttribute(Qt::WA_ShowWithoutActivating);
            setAttribute(Qt::WA_TransparentForMouseEvents);
            setFocusPolicy(Qt::NoFocus);
            m_timer.setSingleShot(true);
            m_timer.setInterval(TipDelay);
            connect(&m_timer, &QTimer::timeout, this, [this] { show(); });
        }

        // anchor: global point the tip is centered under
        void present(const QString& text, const QPoint& anchor)
        {
            m_text = text;
            setFont(m_theme->captionFont());
            const auto textSize = fontMetrics().size(Qt::TextSingleLine, m_text);
            resize(textSize.width() + 20, textSize.height() + 12);
            QPoint pos(anchor.x() - width() / 2, anchor.y());
            if (auto screen = QGuiApplication::screenAt(anchor)) {
                const auto area = screen->availableGeometry();
                pos.setX(qBound(area.left() + 4, pos.x(), qMax(area.left() + 4, area.right() - width() - 4)));
            }
            move(pos);
            update();
            if (!isVisible()) {
                m_timer.start();
            }
        }

        void dismiss()
        {
            m_timer.stop();
            hide();
        }

    protected:
        void paintEvent(QPaintEvent*) override
        {
            // Inverted against the bar, so that it reads on any theme
            const auto pal = m_theme->main();
            QPainter painter(this);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(Qt::NoPen);
            painter.setBrush(pal.textPrimary);
            painter.drawRoundedRect(rect(), TipRadius, TipRadius);
            painter.setPen(pal.background);
            painter.drawText(rect(), Qt::AlignCenter | Qt::TextSingleLine, m_text);
        }

    private:
        QString m_text;
        QTimer m_timer;
        QuickTheme* m_theme;
    };

    // The window's title bar, drawn here when the content below it is not a Modern scene (the tab strip, a
    // standard page): the bar color of the theme and the window title, under the native window buttons.
    class QuickTitleStrip : public QWidget
    {
    public:
        QuickTitleStrip(QWidget* window, QuickChrome* chrome, QuickTheme* theme)
            : QWidget(window)
            , m_chrome(chrome)
            , m_theme(theme)
        {
            setObjectName(QStringLiteral("modernQuickTitleStrip"));
            setFocusPolicy(Qt::NoFocus);
            connect(theme, &QuickTheme::changed, this, qOverload<>(&QWidget::update));
            connect(window, &QWidget::windowTitleChanged, this, qOverload<>(&QWidget::update));
        }

    protected:
        void paintEvent(QPaintEvent*) override
        {
            const auto pal = m_theme->main();
            QPainter painter(this);
            painter.fillRect(rect(), pal.background);
            auto title = window()->windowTitle();
            title.remove(QStringLiteral("[*]"));
            painter.setFont(m_theme->captionFont());
            painter.setPen(pal.textSecondary);
            // Clear of the window buttons on the left
            painter.drawText(
                rect().adjusted(84, 0, -84, 0),
                Qt::AlignCenter | Qt::TextSingleLine,
                QFontMetrics(m_theme->captionFont()).elidedText(title, Qt::ElideMiddle, qMax(0, width() - 168)));
        }

        void mousePressEvent(QMouseEvent* event) override
        {
            if (event->button() == Qt::LeftButton) {
                m_chrome->moveWindow();
            }
        }

        void mouseDoubleClickEvent(QMouseEvent*) override
        {
            m_chrome->zoomWindow();
        }

    private:
        QuickChrome* m_chrome;
        QuickTheme* m_theme;
    };

    QuickChrome::QuickChrome(QToolBar* toolBar, QTabWidget* tabWidget, SearchWidget* search, QObject* parent)
        : QObject(parent)
        , m_toolBar(toolBar)
        , m_tabWidget(qobject_cast<DatabaseTabWidget*>(tabWidget))
        , m_search(search)
        , m_searchEdit(search ? search->findChild<QLineEdit*>(QStringLiteral("searchEdit")) : nullptr)
        , m_theme(new QuickTheme(this))
        , m_databaseTabs(QSettings(preferencesFile(), QSettings::IniFormat).value(DatabaseTabsKey, false).toBool())
        , m_includeSubgroups(
              QSettings(preferencesFile(), QSettings::IniFormat).value(IncludeSubgroupsKey, true).toBool())
    {
        for (const auto& name : TopBarActions) {
            if (auto a = action(name)) {
                connect(a, &QAction::changed, this, &QuickChrome::actionsChanged);
            }
        }
        if (m_searchEdit) {
            connect(m_searchEdit, &QLineEdit::textChanged, this, &QuickChrome::searchTextChanged);
            m_searchEdit->installEventFilter(this);
        }
        if (m_search) {
            m_search->installEventFilter(this);
        }
        if (m_tabWidget) {
            auto refresh = [this] {
                QTimer::singleShot(0, this, [this] {
                    applyDatabaseStyle();
                    updateBarHeight();
                    emit tabsChanged();
                });
            };
            connect(config(), &Config::changed, this, [this](Config::ConfigKey key) {
                if (key == Config::LastDatabases || key == Config::RememberLastDatabases) {
                    emit tabsChanged();
                }
            });
            connect(m_tabWidget, &QTabWidget::currentChanged, this, refresh);
            connect(m_tabWidget, &DatabaseTabWidget::tabNameChanged, this, refresh);
            connect(m_tabWidget, &DatabaseTabWidget::databaseLocked, this, refresh);
            connect(m_tabWidget, &DatabaseTabWidget::databaseUnlocked, this, refresh);
            connect(m_tabWidget, &DatabaseTabWidget::databaseOpened, this, refresh);
            connect(m_tabWidget, &DatabaseTabWidget::databaseClosed, this, refresh);
            connect(m_tabWidget->tabBar(), &QTabBar::tabMoved, this, refresh);
            // "New database" (and the end of an import) is a wizard the tab widget creates
            m_tabWidget->installEventFilter(this);
            // The tab strip is drawn by the top bar; DatabaseTabWidget::toggleTabbar() shows its own again
            m_tabWidget->tabBar()->installEventFilter(this);
            m_tabWidget->tabBar()->hide();
        }
    }

    void QuickChrome::install(QToolBar* toolBar, QTabWidget* tabWidget)
    {
        if (!toolBar || toolBar->property("modernQuickChrome").toBool()) {
            return;
        }
        toolBar->setProperty("modernQuickChrome", true);
        SearchWidget* search = nullptr;
        for (auto a : toolBar->actions()) {
            if (auto widget = qobject_cast<SearchWidget*>(toolBar->widgetForAction(a))) {
                // Kept (no size) so that it keeps focus handling, shortcuts and enabled state
                search = widget;
                widget->setFixedSize(0, 0);
            } else {
                toolBar->removeAction(a);
            }
        }
        toolBar->setMovable(false);
        toolBar->setContentsMargins(0, 0, 0, 0);
        if (toolBar->layout()) {
            toolBar->layout()->setContentsMargins(0, 0, 0, 0);
            toolBar->layout()->setSpacing(0);
        }

        auto chrome = new QuickChrome(toolBar, tabWidget, search, toolBar);
        // "theme" shadows the shared one for this scene
        auto panel = new QuickPanel(QStringLiteral("TopBar.qml"),
                                    {{QStringLiteral("chrome"), chrome}, {QStringLiteral("theme"), chrome->m_theme}},
                                    toolBar);
        panel->setObjectName(QStringLiteral("modernQuickTopBar"));
        panel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        chrome->setPanel(panel);
        // Destroyed with the panel, after its scene
        chrome->setParent(panel);
        toolBar->addWidget(panel);
        s_chrome = chrome;
        chrome->updateBarHeight();
        chrome->foldMenuBar();
        chrome->setupTitleBar();
    }

    // macOS: the view reaches under the title bar, so that the sidebar runs up to the top of the window with
    // the window buttons on it. Qt keeps the native title bar (buttons, dragging, full screen) and reports
    // its height as the top safe-area margin; the title bar's own background and title are not drawn.
    // Asked for before the window is first shown only: changing these flags later would recreate it.
    // Needs Qt 6.9; with an older Qt the window keeps its standard title bar.
    // KPXC_MODERNUI_STANDARD_TITLEBAR=1 keeps the standard title bar.
    void QuickChrome::setupTitleBar()
    {
#if defined(Q_OS_MACOS) && QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
        auto window = m_toolBar ? m_toolBar->window() : nullptr;
        if (!window || window->isVisible() || qEnvironmentVariableIsSet("KPXC_MODERNUI_STANDARD_TITLEBAR")) {
            return;
        }
        window->setWindowFlags(window->windowFlags() | Qt::ExpandedClientAreaHint | Qt::NoTitleBarBackgroundHint);
        // The room for the title bar is given here, by updateTitleBar(), and only when it is needed
        window->setAttribute(Qt::WA_ContentsMarginsRespectsSafeArea, false);
        m_titleStrip = new QuickTitleStrip(window, this, m_theme);
        m_titleStrip->hide();
        m_titleBarManaged = true;
        // What is at the top of the window changes in many ways (tabs, lock, standard pages, banners, full
        // screen): looked at again a few times a second, which costs next to nothing
        auto timer = new QTimer(this);
        timer->setInterval(200);
        connect(timer, &QTimer::timeout, this, &QuickChrome::updateTitleBar);
        timer->start();
#endif
    }

    void QuickChrome::updateTitleBar()
    {
#if defined(Q_OS_MACOS) && QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
        auto window = m_toolBar ? m_toolBar->window() : nullptr;
        if (!m_titleBarManaged || !window || !window->windowHandle() || !window->isVisible()) {
            return;
        }
        // 0 in full screen, where there is no title bar
        const int inset = qMax(0, window->windowHandle()->safeAreaMargins().top());
        const int margin = window->contentsMargins().top();

        // The standard line under the toolbar would be a band above the scene when the toolbar has no
        // height (MainWindow shows it again on its own state changes)
        if (m_toolBar->height() == 0) {
            auto separator = window->findChild<QWidget*>(QStringLiteral("toolbarSeparator"));
            if (separator && !separator->isHidden()) {
                separator->hide();
            }
        }

        // A Modern scene at the top of the window (the database view, the unlock screen, the start screen)
        // keeps the strip free itself; anything else gets the title bar as room above it
        bool integrated = false;
        if (inset > 0 && m_toolBar->height() == 0) {
            auto top = window->childAt(qMin(120, window->width() / 2), margin + 4);
            if (qobject_cast<QQuickWidget*>(top)) {
                integrated = true;
                // Otherwise each widget on the way would keep clear of the title bar by itself
                for (auto widget = top; widget && widget != window; widget = widget->parentWidget()) {
                    widget->setAttribute(Qt::WA_ContentsMarginsRespectsSafeArea, false);
                }
            }
        }

        const int wanted = integrated ? 0 : inset;
        if (margin != wanted) {
            window->setContentsMargins(0, wanted, 0, 0);
        }
        if (m_titleStrip) {
            const QRect geometry(0, 0, window->width(), wanted);
            if (m_titleStrip->geometry() != geometry) {
                m_titleStrip->setGeometry(geometry);
            }
            m_titleStrip->setVisible(wanted > 0);
        }
        // The strip draws the title in the colors of the theme; the native one follows the system's
        MacWindow::setTitleHidden(window, true);

        const int titleInset = integrated ? inset : 0;
        if (titleInset != m_titleInset) {
            m_titleInset = titleInset;
            emit titleInsetChanged();
        }
#endif
    }

    bool QuickChrome::menuButton() const
    {
        auto window = m_toolBar ? m_toolBar->window() : nullptr;
        auto menuBar = window ? window->findChild<QMenuBar*>() : nullptr;
        return menuBar && !menuBar->isNativeMenuBar();
    }

    // With no height the menu bar is still there for the keyboard (Alt and the mnemonics of its menus) and
    // for the shortcuts of its actions; it only stops taking a strip of the window
    void QuickChrome::foldMenuBar()
    {
        auto window = m_toolBar ? m_toolBar->window() : nullptr;
        auto menuBar = window ? window->findChild<QMenuBar*>() : nullptr;
        if (menuBar && !menuBar->isNativeMenuBar() && menuBar->maximumHeight() != 0) {
            menuBar->setMaximumHeight(0);
        }
    }

    void QuickChrome::showMainMenu()
    {
        auto window = m_toolBar ? m_toolBar->window() : nullptr;
        auto menuBar = window ? window->findChild<QMenuBar*>() : nullptr;
        if (!menuBar || !menuBar->isEnabled()) {
            return;
        }
        // The menu bar's own menus (Database, Entries, Groups...), with their state and shortcuts
        QMenu menu(window);
        menu.addActions(menuBar->actions());
        menu.exec(QCursor::pos());
    }

    int QuickChrome::titleInset() const
    {
        return m_titleInset;
    }

    void QuickChrome::moveWindow()
    {
        auto window = m_toolBar ? m_toolBar->window() : nullptr;
        if (window && window->windowHandle()) {
            window->windowHandle()->startSystemMove();
        }
    }

    void QuickChrome::zoomWindow()
    {
        auto window = m_toolBar ? m_toolBar->window() : nullptr;
        if (!window || window->isFullScreen()) {
            return;
        }
        if (window->isMaximized()) {
            window->showNormal();
        } else {
            window->showMaximized();
        }
    }

    QuickChrome* QuickChrome::shared()
    {
        if (!s_chrome) {
            s_chrome = new QuickChrome(nullptr, nullptr, nullptr, QCoreApplication::instance());
        }
        return s_chrome;
    }

    // The toolbar only holds the tab strip: no height without it
    void QuickChrome::updateBarHeight()
    {
        if (!m_panel || !m_toolBar) {
            return;
        }
        const int height = m_databaseTabs && m_tabWidget && m_tabWidget->count() > 0 ? TabStripHeight : 0;
        if (m_panel->height() != height || m_toolBar->maximumHeight() != height) {
            m_panel->setFixedHeight(height);
            m_toolBar->setFixedHeight(height);
        }
    }

    bool QuickChrome::databaseTabs() const
    {
        return m_databaseTabs;
    }

    void QuickChrome::setDatabaseTabs(bool tabs)
    {
        if (tabs == m_databaseTabs) {
            return;
        }
        m_databaseTabs = tabs;
        QSettings(preferencesFile(), QSettings::IniFormat).setValue(DatabaseTabsKey, tabs);
        updateBarHeight();
        updateTitleBar();
        emit databaseTabsChanged();
    }

    bool QuickChrome::includeSubgroups() const
    {
        return m_includeSubgroups;
    }

    void QuickChrome::setIncludeSubgroups(bool include)
    {
        if (include == m_includeSubgroups) {
            return;
        }
        m_includeSubgroups = include;
        QSettings(preferencesFile(), QSettings::IniFormat).setValue(IncludeSubgroupsKey, include);
        emit includeSubgroupsChanged();
    }

    QVariantList QuickChrome::recent() const
    {
        QVariantList list;
        if (!m_tabWidget || !config()->get(Config::RememberLastDatabases).toBool()) {
            return list;
        }
        QStringList open;
        for (int i = 0; i < m_tabWidget->count(); ++i) {
            auto dbWidget = m_tabWidget->databaseWidgetFromIndex(i);
            if (dbWidget && dbWidget->database()) {
                open << dbWidget->database()->canonicalFilePath() << dbWidget->database()->filePath();
            }
        }
        const auto paths = config()->get(Config::LastDatabases).toStringList();
        for (const auto& path : paths) {
            if (path.isEmpty() || open.contains(path) || open.contains(QFileInfo(path).canonicalFilePath())) {
                continue;
            }
            const QFileInfo info(path);
            list << QVariantMap{{QStringLiteral("path"), path},
                                {QStringLiteral("name"), info.completeBaseName()},
                                {QStringLiteral("folder"), QDir::toNativeSeparators(info.absolutePath())}};
            if (list.size() >= MaxRecent) {
                break;
            }
        }
        return list;
    }

    void QuickChrome::openRecent(const QString& path)
    {
        // Only a path of the standard recent list
        if (m_tabWidget && !path.isEmpty() && config()->get(Config::LastDatabases).toStringList().contains(path)) {
            m_tabWidget->addDatabaseTab(path);
        }
    }

    QWidget* QuickChrome::sceneWidget() const
    {
        auto dbWidget = m_tabWidget ? m_tabWidget->currentDatabaseWidget() : nullptr;
        auto view = dbWidget ? dbWidget->findChild<QuickDatabaseView*>() : nullptr;
        if (view && view->quickWidget() && view->quickWidget()->isVisible()) {
            return view->quickWidget();
        }
        return m_panel ? m_panel->quickWidget() : nullptr;
    }

    void QuickChrome::setPanel(QuickPanel* panel)
    {
        m_panel = panel;
    }

    // Same rule as QuickDatabaseView: the style stored in the database, only while it is unlocked
    void QuickChrome::applyDatabaseStyle()
    {
        DatabaseStyle style;
        auto dbWidget = m_tabWidget ? m_tabWidget->currentDatabaseWidget() : nullptr;
        if (dbWidget && !dbWidget->isLocked() && dbWidget->database()) {
            style = DatabaseStyle::read(dbWidget->database());
        }
        const QByteArray signature =
            (style.appearance ? style.appearance->toThemeFile(QString()) : QByteArray()) + '|' + style.mode.toUtf8();
        if (signature == m_styleSignature) {
            return;
        }
        m_styleSignature = signature;
        std::optional<bool> dark;
        if (style.mode != QLatin1String("auto")) {
            dark = style.mode == QLatin1String("dark");
        }
        m_theme->setOverride(style.appearance, dark);
    }

    QAction* QuickChrome::action(const QString& name) const
    {
        return m_toolBar ? m_toolBar->window()->findChild<QAction*>(name) : nullptr;
    }

    QVariantMap QuickChrome::actions() const
    {
        QVariantMap map;
        for (const auto& name : TopBarActions) {
            if (auto a = action(name)) {
                map.insert(name,
                           QVariantMap{{QStringLiteral("enabled"), a->isEnabled()},
                                       {QStringLiteral("text"), a->text().remove(QLatin1Char('&'))},
                                       {QStringLiteral("shortcut"), a->shortcut().toString(QKeySequence::NativeText)}});
            }
        }
        return map;
    }

    void QuickChrome::trigger(const QString& actionName)
    {
        if (!TopBarActions.contains(actionName)) {
            return;
        }
        if (actionName == QStringLiteral("actionPasswordGenerator")) {
            openGenerator();
            return;
        }
        if (auto a = action(actionName); a && a->isEnabled()) {
            a->trigger();
        }
    }

    void QuickChrome::openGenerator()
    {
        QuickGeneratorDialog::open(m_toolBar ? m_toolBar->window() : nullptr);
    }

    QString QuickChrome::searchText() const
    {
        return m_searchEdit ? m_searchEdit->text() : QString();
    }

    bool QuickChrome::searchEnabled() const
    {
        return m_search && m_search->isEnabled();
    }

    void QuickChrome::setSearchText(const QString& text)
    {
        if (m_searchEdit && m_searchEdit->text() != text) {
            // textChanged starts SearchWidget's search timer, as typing does
            m_searchEdit->setText(text);
        }
    }

    bool QuickChrome::searchKey(int key, int modifiers)
    {
        if (!m_searchEdit) {
            return false;
        }
        // SearchWidget's event filter handles Escape, Down (at the end) and Copy; QLineEdit emits Return
        QKeyEvent press(QEvent::KeyPress, key, static_cast<Qt::KeyboardModifiers>(modifiers));
        m_forwarding = true;
        m_searchEdit->setCursorPosition(m_searchEdit->text().length());
        QCoreApplication::sendEvent(m_searchEdit, &press);
        m_forwarding = false;
        return press.isAccepted();
    }

    void QuickChrome::searchFocusChanged(bool focused)
    {
        if (!m_searchEdit) {
            return;
        }
        // Lets SearchWidget stop or start its clear-search timer and report lost focus, as for its own field
        QFocusEvent event(focused ? QEvent::FocusIn : QEvent::FocusOut, Qt::OtherFocusReason);
        m_forwarding = true;
        QCoreApplication::sendEvent(m_searchEdit, &event);
        m_forwarding = false;
    }

    QPoint QuickChrome::globalPos(qreal x, qreal y) const
    {
        auto widget = sceneWidget();
        return widget ? widget->mapToGlobal(QPoint(qRound(x), qRound(y))) : QCursor::pos();
    }

    void QuickChrome::showSearchOptions(qreal x, qreal y)
    {
        // SearchWidget's own menu (case sensitive, limit to group, wait for Enter)
        if (auto menu = m_search ? m_search->findChild<QMenu*>() : nullptr) {
            menu->exec(globalPos(x, y));
        }
    }

    void QuickChrome::showSearchHelp(qreal x, qreal y)
    {
        if (auto help = m_search ? m_search->findChild<PopupHelpWidget*>() : nullptr) {
            if (help->isVisible()) {
                help->hide();
            } else {
                help->show();
                help->move(globalPos(x, y));
            }
        }
    }

    void QuickChrome::showToolTip(const QString& text, qreal x, qreal y)
    {
        if (!m_panel || text.isEmpty()) {
            return;
        }
        if (!m_tip) {
            m_tip = new QuickChromeTip(m_panel, m_theme);
        }
        // Asked for by the tab strip: its own coordinates
        m_tip->present(text, m_panel->quickWidget()->mapToGlobal(QPoint(qRound(x), qRound(y))));
    }

    void QuickChrome::hideToolTip()
    {
        if (m_tip) {
            m_tip->dismiss();
        }
    }

    QVariantList QuickChrome::tabs() const
    {
        QVariantList list;
        if (!m_tabWidget) {
            return list;
        }
        for (int i = 0; i < m_tabWidget->count(); ++i) {
            auto dbWidget = m_tabWidget->databaseWidgetFromIndex(i);
            const auto db = dbWidget ? dbWidget->database() : QSharedPointer<Database>();
            const bool locked = dbWidget && dbWidget->isLocked();
            const bool modified = db && !locked && db->isModified();
            // The standard title marks unsaved changes with a trailing "*"; the bar draws a dot instead
            auto title = m_tabWidget->tabText(i).remove(QLatin1Char('&'));
            if (modified && title.endsWith(QLatin1Char('*'))) {
                title.chop(1);
            }
            list << QVariantMap{{QStringLiteral("title"), title},
                                {QStringLiteral("locked"), locked},
                                {QStringLiteral("modified"), modified},
                                // Database Settings > General > color (public, also shown while locked)
                                {QStringLiteral("color"), db ? db->publicColor() : QString()}};
        }
        return list;
    }

    int QuickChrome::currentTab() const
    {
        return m_tabWidget ? m_tabWidget->currentIndex() : -1;
    }

    void QuickChrome::selectTab(int index)
    {
        if (m_tabWidget && index >= 0 && index < m_tabWidget->count()) {
            m_tabWidget->setCurrentIndex(index);
        }
    }

    void QuickChrome::closeTab(int index)
    {
        if (m_tabWidget && index >= 0 && index < m_tabWidget->count()) {
            // Asks to save, as closing the tab does
            m_tabWidget->closeDatabaseTab(index);
        }
    }

    bool QuickChrome::eventFilter(QObject* watched, QEvent* event)
    {
        if (watched == m_tabWidget && event->type() == QEvent::ChildPolished) {
            // Just before the wizard is shown: the Modern page covers it from its first frame
            auto child = static_cast<QChildEvent*>(event)->child();
            if (auto wizard = qobject_cast<NewDatabaseWizard*>(child)) {
                QuickNewDatabase::install(wizard);
            }
        } else if (m_tabWidget && watched == m_tabWidget->tabBar() && event->type() == QEvent::Show) {
            QTimer::singleShot(0, m_tabWidget->tabBar(), &QWidget::hide);
            emit tabsChanged();
        } else if (watched == m_search && event->type() == QEvent::EnabledChange) {
            emit searchEnabledChanged();
        } else if (watched == m_searchEdit && event->type() == QEvent::FocusIn && !m_forwarding) {
            // Cmd+F and "focus search" give the hidden line edit focus: move it to the QML field of the
            // database view on screen
            // Deferred: changing focus while the focus-in event is delivered is not reliable
            QTimer::singleShot(0, this, [this] {
                if (auto widget = sceneWidget()) {
                    widget->setFocus(Qt::ShortcutFocusReason);
                }
                emit focusSearchRequested();
            });
        }
        return QObject::eventFilter(watched, event);
    }

    QuickGeneratorDialog::QuickGeneratorDialog(QWidget* parent)
        : QDialog(parent)
        , m_generator(new QuickPasswordGenerator(this))
        , m_panel(new QuickPanel(QStringLiteral("GeneratorWindow.qml"),
                                 {{QStringLiteral("generatorSession"), m_generator}, {QStringLiteral("dialog"), this}},
                                 this))
    {
        setObjectName(QStringLiteral("modernQuickGeneratorDialog"));
        setWindowTitle(tr("Password Generator"));
        setAttribute(Qt::WA_DeleteOnClose);
        auto layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->addWidget(m_panel);
        setFixedWidth(480);
        resize(480, 420);
    }

    void QuickGeneratorDialog::fitHeight(int height)
    {
        if (height > 0) {
            setFixedHeight(height);
        }
    }

    QuickGeneratorDialog* QuickGeneratorDialog::open(QWidget* parent)
    {
        if (auto existing = parent ? parent->findChild<QuickGeneratorDialog*>() : nullptr) {
            existing->raise();
            existing->activateWindow();
            return existing;
        }
        auto dialog = new QuickGeneratorDialog(parent);
        dialog->show();
        return dialog;
    }
} // namespace ModernUI
