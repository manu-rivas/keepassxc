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

#include "QuickDatabaseSettings.h"
#include "QuickSession.h"

#include <QColorDialog>
#include <QSet>

#include "QuickDatabaseSecurity.h"
#include "QuickIconLibrary.h"
#include "core/Clock.h"
#include "core/Database.h"
#include "core/Entry.h"
#include "core/Global.h"
#include "core/Group.h"
#include "core/Metadata.h"
#include "core/Tools.h"
#include "gui-modernui/quick/QuickMessageBox.h"
#include "gui/DatabaseIcons.h"
#include "gui/DatabaseWidget.h"
#include "gui/MessageBox.h"

namespace ModernUI
{
    QuickDatabaseSettings::QuickDatabaseSettings(DatabaseWidget* dbWidget, int imageKey, QObject* parent)
        : QObject(parent)
        , m_dbWidget(dbWidget)
        , m_icons(new QuickIconLibrary(dbWidget, imageKey, this))
        , m_security(new QuickDatabaseSecurity(dbWidget, this))
    {
    }

    // Same values and defaults as DatabaseSettingsWidgetGeneral::initialize()
    QVariantMap QuickDatabaseSettings::values() const
    {
        auto db = m_dbWidget ? m_dbWidget->database() : QSharedPointer<Database>();
        if (!db) {
            return {};
        }
        const auto meta = db->metadata();
        const int historyMaxSizeMiB = qRound(meta->historyMaxSize() / qreal(1024 * 1024));
        QVariantMap values;
        values.insert(QStringLiteral("name"), meta->name());
        values.insert(QStringLiteral("description"), meta->description());
        values.insert(QStringLiteral("defaultUsername"), meta->defaultUserName());
        values.insert(QStringLiteral("publicName"), db->publicName());
        values.insert(QStringLiteral("publicColor"), db->publicColor());
        const int publicIcon = db->publicIcon();
        values.insert(QStringLiteral("publicIcon"),
                      publicIcon >= 0 && publicIcon < databaseIcons()->count() ? publicIcon : -1);
        values.insert(QStringLiteral("recycleBin"), meta->recycleBinEnabled());
        values.insert(QStringLiteral("compression"), db->compressionAlgorithm() != Database::CompressionNone);
        values.insert(QStringLiteral("historyMaxItemsEnabled"), meta->historyMaxItems() > -1);
        values.insert(QStringLiteral("historyMaxItems"),
                      meta->historyMaxItems() > -1 ? meta->historyMaxItems() : Metadata::DefaultHistoryMaxItems);
        values.insert(QStringLiteral("historyMaxSizeEnabled"), historyMaxSizeMiB > 0);
        values.insert(QStringLiteral("historyMaxSize"),
                      historyMaxSizeMiB > 0 ? historyMaxSizeMiB
                                            : qRound(Metadata::DefaultHistoryMaxSize / qreal(1024 * 1024)));
        values.insert(QStringLiteral("autosaveEnabled"), meta->autosaveDelayMin() > 0);
        values.insert(QStringLiteral("autosaveDelay"), meta->autosaveDelayMin() > 0 ? meta->autosaveDelayMin() : 5);
        return values;
    }

    QString QuickDatabaseSettings::filePath() const
    {
        return m_dbWidget && m_dbWidget->database() ? m_dbWidget->database()->canonicalFilePath() : QString();
    }

    QVariantList QuickDatabaseSettings::customIcons() const
    {
        QVariantList list;
        auto db = m_dbWidget ? m_dbWidget->database() : QSharedPointer<Database>();
        if (!db) {
            return list;
        }
        QHash<QUuid, int> uses;
        for (auto entry : db->rootGroup()->entriesRecursive(false)) {
            ++uses[entry->iconUuid()];
        }
        for (auto group : db->rootGroup()->groupsRecursive(true)) {
            ++uses[group->iconUuid()];
        }
        for (const auto& uuid : db->metadata()->customIconsOrder()) {
            const auto hex = Tools::uuidToHex(uuid);
            list.append(QVariantMap{{QStringLiteral("uuid"), hex},
                                    {QStringLiteral("source"), m_icons->customSource(hex)},
                                    {QStringLiteral("uses"), uses.value(uuid)}});
        }
        return list;
    }

    QuickIconLibrary* QuickDatabaseSettings::icons() const
    {
        return m_icons;
    }

    QuickDatabaseSecurity* QuickDatabaseSettings::security() const
    {
        return m_security;
    }

