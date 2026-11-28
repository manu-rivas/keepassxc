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

#ifndef KEEPASSXC_MODERNUI_QUICKDATABASEVIEW_H
#define KEEPASSXC_MODERNUI_QUICKDATABASEVIEW_H

#include <QPointer>
#include <QWidget>

class DatabaseWidget;
class EntryView;
class GroupView;
class TagView;
class QQmlContext;
class QQmlEngine;
class QQuickItem;
class QQuickWidget;

namespace ModernUI
{
    class QuickBridge;
    class QuickTheme;

    /**
     * Qt Quick rendering of the Modern three-column view (sidebar | entries | details), hosted in a
     * QQuickWidget inside DatabaseView. Used in the Modern interface mode.
     *
     * All database tabs share one QML engine (types, components and images are loaded once); each view
     * gets its own context with its own "kpxc" bridge. The QML scene only presents data and sends requests
     * through QuickBridge; the DatabaseWidget keeps owning the database, models, selection, actions and
     * lock lifecycle. If the scene fails to load, isReady() is false and DatabaseView keeps its Widgets
     * columns.
     */
    class QuickDatabaseView : public QWidget
    {
        Q_OBJECT

    public:
        QuickDatabaseView(DatabaseWidget* dbWidget,
                          GroupView* groupView,
                          TagView* tagView,
                          EntryView* entryView,
                          QWidget* parent = nullptr);
        ~QuickDatabaseView() override;

        bool isReady() const;

        QQuickWidget* quickWidget() const;
        QQuickItem* rootItem() const;
        QuickBridge* bridge() const;

        // The engine shared by every Qt Quick view (created on first use) and its theme object
        static QQmlEngine* sharedEngine();
        static QuickTheme* sharedTheme();
        // Re-reads the theme for all Qt Quick views
        static void refreshTheme();
        // Requests for remote or non-resource URLs that the engine refused (the scene is offline); for tests
        static int blockedRequests();
        // Collects what the scene no longer references (called after a database locks)
        static void releaseMemory();
        // Views using the shared engine hold a reference; the engine is destroyed with the last one, before
        // QApplication goes away (destroying it during ~QApplication can block on its image reader thread).
        static void acquireEngine();
        static void releaseEngine();

    protected:
        bool eventFilter(QObject* watched, QEvent* event) override;

    private:
        void updateClearColor();

        QQuickWidget* m_quick;
        QuickBridge* m_bridge;
        QQmlContext* m_context;
        // This view's own theme: the application's, or the style of its database (QuickDatabaseStyle.h)
        QuickTheme* m_theme = nullptr;
        QPointer<DatabaseWidget> m_dbWidget;
        void applyDatabaseStyle();
        QByteArray m_styleSignature = QByteArrayLiteral("-");
        QPointer<QQuickItem> m_root;
        int m_imageKey;
        bool m_ready = false;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_QUICKDATABASEVIEW_H
