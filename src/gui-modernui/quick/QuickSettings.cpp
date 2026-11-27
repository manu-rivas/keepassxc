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

#include "QuickSettings.h"

#include <QAction>
#include <QHash>
#include <QTimer>

#include "core/Config.h"
#include "gui-modernui/InterfaceMode.h"
#include "gui/MainWindow.h"
#include "quickunlock/QuickUnlockInterface.h"

namespace ModernUI
{
    namespace
    {
        // Keys shown on the page. The ids are what QML sends back; the keys are never chosen by QML.
        const QHash<QString, Config::ConfigKey>& keyMap()
        {
            static const QHash<QString, Config::ConfigKey> map = {
                {QStringLiteral("singleInstance"), Config::SingleInstance},
                {QStringLiteral("rememberLastDatabases"), Config::RememberLastDatabases},
                {QStringLiteral("numberOfRememberedLastDatabases"), Config::NumberOfRememberedLastDatabases},
                {QStringLiteral("rememberLastKeyFiles"), Config::RememberLastKeyFiles},
                {QStringLiteral("openPreviousDatabasesOnStartup"), Config::OpenPreviousDatabasesOnStartup},
                {QStringLiteral("autoSaveAfterEveryChange"), Config::AutoSaveAfterEveryChange},
                {QStringLiteral("autoSaveOnExit"), Config::AutoSaveOnExit},
                {QStringLiteral("autoSaveNonDataChanges"), Config::AutoSaveNonDataChanges},
                {QStringLiteral("backupBeforeSave"), Config::BackupBeforeSave},
                {QStringLiteral("autoReloadOnChange"), Config::AutoReloadOnChange},
                {QStringLiteral("minimizeAfterUnlock"), Config::MinimizeAfterUnlock},
                {QStringLiteral("minimizeOnOpenUrl"), Config::MinimizeOnOpenUrl},
                {QStringLiteral("hideWindowOnCopy"), Config::HideWindowOnCopy},
                {QStringLiteral("useGroupIconOnEntryCreation"), Config::UseGroupIconOnEntryCreation},
                {QStringLiteral("autoGeneratePasswordForNewEntries"), Config::AutoGeneratePasswordForNewEntries},
                {QStringLiteral("autocompleteSuggestions"), Config::AutocompleteSuggestions},
                {QStringLiteral("confirmMoveToRecycleBin"), Config::Security_NoConfirmMoveEntryToRecycleBin},
                {QStringLiteral("copyOnDoubleClick"), Config::Security_EnableCopyOnDoubleClick},
                {QStringLiteral("showExpiredOnUnlock"), Config::GUI_ShowExpiredEntriesOnDatabaseUnlock},
                {QStringLiteral("showExpiredOnUnlockDays"), Config::GUI_ShowExpiredEntriesOnDatabaseUnlockOffsetDays},
                {QStringLiteral("monospaceNotes"), Config::GUI_MonospaceNotes},
                {QStringLiteral("colorPasswords"), Config::GUI_ColorPasswords},
                {QStringLiteral("showTrayIcon"), Config::GUI_ShowTrayIcon},
                {QStringLiteral("minimizeToTray"), Config::GUI_MinimizeToTray},
                {QStringLiteral("minimizeOnClose"), Config::GUI_MinimizeOnClose},
                {QStringLiteral("minimizeOnStartup"), Config::GUI_MinimizeOnStartup},
                {QStringLiteral("autoTypeAsk"), Config::Security_AutoTypeAsk},
                {QStringLiteral("autoTypeRelock"), Config::Security_RelockAutoType},
                {QStringLiteral("autoTypeTitleMatch"), Config::AutoTypeEntryTitleMatch},
                {QStringLiteral("autoTypeUrlMatch"), Config::AutoTypeEntryURLMatch},
                {QStringLiteral("autoTypeHideExpired"), Config::AutoTypeHideExpiredEntry},
                {QStringLiteral("clearClipboard"), Config::Security_ClearClipboard},
                {QStringLiteral("clearClipboardTimeout"), Config::Security_ClearClipboardTimeout},
                {QStringLiteral("clearSearch"), Config::Security_ClearSearch},
                {QStringLiteral("clearSearchTimeout"), Config::Security_ClearSearchTimeout},
                {QStringLiteral("lockIdle"), Config::Security_LockDatabaseIdle},
                {QStringLiteral("lockIdleSeconds"), Config::Security_LockDatabaseIdleSeconds},
                {QStringLiteral("lockOnScreenLock"), Config::Security_LockDatabaseScreenLock},
                {QStringLiteral("lockOnUserSwitch"), Config::Security_LockDatabaseOnUserSwitch},
                {QStringLiteral("lockOnMinimize"), Config::Security_LockDatabaseMinimize},
                {QStringLiteral("quickUnlock"), Config::Security_QuickUnlock},
                {QStringLiteral("passwordsHidden"), Config::Security_PasswordsHidden},
                {QStringLiteral("passwordEmptyPlaceholder"), Config::Security_PasswordEmptyPlaceholder},
                {QStringLiteral("hidePasswordPreview"), Config::Security_HidePasswordPreviewPanel},
                {QStringLiteral("hideTotpPreview"), Config::Security_HideTotpPreviewPanel},
                {QStringLiteral("hideNotesPreview"), Config::Security_HideNotes},
            };
            return map;
        }

