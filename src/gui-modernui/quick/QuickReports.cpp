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

#include "QuickReports.h"
#include "QuickSession.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "config-keepassx.h"

#include "QuickBridge.h"
#include "core/Clock.h"
#include "core/CustomData.h"
#include "core/DatabaseStats.h"
#include "core/Entry.h"
#include "core/EntryAttributes.h"
#include "core/Group.h"
#include "core/Metadata.h"
#include "core/PasswordHealth.h"
#include "gui-modernui/quick/QuickMessageBox.h"
#include "gui/DatabaseWidget.h"
#include "gui/GuiTools.h"
#include "gui/MessageBox.h"

#ifdef KPXC_FEATURE_BROWSER
#include "browser/BrowserService.h"
#include "browser/PasskeyUtils.h"
#include "gui/passkeys/PasskeyExporter.h"
#include "gui/passkeys/PasskeyImporter.h"
#endif

namespace ModernUI
{
    namespace
    {
        // Entries the reports look at: everything outside the recycle bin (as the Widgets reports)
        template <typename F> void forEachReportedEntry(const QSharedPointer<Database>& db, F callback)
        {
            for (auto group : db->rootGroup()->groupsRecursive(true)) {
                if (group->isRecycled()) {
                    continue;
                }
                for (auto entry : group->entries()) {
                    if (!entry->isRecycled()) {
                        callback(group, entry);
                    }
                }
            }
        }

        QString groupPath(const Group* group)
        {
            return group->hierarchy().join(QStringLiteral("/"));
        }

        QString entryAvatar(const Entry* entry, int imageKey)
        {
            return QStringLiteral("avatar/%1/%2/%3")
                .arg(QString::number(imageKey),
                     entry->uuidToHex(),
                     QString::number(entry->timeInfo().lastModificationTime().toSecsSinceEpoch()));
        }
    } // namespace

    QuickReports::QuickReports(DatabaseWidget* dbWidget, QuickBridge* bridge, QObject* parent)
        : QObject(parent)
        , m_dbWidget(dbWidget)
        , m_bridge(bridge)
    {
        refresh();
    }

    QVariantList QuickReports::health() const
    {
        return m_health;
    }

    QVariantList QuickReports::statistics() const
    {
        return m_statistics;
    }

    QVariantList QuickReports::passkeys() const
    {
        return m_passkeys;
    }

    QVariantList QuickReports::browser() const
    {
        return m_browser;
    }

    bool QuickReports::anyExcluded() const
    {
        return m_anyExcluded;
    }

    bool QuickReports::showExcluded() const
    {
        return m_showExcluded;
    }

    void QuickReports::setShowExcluded(bool show)
    {
        if (m_showExcluded != show) {
            m_showExcluded = show;
            emit filtersChanged();
            refresh();
        }
    }

    bool QuickReports::showExpired() const
    {
        return m_showExpired;
    }

    void QuickReports::setShowExpired(bool show)
    {
        if (m_showExpired != show) {
            m_showExpired = show;
            emit filtersChanged();
            refresh();
        }
    }

    bool QuickReports::browserUrlsOnly() const
    {
        return m_browserUrlsOnly;
    }

    void QuickReports::setBrowserUrlsOnly(bool only)
    {
        if (m_browserUrlsOnly != only) {
            m_browserUrlsOnly = only;
            emit filtersChanged();
            refresh();
        }
    }

    bool QuickReports::browserSettingsOnly() const
    {
        return m_browserSettingsOnly;
    }

    void QuickReports::setBrowserSettingsOnly(bool only)
    {
        if (m_browserSettingsOnly != only) {
            m_browserSettingsOnly = only;
            emit filtersChanged();
            refresh();
        }
    }

    bool QuickReports::passkeysAvailable() const
    {
#ifdef KPXC_FEATURE_BROWSER
        return true;
#else
        return false;
#endif
    }

    bool QuickReports::browserAvailable() const
    {
        return passkeysAvailable();
    }

