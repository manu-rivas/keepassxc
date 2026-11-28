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

#include "QuickStartScreen.h"

#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QEvent>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QGuiApplication>
#include <QQuickItem>
#include <QQuickWidget>
#include <QTimer>
#include <QUrl>
#include <QtConcurrent>

#include "config-keepassx.h"
#include "core/Config.h"
#include "gui-modernui/quick/QuickPanel.h"
#include "gui-modernui/quick/QuickTopBar.h"
#include "gui/WelcomeWidget.h"

namespace ModernUI
{
    namespace
    {
        const char* const PanelName = "modernQuickStart";

        // "/Users/me/Documents" is shown as "~/Documents"
        QString shortFolder(const QString& folder)
        {
            const auto home = QDir::homePath();
            if (!home.isEmpty() && home != QLatin1String("/")) {
                if (folder == home) {
                    return QStringLiteral("~");
                }
                if (folder.startsWith(home + QLatin1Char('/'))) {
                    return QLatin1Char('~') + folder.mid(home.length());
                }
            }
            return folder;
        }
    } // namespace

    QuickStartScreen* QuickStartScreen::install(WelcomeWidget* welcome)
    {
        if (!welcome) {
            return nullptr;
        }
        // The standard widget is a small box centered in its page: the panel covers the whole page
        auto host = welcome->parentWidget() ? welcome->parentWidget() : welcome;
        if (auto existing = host->findChild<QuickStartScreen*>()) {
            return existing;
        }
        auto screen = new QuickStartScreen(welcome);
        auto panel =
            new QuickPanel(QStringLiteral("StartScreen.qml"),
                           {{QStringLiteral("start"), screen}, {QStringLiteral("chrome"), QuickChrome::shared()}},
                           host);
        if (!panel->rootItem()) {
            qWarning("Modern UI: the Qt Quick start screen could not be loaded; using the standard one.");
            delete panel;
            delete screen;
            return nullptr;
        }
        panel->setObjectName(QString::fromLatin1(PanelName));
        screen->m_panel = panel;
        screen->m_host = host;
        // Destroyed with the panel, after its scene
        screen->setParent(panel);
        host->installEventFilter(screen);
        // The standard page stays under the panel; nothing of it may take the keyboard
        welcome->setFocusPolicy(Qt::NoFocus);
        for (auto widget : welcome->findChildren<QWidget*>()) {
            widget->setFocusPolicy(Qt::NoFocus);
        }
        panel->setGeometry(host->rect());
        panel->raise();
        panel->show();
        return screen;
    }

    QuickStartScreen::QuickStartScreen(WelcomeWidget* welcome)
        : QObject(welcome)
        , m_welcome(welcome)
    {
        welcome->installEventFilter(this);
        connect(config(), &Config::changed, this, [this](Config::ConfigKey key) {
            if (key == Config::LastDatabases || key == Config::RememberLastDatabases) {
                emit recentChanged();
                checkMissing();
            }
        });
    }

    bool QuickStartScreen::eventFilter(QObject* watched, QEvent* event)
    {
        if (m_panel && m_host && (watched == m_host || watched == m_welcome)) {
            if (event->type() == QEvent::Resize && watched == m_host) {
                m_panel->setGeometry(m_host->rect());
            } else if (event->type() == QEvent::Show && watched == m_welcome) {
                m_panel->setGeometry(m_host->rect());
                m_panel->raise();
                emit recentChanged();
                checkMissing();
                QTimer::singleShot(0, m_panel, [this] {
                    if (m_panel && m_panel->isVisible()) {
                        m_panel->quickWidget()->setFocus();
                        emit shown();
                    }
                });
            }
        }
        return QObject::eventFilter(watched, event);
    }

    QStringList QuickStartScreen::paths() const
    {
        return config()->get(Config::LastDatabases).toStringList();
    }

    QVariantList QuickStartScreen::recent() const
    {
        QVariantList list;
        const auto all = paths();
        for (const auto& path : all) {
            if (path.isEmpty()) {
                continue;
            }
            const QFileInfo info(path);
            list << QVariantMap{{QStringLiteral("path"), path},
                                {QStringLiteral("name"), info.completeBaseName()},
                                {QStringLiteral("folder"), shortFolder(info.absolutePath())},
                                {QStringLiteral("missing"), m_missing.contains(path)}};
        }
        return list;
    }

    // Which of the recent files are gone. On a worker thread: a path on a volume that does not answer
    // (a network share) would otherwise freeze the window.
    void QuickStartScreen::checkMissing()
    {
        const auto all = paths();
        const int serial = ++m_checkSerial;
        auto watcher = new QFutureWatcher<QSet<QString>>(this);
        connect(watcher, &QFutureWatcher<QSet<QString>>::finished, this, [this, watcher, serial] {
            watcher->deleteLater();
            if (serial != m_checkSerial) {
                return;
            }
            const auto missing = watcher->result();
            if (missing != m_missing) {
                m_missing = missing;
                emit recentChanged();
            }
        });
        watcher->setFuture(QtConcurrent::run([all] {
            QSet<QString> missing;
            for (const auto& path : all) {
                if (!path.isEmpty() && !QFileInfo::exists(path)) {
                    missing.insert(path);
                }
            }
            return missing;
        }));
    }

    QString QuickStartScreen::version() const
    {
        return QStringLiteral(KEEPASSXC_VERSION);
    }

    void QuickStartScreen::newDatabase()
    {
        if (m_welcome) {
            emit m_welcome->newDatabase();
        }
    }

    void QuickStartScreen::openDatabase()
    {
        if (m_welcome) {
            emit m_welcome->openDatabase();
        }
    }

    void QuickStartScreen::importFile()
    {
        if (m_welcome) {
            emit m_welcome->importFile();
        }
    }

    void QuickStartScreen::openRecent(const QString& path)
    {
        if (m_welcome && !path.isEmpty() && paths().contains(path)) {
            emit m_welcome->openDatabaseFile(path);
        }
    }

    void QuickStartScreen::forgetRecent(const QString& path)
    {
        // As Delete does in the standard list
        auto all = paths();
        if (path.isEmpty() || !config()->get(Config::RememberLastDatabases).toBool() || !all.removeOne(path)) {
            return;
        }
        // Config::changed refreshes the page
        config()->set(Config::LastDatabases, all);
    }

    void QuickStartScreen::showRecentFolder(const QString& path)
    {
        if (!path.isEmpty() && paths().contains(path)) {
            QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
        }
    }

    void QuickStartScreen::copyRecentPath(const QString& path)
    {
        // A file path, not a secret: the plain clipboard, with no clearing timer
        if (!path.isEmpty() && paths().contains(path)) {
            QGuiApplication::clipboard()->setText(QDir::toNativeSeparators(path));
        }
    }
} // namespace ModernUI
