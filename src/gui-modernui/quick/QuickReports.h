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

#ifndef KEEPASSXC_MODERNUI_QUICKREPORTS_H
#define KEEPASSXC_MODERNUI_QUICKREPORTS_H

#include <QList>
#include <QObject>
#include <QPointer>
#include <QVariantList>

class DatabaseWidget;
class Entry;

namespace ModernUI
{
    class QuickBridge;

    /**
     * Database reports for the Qt Quick renderer (presentation only).
     *
     * The data comes from the same core classes the Widgets reports use: HealthChecker (health check),
     * DatabaseStats (statistics), the passkey attribute (passkeys) and the KeePassXC-Browser custom data
     * (browser statistics). Rows hold titles, paths, scores and reasons only, never a password.
     *
     * Each list is addressed by a kind ("health", "passkeys", "browser") and a row; actions apply to the
     * entry behind that row and recalculate the lists.
     */
    class QuickReports : public QObject
    {
        Q_OBJECT
        Q_PROPERTY(QVariantList health READ health NOTIFY reportsChanged)
        Q_PROPERTY(QVariantList statistics READ statistics NOTIFY reportsChanged)
        Q_PROPERTY(QVariantList passkeys READ passkeys NOTIFY reportsChanged)
        Q_PROPERTY(QVariantList browser READ browser NOTIFY reportsChanged)
        Q_PROPERTY(bool anyExcluded READ anyExcluded NOTIFY reportsChanged)
        Q_PROPERTY(bool showExcluded READ showExcluded WRITE setShowExcluded NOTIFY filtersChanged)
        Q_PROPERTY(bool showExpired READ showExpired WRITE setShowExpired NOTIFY filtersChanged)
        Q_PROPERTY(bool browserUrlsOnly READ browserUrlsOnly WRITE setBrowserUrlsOnly NOTIFY filtersChanged)
        Q_PROPERTY(bool browserSettingsOnly READ browserSettingsOnly WRITE setBrowserSettingsOnly NOTIFY filtersChanged)
        Q_PROPERTY(bool passkeysAvailable READ passkeysAvailable CONSTANT)
        Q_PROPERTY(bool browserAvailable READ browserAvailable CONSTANT)

    public:
        explicit QuickReports(DatabaseWidget* dbWidget, QuickBridge* bridge, QObject* parent = nullptr);

        QVariantList health() const;
        QVariantList statistics() const;
        QVariantList passkeys() const;
        QVariantList browser() const;
        bool anyExcluded() const;

        bool showExcluded() const;
        void setShowExcluded(bool show);
        bool showExpired() const;
        void setShowExpired(bool show);
        bool browserUrlsOnly() const;
        void setBrowserUrlsOnly(bool only);
        bool browserSettingsOnly() const;
        void setBrowserSettingsOnly(bool only);

        bool passkeysAvailable() const;
        bool browserAvailable() const;

        Q_INVOKABLE void refresh();
        // Closes the reports and opens the entry in the Qt Quick editor
        Q_INVOKABLE void edit(const QString& kind, int row);
        Q_INVOKABLE bool excluded(const QString& kind, int row) const;
        Q_INVOKABLE void setExcluded(const QString& kind, int row, bool exclude);
        Q_INVOKABLE void expire(const QString& kind, int row);
        // Moves the entry to the recycle bin (or deletes it) with the usual confirmation
        Q_INVOKABLE void remove(const QString& kind, int row);
        Q_INVOKABLE void removePluginData(int row);
        Q_INVOKABLE void exportPasskey(int row);
        Q_INVOKABLE void importPasskey();

    signals:
        void reportsChanged();
        void filtersChanged();

    private:
        Entry* entryAt(const QString& kind, int row) const;
        void calculateHealth();
        void calculateStatistics();
        void calculatePasskeys();
        void calculateBrowser();

        QPointer<DatabaseWidget> m_dbWidget;
        QPointer<QuickBridge> m_bridge;
        QVariantList m_health;
        QVariantList m_statistics;
        QVariantList m_passkeys;
        QVariantList m_browser;
        QList<QPointer<Entry>> m_healthEntries;
        QList<QPointer<Entry>> m_passkeyEntries;
        QList<QPointer<Entry>> m_browserEntries;
        bool m_anyExcluded = false;
        bool m_showExcluded = false;
        bool m_showExpired = false;
        bool m_browserUrlsOnly = true;
        bool m_browserSettingsOnly = false;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_QUICKREPORTS_H