    void QuickReports::refresh()
    {
        m_health.clear();
        m_statistics.clear();
        m_passkeys.clear();
        m_browser.clear();
        m_healthEntries.clear();
        m_passkeyEntries.clear();
        m_browserEntries.clear();
        m_anyExcluded = false;
        if (m_dbWidget && m_dbWidget->database() && !m_dbWidget->isLocked()) {
            calculateHealth();
            calculateStatistics();
            calculatePasskeys();
            calculateBrowser();
        }
        emit reportsChanged();
    }

    // Same selection and order as ReportsWidgetHealthcheck: entries with a password whose quality is
    // below "good", worst score first.
    void QuickReports::calculateHealth()
    {
        const auto db = m_dbWidget->database();
        const HealthChecker checker(db);
        struct Item
        {
            Group* group;
            Entry* entry;
            QSharedPointer<PasswordHealth> health;
        };
        QList<Item> items;
        forEachReportedEntry(db, [&](Group* group, Entry* entry) {
            if (entry->password().isEmpty()) {
                return;
            }
            const auto health = checker.evaluate(entry);
            if (entry->excludeFromReports()) {
                m_anyExcluded = true;
            }
            if (health->quality() < PasswordHealth::Quality::Good) {
                items.append({group, entry, health});
            }
        });
        std::stable_sort(items.begin(), items.end(), [](const Item& a, const Item& b) {
            return a.health->score() < b.health->score();
        });

        const int imageKey = m_bridge ? m_bridge->imageKey() : 0;
        for (const auto& item : items) {
            const bool excluded = item.entry->excludeFromReports();
            if ((!m_showExcluded && excluded) || (!m_showExpired && item.entry->isExpired())) {
                continue;
            }
            QVariantMap row;
            row.insert(QStringLiteral("title"), item.entry->title());
            row.insert(QStringLiteral("path"), groupPath(item.group));
            row.insert(QStringLiteral("avatar"), entryAvatar(item.entry, imageKey));
            row.insert(QStringLiteral("score"), item.health->score());
            row.insert(QStringLiteral("quality"), static_cast<int>(item.health->quality()));
            row.insert(QStringLiteral("reason"), item.health->scoreReason());
            row.insert(QStringLiteral("details"), item.health->scoreDetails());
            row.insert(QStringLiteral("excluded"), excluded);
            row.insert(QStringLiteral("expired"), item.entry->isExpired());
            m_health.append(row);
            m_healthEntries.append(item.entry);
        }
    }

    // Same rows, values and warnings as ReportsWidgetStatistics::calculateStats()
    void QuickReports::calculateStatistics()
    {
        const auto db = m_dbWidget->database();
        const DatabaseStats stats(db);
        auto add = [this](const QString& name, const QString& value, bool bad = false, const QString& msg = {}) {
            m_statistics.append(QVariantMap{{QStringLiteral("name"), name},
                                            {QStringLiteral("value"), value},
                                            {QStringLiteral("bad"), bad},
                                            {QStringLiteral("message"), bad ? msg : QString()}});
        };
        add(tr("Database name"), db->metadata()->name());
        add(tr("Description"), db->metadata()->description());
        add(tr("Location"), db->filePath());
        add(tr("Database created"), Clock::toString(db->rootGroup()->timeInfo().creationTime()));
        add(tr("Last saved"), Clock::toString(stats.modified));
        add(tr("Unsaved changes"),
            db->isModified() ? tr("yes") : tr("no"),
            db->isModified(),
            tr("The database was modified, but the changes have not yet been saved to disk."));
        add(tr("Number of groups"), QString::number(stats.groupCount));
        add(tr("Number of entries"), QString::number(stats.entryCount));
        add(tr("Number of expired entries"),
            QString::number(stats.expiredEntries),
            stats.isAnyExpired(),
            tr("The database contains entries that have expired."));
        add(tr("Unique passwords"), QString::number(stats.uniquePasswords));
        add(tr("Non-unique passwords"),
            QString::number(stats.reusedPasswords),
            stats.areTooManyPwdsReused(),
            tr("More than 10% of passwords are reused. Use unique passwords when possible."));
        add(tr("Maximum password reuse"),
            QString::number(stats.maxPwdReuse()),
            stats.arePwdsReusedTooOften(),
            tr("Some passwords are used more than three times. Use unique passwords when possible."));
        add(tr("Number of short passwords"),
            QString::number(stats.shortPasswords),
            stats.shortPasswords > 0,
            tr("Recommended minimum password length is at least 8 characters."));
        add(tr("Number of weak passwords"),
            QString::number(stats.weakPasswords),
            stats.weakPasswords > 0,
            tr("Recommend using long, randomized passwords with a rating of 'good' or 'excellent'."));
        add(tr("Entries excluded from reports"),
            QString::number(stats.excludedEntries),
            stats.excludedEntries > 0,
            tr("Excluding entries from reports, e. g. because they are known to have a poor password, isn't "
               "necessarily a problem but you should keep an eye on them."));
        add(tr("Average password length"),
            tr("%1 character(s)", "", stats.averagePwdLength()).arg(stats.averagePwdLength()),
            stats.isAvgPwdTooShort(),
            tr("Average password length is less than ten characters. Longer passwords provide more security."));
        add(tr("Number of passkeys"), QString::number(stats.numberOfPasskeys));
        add(tr("Entries with TOTP setup"), QString::number(stats.numberOfTotpEntries));
    }

