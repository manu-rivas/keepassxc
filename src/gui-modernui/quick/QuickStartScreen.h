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

#ifndef KEEPASSXC_MODERNUI_QUICKSTARTSCREEN_H
#define KEEPASSXC_MODERNUI_QUICKSTARTSCREEN_H

#include <QObject>
#include <QPointer>
#include <QSet>
#include <QVariantList>

class QWidget;
class WelcomeWidget;

namespace ModernUI
{
    class QuickPanel;

    /**
     * Start screen of the Modern UI, shown when no database is open (context property "start" of
     * StartScreen.qml).
     *
     * Presentation only. The QML page covers the page of the standard WelcomeWidget and emits that widget's own
     * signals, which MainWindow already handles: creating, opening and importing a database are upstream
     * code, unchanged. The recent databases are the standard list (Config::LastDatabases); a path coming
     * from QML is only opened or forgotten when it is in that list.
     *
     * recent: [{path, name, folder, missing}], most recent first. File paths only; nothing is read from the
     * files (whether each one exists is looked up on a worker thread, so a slow volume cannot stall the page).
     */
    class QuickStartScreen : public QObject
    {
        Q_OBJECT
        Q_PROPERTY(QVariantList recent READ recent NOTIFY recentChanged)
        Q_PROPERTY(QString version READ version CONSTANT)

    public:
        // Draws the Modern start page over the standard one (idempotent). Returns nullptr when the QML scene
        // cannot be loaded; the standard page then stays.
        static QuickStartScreen* install(WelcomeWidget* welcome);

        QVariantList recent() const;
        QString version() const;

        Q_INVOKABLE void newDatabase();
        Q_INVOKABLE void openDatabase();
        Q_INVOKABLE void importFile();
        Q_INVOKABLE void openRecent(const QString& path);
        // Removes the path from the recent list (the file is not touched)
        Q_INVOKABLE void forgetRecent(const QString& path);
        // Opens the folder of the file in the system's file manager
        Q_INVOKABLE void showRecentFolder(const QString& path);
        Q_INVOKABLE void copyRecentPath(const QString& path);

    signals:
        void recentChanged();
        // The page was shown: it takes the keyboard
        void shown();

    protected:
        bool eventFilter(QObject* watched, QEvent* event) override;

    private:
        explicit QuickStartScreen(WelcomeWidget* welcome);
        QStringList paths() const;
        void checkMissing();

        QPointer<WelcomeWidget> m_welcome;
        // The page of the main window that holds the standard widget
        QPointer<QWidget> m_host;
        QuickPanel* m_panel = nullptr;
        QSet<QString> m_missing;
        // Only the answer of the latest lookup is used
        int m_checkSerial = 0;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_QUICKSTARTSCREEN_H