        // Same list as ApplicationSettingsWidget::m_configValueInverted (for the keys shown here)
        bool isInverted(Config::ConfigKey key)
        {
            return key == Config::Security_NoConfirmMoveEntryToRecycleBin;
        }

        bool quickUnlockAvailable()
        {
            return getQuickUnlock() && getQuickUnlock()->isAvailable();
        }
    } // namespace

    QuickSettings::QuickSettings(QObject* parent)
        : QObject(parent)
    {
    }

    QVariantList QuickSettings::sections() const
    {
        auto number = [](const QString& id, int from, int to, const QString& suffix) {
            const auto key = keyMap().value(id);
            return QVariantMap{{QStringLiteral("id"), id},
                               {QStringLiteral("value"), config()->get(key).toInt()},
                               {QStringLiteral("from"), from},
                               {QStringLiteral("to"), to},
                               {QStringLiteral("suffix"), suffix},
                               {QStringLiteral("managed"), config()->isManaged(key)}};
        };
        auto item = [](const QString& id, const QString& label, const QVariantMap& extra = {}) {
            const auto key = keyMap().value(id);
            QVariantMap map{{QStringLiteral("id"), id},
                            {QStringLiteral("label"), label},
                            {QStringLiteral("type"), QStringLiteral("bool")},
                            {QStringLiteral("value"), config()->get(key).toBool() != isInverted(key)},
                            {QStringLiteral("managed"), config()->isManaged(key)},
                            {QStringLiteral("enabled"), !config()->isManaged(key)}};
            map.insert(extra);
            return map;
        };
        auto section = [](const QString& title, const QString& icon, const QVariantList& items) {
            return QVariantMap{
                {QStringLiteral("title"), title}, {QStringLiteral("icon"), icon}, {QStringLiteral("items"), items}};
        };

        // Interface mode, as InterfaceModeComboBox
        QVariantList modes{QVariantMap{{QStringLiteral("value"), toString(InterfaceMode::Classic)},
                                       {QStringLiteral("label"), tr("Classic")}},
                           QVariantMap{{QStringLiteral("value"), toString(InterfaceMode::Modern)},
                                       {QStringLiteral("label"), tr("Modern")}}};
        if (isQuickAvailable()) {
            modes.append(QVariantMap{{QStringLiteral("value"), toString(InterfaceMode::ModernQuick)},
                                     {QStringLiteral("label"), tr("Modern (Qt Quick)")}});
        }
        const bool modeManaged = config()->isManaged(Config::GUI_InterfaceMode);
        const QVariantMap interfaceMode{{QStringLiteral("id"), QStringLiteral("interfaceMode")},
                                        {QStringLiteral("label"), tr("Interface")},
                                        {QStringLiteral("type"), QStringLiteral("choice")},
                                        {QStringLiteral("value"), toString(configuredMode())},
                                        {QStringLiteral("options"), modes},
                                        {QStringLiteral("managed"), modeManaged},
                                        {QStringLiteral("enabled"), !modeManaged}};

        // Lock on minimize is shown off while minimize-after-unlock is on, unless enforced by policy
        // (ApplicationSettingsWidget::loadSettings() and minimizeAfterUnlockCheckBoxToggled())
        const bool lockMinimizeManaged = config()->isManaged(Config::Security_LockDatabaseMinimize);
        const bool lockMinimize = config()->get(Config::Security_LockDatabaseMinimize).toBool()
                                  && (lockMinimizeManaged || !config()->get(Config::MinimizeAfterUnlock).toBool());
        const bool lockMinimizeEnforced = lockMinimizeManaged && lockMinimize;

        QVariantList list;
        list << section(
            tr("Startup"),
            QStringLiteral("clock"),
            {item(QStringLiteral("singleInstance"), tr("Start only a single instance of KeePassXC")),
             item(QStringLiteral("rememberLastDatabases"),
                  tr("Remember previously used databases"),
                  {{QStringLiteral("number"),
                    number(QStringLiteral("numberOfRememberedLastDatabases"), 1, 25, tr(" recent files"))}}),
             item(QStringLiteral("rememberLastKeyFiles"), tr("Remember database key files and security dongles")),
             item(QStringLiteral("openPreviousDatabasesOnStartup"), tr("Load previously open databases on startup")),
             item(QStringLiteral("minimizeOnStartup"), tr("Minimize window at application startup"))});
        list << section(tr("Saving"),
                        QStringLiteral("save"),
                        {item(QStringLiteral("autoSaveAfterEveryChange"), tr("Automatically save after every change")),
                         item(QStringLiteral("autoSaveOnExit"), tr("Automatically save when locking database")),
                         item(QStringLiteral("autoSaveNonDataChanges"),
                              tr("Automatically save non-data changes when locking database")),
                         item(QStringLiteral("backupBeforeSave"), tr("Backup database file before saving")),
                         item(QStringLiteral("autoReloadOnChange"),
                              tr("Automatically reload the database when modified externally"))});
        list << section(
            tr("Entries"),
            QStringLiteral("key"),
            {item(QStringLiteral("useGroupIconOnEntryCreation"), tr("Use group icon on entry creation")),
             item(QStringLiteral("autoGeneratePasswordForNewEntries"), tr("Auto-generate password for new entries")),
             item(QStringLiteral("autocompleteSuggestions"),
                  tr("Show autocomplete suggestions for username and additional attributes")),
             item(QStringLiteral("confirmMoveToRecycleBin"),
                  tr("Show confirmation before moving entries to recycle bin")),
             item(QStringLiteral("copyOnDoubleClick"), tr("Copy data on double clicking field in entry view")),
             item(QStringLiteral("showExpiredOnUnlock"),
                  tr("On database unlock, show entries that will expire within"),
                  {{QStringLiteral("number"),
                    number(QStringLiteral("showExpiredOnUnlockDays"), 0, 90, tr(" days", "Days"))}})});
        list << section(tr("Window"),
                        QStringLiteral("layers"),
                        {interfaceMode,
                         item(QStringLiteral("minimizeAfterUnlock"),
                              tr("Minimize window after unlocking database"),
                              {{QStringLiteral("enabled"),
                                !lockMinimizeEnforced && !config()->isManaged(Config::MinimizeAfterUnlock)},
                               {QStringLiteral("value"),
                                !lockMinimizeEnforced && config()->get(Config::MinimizeAfterUnlock).toBool()}}),
                         item(QStringLiteral("minimizeOnOpenUrl"), tr("Minimize when opening a URL")),
                         item(QStringLiteral("hideWindowOnCopy"), tr("Hide window when copying to clipboard")),
                         item(QStringLiteral("showTrayIcon"), tr("Show a system tray icon")),
                         item(QStringLiteral("minimizeToTray"), tr("Hide window to system tray when minimized")),
                         item(QStringLiteral("minimizeOnClose"), tr("Minimize instead of app exit")),
                         item(QStringLiteral("monospaceNotes"), tr("Use monospaced font for notes")),
                         item(QStringLiteral("colorPasswords"), tr("Show passwords in color"))});
        list << section(
            tr("Auto-Type"),
            QStringLiteral("keyboard"),
            {item(QStringLiteral("autoTypeAsk"), tr("Always ask before performing Auto-Type")),
             item(QStringLiteral("autoTypeRelock"),
                  tr("Re-lock previously locked database after performing Auto-Type")),
             item(QStringLiteral("autoTypeTitleMatch"), tr("Use entry title to match windows for global Auto-Type")),
             item(QStringLiteral("autoTypeUrlMatch"), tr("Use entry URL to match windows for global Auto-Type")),
             item(QStringLiteral("autoTypeHideExpired"), tr("Hide expired entries from Auto-Type"))});
        list << section(tr("Timeouts"),
                        QStringLiteral("shield"),
                        {item(QStringLiteral("clearClipboard"),
                              tr("Clear clipboard after"),
                              {{QStringLiteral("number"),
                                number(QStringLiteral("clearClipboardTimeout"), 1, 999, tr(" sec", "Seconds"))}}),
                         item(QStringLiteral("clearSearch"),
                              tr("Clear search query after"),
                              {{QStringLiteral("number"),
                                number(QStringLiteral("clearSearchTimeout"), 1, 1440, tr(" min", "Minutes"))}}),
                         item(QStringLiteral("lockIdle"),
                              tr("Lock databases after inactivity of"),
                              {{QStringLiteral("number"),
                                number(QStringLiteral("lockIdleSeconds"), 10, 43200, tr(" sec", "Seconds"))}})});
        list << section(
            tr("Locking"),
            QStringLiteral("lock"),
            {item(QStringLiteral("lockOnScreenLock"), tr("Lock databases when session is locked or lid is closed")),
             item(QStringLiteral("lockOnUserSwitch"), tr("Lock databases when switching user")),
             item(QStringLiteral("lockOnMinimize"),
                  tr("Lock databases after minimizing the window"),
                  {{QStringLiteral("value"), lockMinimize},
                   {QStringLiteral("disabledBy"),
                    lockMinimizeManaged ? QString() : QStringLiteral("minimizeAfterUnlock")}}),
             item(QStringLiteral("quickUnlock"),
                  tr("Enable database quick unlock (Touch ID / Windows Hello)"),
                  {{QStringLiteral("enabled"),
                    quickUnlockAvailable() && !config()->isManaged(Config::Security_QuickUnlock)}})});
        list << section(
            tr("Privacy"),
            QStringLiteral("eye-off"),
            {item(QStringLiteral("passwordsHidden"), tr("Hide passwords when editing them")),
             item(QStringLiteral("passwordEmptyPlaceholder"), tr("Use placeholder for empty password fields")),
             item(QStringLiteral("hidePasswordPreview"), tr("Hide passwords in the entry preview panel")),
             item(QStringLiteral("hideTotpPreview"), tr("Hide TOTP in the entry preview panel")),
             item(QStringLiteral("hideNotesPreview"), tr("Hide notes in the entry preview panel"))});
        return list;
    }