    // Same selection as ReportsWidgetPasskeys::updateEntries(); the private key is only tested for presence
    void QuickReports::calculatePasskeys()
    {
#ifdef KPXC_FEATURE_BROWSER
        const int imageKey = m_bridge ? m_bridge->imageKey() : 0;
        forEachReportedEntry(m_dbWidget->database(), [&](Group* group, Entry* entry) {
            if (!entry->attributes()->hasKey(EntryAttributes::KPEX_PASSKEY_PRIVATE_KEY_PEM)) {
                return;
            }
            if (!m_showExpired && entry->isExpired()) {
                return;
            }
            QVariantMap row;
            row.insert(QStringLiteral("title"), entry->title());
            row.insert(QStringLiteral("path"), groupPath(group));
            row.insert(QStringLiteral("avatar"), entryAvatar(entry, imageKey));
            row.insert(QStringLiteral("username"), passkeyUtils()->getUsernameFromEntry(entry));
            row.insert(QStringLiteral("relyingParty"),
                       entry->attributes()->value(EntryAttributes::KPEX_PASSKEY_RELYING_PARTY));
            row.insert(QStringLiteral("urls"), entry->getAllUrls());
            row.insert(QStringLiteral("expired"), entry->isExpired());
            m_passkeys.append(row);
            m_passkeyEntries.append(entry);
        });
#endif
    }

    // Same selection and filters as ReportsWidgetBrowserStatistics::calculateBrowserStatistics()
    void QuickReports::calculateBrowser()
    {
#ifdef KPXC_FEATURE_BROWSER
        const int imageKey = m_bridge ? m_bridge->imageKey() : 0;
        forEachReportedEntry(m_dbWidget->database(), [&](Group* group, Entry* entry) {
            const auto urls = entry->getAllUrls();
            const bool hasSettings = entry->customData()->contains(BrowserService::KEEPASSXCBROWSER_NAME);
            if ((!m_showExpired && entry->isExpired()) || (m_browserUrlsOnly && urls.isEmpty())
                || (m_browserSettingsOnly && !hasSettings)) {
                return;
            }
            QStringList allowed;
            QStringList denied;
            if (hasSettings) {
                const auto doc =
                    QJsonDocument::fromJson(entry->customData()->value(BrowserService::KEEPASSXCBROWSER_NAME).toUtf8());
                const auto object = doc.object();
                for (const auto& value : object.value(QStringLiteral("Allow")).toArray()) {
                    if (!value.toString().isEmpty()) {
                        allowed << value.toString();
                    }
                }
                for (const auto& value : object.value(QStringLiteral("Deny")).toArray()) {
                    if (!value.toString().isEmpty()) {
                        denied << value.toString();
                    }
                }
            }
            QVariantMap row;
            row.insert(QStringLiteral("title"), entry->title());
            row.insert(QStringLiteral("path"), groupPath(group));
            row.insert(QStringLiteral("avatar"), entryAvatar(entry, imageKey));
            row.insert(QStringLiteral("urls"), urls);
            row.insert(QStringLiteral("hasSettings"), hasSettings);
            row.insert(QStringLiteral("allowed"), allowed);
            row.insert(QStringLiteral("denied"), denied);
            row.insert(QStringLiteral("excluded"), entry->excludeFromReports());
            row.insert(QStringLiteral("expired"), entry->isExpired());
            m_browser.append(row);
            m_browserEntries.append(entry);
        });
#endif
    }

