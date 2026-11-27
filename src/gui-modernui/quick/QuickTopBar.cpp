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
#include <QKeyEvent>
#include <QLayout>
#include <QLineEdit>
#include <QMenu>
#include <QQuickItem>
#include <QQuickWidget>
#include <QTabBar>
#include <QTimer>
#include <QToolBar>
#include <QToolTip>
#include <QVBoxLayout>

#include "QuickPanel.h"
#include "QuickPasswordGenerator.h"
#include "gui/DatabaseTabWidget.h"
#include "gui/DatabaseWidget.h"
#include "gui/SearchWidget.h"
#include "gui/widgets/PopupHelpWidget.h"

namespace ModernUI
{
    namespace
    {
        // Actions shown in the top bar, in display order (others stay in the menus with their shortcuts)
        const QStringList TopBarActions = {QStringLiteral("actionDatabaseOpen"),
                                           QStringLiteral("actionDatabaseSave"),
                                           QStringLiteral("actionLockDatabaseToolbar"),
                                           QStringLiteral("actionPasswordGenerator"),
                                           QStringLiteral("actionEntryNew")};
    } // namespace

    QuickChrome::QuickChrome(QToolBar* toolBar, QTabWidget* tabWidget, SearchWidget* search, QObject* parent)
        : QObject(parent)
        , m_toolBar(toolBar)
        , m_tabWidget(qobject_cast<DatabaseTabWidget*>(tabWidget))
        , m_search(search)
        , m_searchEdit(search ? search->findChild<QLineEdit*>(QStringLiteral("searchEdit")) : nullptr)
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
            auto refresh = [this] { QTimer::singleShot(0, this, &QuickChrome::tabsChanged); };
            connect(m_tabWidget, &QTabWidget::currentChanged, this, refresh);
            connect(m_tabWidget, &DatabaseTabWidget::tabNameChanged, this, refresh);
            connect(m_tabWidget, &DatabaseTabWidget::databaseLocked, this, refresh);
            connect(m_tabWidget, &DatabaseTabWidget::databaseUnlocked, this, refresh);
            connect(m_tabWidget, &DatabaseTabWidget::databaseOpened, this, refresh);
            connect(m_tabWidget, &DatabaseTabWidget::databaseClosed, this, refresh);
            connect(m_tabWidget->tabBar(), &QTabBar::tabMoved, this, refresh);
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
        auto panel = new QuickPanel(QStringLiteral("TopBar.qml"), {{QStringLiteral("chrome"), chrome}}, toolBar);
        panel->setObjectName(QStringLiteral("modernQuickTopBar"));
        panel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        panel->setFixedHeight(56);
        chrome->setPanel(panel);
        // Destroyed with the panel, after its scene
        chrome->setParent(panel);
        toolBar->addWidget(panel);
    }

    void QuickChrome::setPanel(QuickPanel* panel)
    {
        m_panel = panel;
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
        return m_panel && m_panel->quickWidget() ? m_panel->quickWidget()->mapToGlobal(QPoint(qRound(x), qRound(y)))
                                                 : QCursor::pos();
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
        // Native tooltip: a Qt Quick one cannot extend below the bar
        QToolTip::showText(globalPos(x, y), text, m_panel ? m_panel->quickWidget() : nullptr);
    }

    void QuickChrome::hideToolTip()
    {
        QToolTip::hideText();
    }

    QVariantList QuickChrome::tabs() const
    {
        QVariantList list;
        if (!m_tabWidget) {
            return list;
        }
        for (int i = 0; i < m_tabWidget->count(); ++i) {
            auto dbWidget = m_tabWidget->databaseWidgetFromIndex(i);
            list << QVariantMap{{QStringLiteral("title"), m_tabWidget->tabText(i).remove(QLatin1Char('&'))},
                                {QStringLiteral("locked"), dbWidget && dbWidget->isLocked()}};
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
        if (m_tabWidget && watched == m_tabWidget->tabBar() && event->type() == QEvent::Show) {
            QTimer::singleShot(0, m_tabWidget->tabBar(), &QWidget::hide);
            emit tabsChanged();
        } else if (watched == m_search && event->type() == QEvent::EnabledChange) {
            emit searchEnabledChanged();
        } else if (watched == m_searchEdit && event->type() == QEvent::FocusIn && !m_forwarding) {
            // Cmd+F and "focus search" give the hidden line edit focus: move it to the QML field
            // Deferred: changing focus while the focus-in event is delivered is not reliable
            QTimer::singleShot(0, this, [this] {
                if (m_panel && m_panel->quickWidget()) {
                    m_panel->quickWidget()->setFocus(Qt::ShortcutFocusReason);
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
