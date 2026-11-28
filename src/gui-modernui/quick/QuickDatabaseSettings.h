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

#ifndef KEEPASSXC_MODERNUI_QUICKDATABASESETTINGS_H
#define KEEPASSXC_MODERNUI_QUICKDATABASESETTINGS_H

#include <QObject>
#include <QPointer>
#include <QVariantList>
#include <QVariantMap>

#include "QuickDatabaseSecurity.h"

class DatabaseWidget;

namespace ModernUI
{
    class QuickIconLibrary;

    /**
     * Database settings for the Qt Quick renderer (presentation only).
     *
     * General settings load and save exactly as DatabaseSettingsWidgetGeneral::initialize()/saveSettings(),
     * and custom icon maintenance follows DatabaseSettingsWidgetMaintenance. Database credentials and
     * encryption settings are in security (QuickDatabaseSecurity). Remote Sync, Browser Integration and KeeShare
     * stay in the standard pages (openRemoteSync(), openStandard()).
     *
     * save() form keys: name, description, defaultUsername, publicName, publicColor, publicIcon, recycleBin,
     * compression, historyMaxItemsEnabled, historyMaxItems, historyMaxSizeEnabled, historyMaxSize (MiB),
     * autosaveEnabled, autosaveDelay (minutes), security (see QuickDatabaseSecurity::save()). Saving follows
     * DatabaseSettingsDialog::save(): general settings, then credentials, then encryption; when credentials or
     * encryption are not saved, securityTab(tab) is emitted and the page stays open.
     */
    class QuickDatabaseSettings : public QObject
    {
        Q_OBJECT
        Q_PROPERTY(QVariantMap values READ values NOTIFY valuesChanged)
        Q_PROPERTY(QString filePath READ filePath CONSTANT)
        Q_PROPERTY(QVariantList customIcons READ customIcons NOTIFY customIconsChanged)
        Q_PROPERTY(ModernUI::QuickIconLibrary* icons READ icons CONSTANT)
        Q_PROPERTY(ModernUI::QuickDatabaseSecurity* security READ security CONSTANT)

    public:
        explicit QuickDatabaseSettings(DatabaseWidget* dbWidget, int imageKey, QObject* parent = nullptr);

        QVariantMap values() const;
        QString filePath() const;
        QVariantList customIcons() const;
        QuickIconLibrary* icons() const;
        QuickDatabaseSecurity* security() const;

        Q_INVOKABLE bool save(const QVariantMap& form);
        Q_INVOKABLE QString pickColor(const QString& current);
        // Removes custom icons; icons in use are replaced by the default icon after one confirmation
        Q_INVOKABLE void removeCustomIcons(const QStringList& uuids);
        Q_INVOKABLE void purgeUnusedCustomIcons();
        // Standard pages for the settings that are not in Qt Quick
        Q_INVOKABLE void openRemoteSync();
        Q_INVOKABLE void openStandard();

    signals:
        void valuesChanged();
        void customIconsChanged();
        // The page should close (saved, or a standard page took over)
        void finished();
        // Credentials or encryption were not saved: the page shows that part ("credentials" | "encryption")
        void securityTab(const QString& tab);

    private:
        bool m_saving = false;
        bool saveGeneral(const QVariantMap& form);

        QPointer<DatabaseWidget> m_dbWidget;
        QuickIconLibrary* m_icons;
        QuickDatabaseSecurity* m_security;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_QUICKDATABASESETTINGS_H