    // DatabaseSettingsDialog::save(): general, credentials, encryption
    bool QuickDatabaseSettings::save(const QVariantMap& form)
    {
        // Saving waits in nested event loops (confirmations, the key derivation benchmark), during which
        // the page stays usable: a second Save is refused, and a page closed meanwhile (Cancel, Escape,
        // lock) is not saved any further.
        if (m_saving || Session::isRetired(this)) {
            return false;
        }
        m_saving = true;
        SessionCall call(this);
        const bool general = saveGeneral(form);
        if (call.abandoned()) {
            return false;
        }
        m_saving = false;
        if (!general) {
            return false;
        }
        emit valuesChanged();
        if (form.contains(QStringLiteral("security"))) {
            QString tab;
            m_saving = true;
            const bool security = m_security->save(form.value(QStringLiteral("security")).toMap(), &tab);
            if (call.abandoned()) {
                return false;
            }
            m_saving = false;
            if (!security) {
                emit securityTab(tab);
                return false;
            }
        }
        emit finished();
        return true;
    }

    // Same order and checks as DatabaseSettingsWidgetGeneral::saveSettings()
    bool QuickDatabaseSettings::saveGeneral(const QVariantMap& form)
    {
        // Closed while one of the dialogs below was open (lock, reload, another page): stop there
        SessionCall call(this);
        auto db = m_dbWidget ? m_dbWidget->database() : QSharedPointer<Database>();
        if (!db || m_dbWidget->isLocked()) {
            return false;
        }
        auto meta = db->metadata();
        const bool recycleBin = form.value(QStringLiteral("recycleBin")).toBool();

        if (!recycleBin && meta->recycleBinEnabled()) {
            auto bin = meta->recycleBin();
            if (bin && !bin->isEmpty()) {
                auto result = QuickMessageBox::question(m_dbWidget,
                                                        tr("Delete Recycle Bin"),
                                                        tr("Do you want to delete the current recycle bin and all its "
                                                           "contents?\nThis action is not reversible."),
                                                        MessageBox::Delete | MessageBox::No,
                                                        MessageBox::No);
                if (call.abandoned()) {
                    return {};
                }
                if (result == MessageBox::Delete) {
                    bin->deleteLater();
                } else {
                    bin->setName(bin->name().append(tr(" (old)")));
                    bin->setIcon(Group::DefaultIconNumber);
                }
            }
            meta->setRecycleBin(nullptr);
        }

        db->setCompressionAlgorithm(form.value(QStringLiteral("compression")).toBool() ? Database::CompressionGZip
                                                                                       : Database::CompressionNone);

        meta->setName(form.value(QStringLiteral("name")).toString());
        meta->setDescription(form.value(QStringLiteral("description")).toString());
        meta->setDefaultUserName(form.value(QStringLiteral("defaultUsername")).toString());
        meta->setRecycleBinEnabled(recycleBin);
        meta->setSettingsChanged(Clock::currentDateTimeUtc());

        db->setPublicName(form.value(QStringLiteral("publicName")).toString());
        const auto color = QColor(form.value(QStringLiteral("publicColor")).toString());
        db->setPublicColor(color.isValid() ? color.name() : QString());
        const int publicIcon = form.value(QStringLiteral("publicIcon"), -1).toInt();
        db->setPublicIcon(publicIcon >= 0 && publicIcon < databaseIcons()->count() ? publicIcon : -1);

        bool truncate = false;
        const int historyMaxItems = form.value(QStringLiteral("historyMaxItemsEnabled")).toBool()
                                        ? qBound(0, form.value(QStringLiteral("historyMaxItems")).toInt(), 2000000000)
                                        : -1;
        if (historyMaxItems != meta->historyMaxItems()) {
            meta->setHistoryMaxItems(historyMaxItems);
            truncate = true;
        }
        const int historyMaxSize = form.value(QStringLiteral("historyMaxSizeEnabled")).toBool()
                                       ? qBound(1, form.value(QStringLiteral("historyMaxSize")).toInt(), 2047) * 1048576
                                       : -1;
        if (historyMaxSize != meta->historyMaxSize()) {
            meta->setHistoryMaxSize(historyMaxSize);
            truncate = true;
        }
        const int autosaveDelayMin = form.value(QStringLiteral("autosaveEnabled")).toBool()
                                         ? qBound(0, form.value(QStringLiteral("autosaveDelay")).toInt(), 420000000)
                                         : 0;
        meta->setAutosaveDelayMin(autosaveDelayMin);

        if (truncate) {
            for (Entry* entry : db->rootGroup()->entriesRecursive(false)) {
                entry->truncateHistory();
            }
        }
        return true;
    }

    QString QuickDatabaseSettings::pickColor(const QString& current)
    {
        // Closed while one of the dialogs below was open (lock, reload, another page): stop there
        SessionCall call(this);
        const auto color = QColorDialog::getColor(QColor(current), m_dbWidget);
        if (call.abandoned()) {
            return {};
        }
        return color.isValid() ? color.name() : current;
    }