    // Same rules as ApplicationSettingsWidget::saveSettings() for the keys on this page
    bool QuickSettings::save(const QVariantMap& values)
    {
        if (config()->hasAccessError()) {
            return false;
        }

        // Ranges of the standard spin boxes
        static const QHash<QString, QPair<int, int>> ranges = {
            {QStringLiteral("numberOfRememberedLastDatabases"), {1, 25}},
            {QStringLiteral("showExpiredOnUnlockDays"), {0, 90}},
            {QStringLiteral("clearClipboardTimeout"), {1, 999}},
            {QStringLiteral("clearSearchTimeout"), {1, 1440}},
            {QStringLiteral("lockIdleSeconds"), {10, 43200}},
        };

        QVariantMap effective = values;
        // Minimize-after-unlock cannot be combined with lock-on-minimize
        const bool lockMinimizeManaged = config()->isManaged(Config::Security_LockDatabaseMinimize);
        if (effective.value(QStringLiteral("minimizeAfterUnlock")).toBool()) {
            if (lockMinimizeManaged && config()->get(Config::Security_LockDatabaseMinimize).toBool()) {
                effective.insert(QStringLiteral("minimizeAfterUnlock"), false);
            } else if (!lockMinimizeManaged) {
                effective.insert(QStringLiteral("lockOnMinimize"), false);
            }
        }

        for (auto it = effective.cbegin(); it != effective.cend(); ++it) {
            if (!keyMap().contains(it.key())) {
                continue;
            }
            const auto key = keyMap().value(it.key());
            if (config()->isManaged(key)) {
                continue;
            }
            if (key == Config::Security_QuickUnlock && !quickUnlockAvailable()) {
                continue;
            }
            if (ranges.contains(it.key())) {
                const auto range = ranges.value(it.key());
                config()->set(key, qBound(range.first, it.value().toInt(), range.second));
            } else {
                config()->set(key, it.value().toBool() != isInverted(key));
            }
        }

        bool restart = false;
        if (effective.contains(QStringLiteral("interfaceMode")) && !config()->isManaged(Config::GUI_InterfaceMode)) {
            const auto mode = fromString(effective.value(QStringLiteral("interfaceMode")).toString());
            if (mode && (*mode != InterfaceMode::ModernQuick || isQuickAvailable()) && *mode != configuredMode()) {
                setConfiguredMode(*mode);
                restart = true;
            }
        }

        // Security: clear storage if related settings are disabled
        if (!config()->get(Config::RememberLastDatabases).toBool()) {
            config()->remove(Config::LastDir);
            config()->remove(Config::LastDatabases);
            config()->remove(Config::LastActiveDatabase);
        }
        if (!config()->get(Config::RememberLastKeyFiles).toBool()) {
            config()->remove(Config::LastDir);
            config()->remove(Config::LastKeyFiles);
            config()->remove(Config::LastChallengeResponse);
        }

        // Inactivity timer, tray icon and chrome, as after the standard settings
        if (auto mainWindow = getMainWindow()) {
            QMetaObject::invokeMethod(mainWindow, "applySettingsChanges", Qt::QueuedConnection);
            if (restart) {
                QTimer::singleShot(200, mainWindow, [mainWindow] {
                    mainWindow->restartApp(tr("You must restart the application to change the interface style. "
                                              "Would you like to restart now?"));
                });
            }
        }
        emit sectionsChanged();
        emit finished();
        return true;
    }

    void QuickSettings::openStandard()
    {
        emit finished();
        auto mainWindow = getMainWindow();
        auto action = mainWindow ? mainWindow->findChild<QAction*>(QStringLiteral("actionSettings")) : nullptr;
        if (action && !action->isChecked()) {
            action->trigger();
        }
    }
} // namespace ModernUI