    Entry* QuickReports::entryAt(const QString& kind, int row) const
    {
        const QList<QPointer<Entry>>* list = nullptr;
        if (kind == QLatin1String("health")) {
            list = &m_healthEntries;
        } else if (kind == QLatin1String("passkeys")) {
            list = &m_passkeyEntries;
        } else if (kind == QLatin1String("browser")) {
            list = &m_browserEntries;
        }
        return list && row >= 0 && row < list->size() ? list->at(row).data() : nullptr;
    }

    void QuickReports::edit(const QString& kind, int row)
    {
        auto entry = entryAt(kind, row);
        if (entry && m_bridge) {
            m_bridge->closePage();
            m_bridge->openEditor(entry);
        }
    }

    bool QuickReports::excluded(const QString& kind, int row) const
    {
        auto entry = entryAt(kind, row);
        return entry && entry->excludeFromReports();
    }

    void QuickReports::setExcluded(const QString& kind, int row, bool exclude)
    {
        if (auto entry = entryAt(kind, row)) {
            entry->setExcludeFromReports(exclude);
            refresh();
        }
    }

    void QuickReports::expire(const QString& kind, int row)
    {
        if (auto entry = entryAt(kind, row)) {
            entry->expireNow();
            refresh();
        }
    }

    void QuickReports::remove(const QString& kind, int row)
    {
        auto entry = entryAt(kind, row);
        if (entry && m_dbWidget) {
            m_dbWidget->deleteEntries({entry});
            refresh();
        }
    }

    void QuickReports::removePluginData(int row)
    {
#ifdef KPXC_FEATURE_BROWSER
        auto entry = entryAt(QStringLiteral("browser"), row);
        if (entry && GuiTools::confirmDeletePluginData(m_dbWidget, {entry})) {
            browserService()->removePluginData(entry);
            refresh();
        }
#else
        Q_UNUSED(row);
#endif
    }

    // Same confirmation and exporter as ReportsWidgetPasskeys::exportPasskey()
    void QuickReports::exportPasskey(int row)
    {
        // Closed while one of the dialogs below was open (lock, reload, another page): stop there
        SessionCall call(this);
#ifdef KPXC_FEATURE_BROWSER
        auto entry = entryAt(QStringLiteral("passkeys"), row);
        if (!entry || !m_dbWidget) {
            return;
        }
        auto answer =
            QuickMessageBox::question(m_dbWidget,
                                      tr("Export Confirmation"),
                                      tr("The passkey file will be vulnerable to theft and unauthorized use, if "
                                         "left unsecured. Are you sure you want to continue?"),
                                      MessageBox::Yes | MessageBox::No,
                                      MessageBox::No);
        if (call.abandoned()) {
            return;
        }
        if (answer != MessageBox::Yes) {
            return;
        }
        PasskeyExporter exporter(m_dbWidget);
        exporter.showExportDialog({entry});
#else
        Q_UNUSED(row);
#endif
    }

    void QuickReports::importPasskey()
    {
#ifdef KPXC_FEATURE_BROWSER
        auto db = m_dbWidget ? m_dbWidget->database() : QSharedPointer<Database>();
        if (db) {
            PasskeyImporter importer(m_dbWidget);
            importer.importPasskey(db);
            refresh();
        }
#endif
    }
} // namespace ModernUI