    // Same rules as DatabaseSettingsWidgetMaintenance::removeCustomIcon()
    void QuickDatabaseSettings::removeCustomIcons(const QStringList& uuids)
    {
        // Closed while one of the dialogs below was open (lock, reload, another page): stop there
        SessionCall call(this);
        auto db = m_dbWidget ? m_dbWidget->database() : QSharedPointer<Database>();
        if (!db || uuids.isEmpty()) {
            return;
        }
        auto decision = MessageBox::NoButton;
        for (const auto& hex : uuids) {
            const auto iconUuid = Tools::hexToUuid(hex);
            if (iconUuid.isNull() || !db->metadata()->hasCustomIcon(iconUuid)) {
                continue;
            }
            QList<Entry*> entries;
            QList<Entry*> historicEntries;
            for (Entry* entry : db->rootGroup()->entriesRecursive(true)) {
                if (entry->iconUuid() == iconUuid) {
                    (entry->group() ? entries : historicEntries) << entry;
                }
            }
            QList<Group*> groups;
            for (Group* group : db->rootGroup()->groupsRecursive(true)) {
                if (group->iconUuid() == iconUuid) {
                    groups << group;
                }
            }
            if (!entries.isEmpty() || !groups.isEmpty()) {
                if (decision == MessageBox::NoButton) {
                    decision = QuickMessageBox::question(
                        m_dbWidget,
                        tr("Confirm Deletion"),
                        tr("At least one of the selected icons is currently in use by at least one entry or group. "
                           "The icons of all affected entries and groups will be replaced by the default icon. "
                           "Are you sure you want to delete icons that are currently in use?"),
                        MessageBox::Delete | MessageBox::Skip,
                        MessageBox::Skip);
                    if (call.abandoned()) {
                        return;
                    }
                }
                if (decision == MessageBox::Skip) {
                    continue;
                }
                for (Entry* entry : asConst(entries)) {
                    entry->setIcon(Entry::DefaultIconNumber);
                }
                for (Group* group : asConst(groups)) {
                    group->setIcon(Group::DefaultIconNumber);
                }
            }
            for (Entry* entry : asConst(historicEntries)) {
                entry->setUpdateTimeinfo(false);
                entry->setIcon(0);
                entry->setUpdateTimeinfo(true);
            }
            db->metadata()->removeCustomIcon(iconUuid);
        }
        emit customIconsChanged();
    }

    // Same rules and messages as DatabaseSettingsWidgetMaintenance::purgeUnusedCustomIcons()
    void QuickDatabaseSettings::purgeUnusedCustomIcons()
    {
        // Closed while one of the dialogs below was open (lock, reload, another page): stop there
        SessionCall call(this);
        auto db = m_dbWidget ? m_dbWidget->database() : QSharedPointer<Database>();
        if (!db) {
            return;
        }
        QList<Entry*> historyEntries;
        QSet<QUuid> historicIcons;
        QSet<QUuid> iconsInUse;
        for (Entry* entry : db->rootGroup()->entriesRecursive(true)) {
            if (!entry->group()) {
                historyEntries << entry;
                historicIcons << entry->iconUuid();
            } else {
                iconsInUse << entry->iconUuid();
            }
        }
        for (Group* group : db->rootGroup()->groupsRecursive(true)) {
            iconsInUse.insert(group->iconUuid());
        }

        int purged = 0;
        for (const auto& iconUuid : db->metadata()->customIconsOrder()) {
            if (iconsInUse.contains(iconUuid)) {
                continue;
            }
            if (historicIcons.contains(iconUuid)) {
                for (Entry* entry : asConst(historyEntries)) {
                    if (entry->iconUuid() == iconUuid) {
                        entry->setUpdateTimeinfo(false);
                        entry->setIcon(0);
                        entry->setUpdateTimeinfo(true);
                    }
                }
            }
            ++purged;
            db->metadata()->removeCustomIcon(iconUuid);
        }

        if (purged == 0) {
            QuickMessageBox::information(m_dbWidget,
                                         tr("Custom Icons Are In Use"),
                                         tr("All custom icons are in use by at least one entry or group."),
                                         MessageBox::Ok);
            return;
        }
        emit customIconsChanged();
        QuickMessageBox::information(m_dbWidget,
                                     tr("Purged Unused Icons"),
                                     tr("Purged %n icon(s) from the database.", "", purged),
                                     MessageBox::Ok);
        if (call.abandoned()) {
            return;
        }
    }

    void QuickDatabaseSettings::openRemoteSync()
    {
        if (m_dbWidget) {
            emit finished();
            m_dbWidget->switchToRemoteSettings();
        }
    }

    void QuickDatabaseSettings::openStandard()
    {
        if (m_dbWidget) {
            emit finished();
            m_dbWidget->switchToDatabaseSettings();
        }
    }
} // namespace ModernUI
