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
#include "QuickSession.h"

#include <QAction>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QKeySequence>
#include <QTimer>

#include "config-keepassx.h"

#include "autotype/AutoType.h"
#include "core/Config.h"
#include "core/Translator.h"
#include "gui-modernui/InterfaceMode.h"
#include "gui-modernui/quick/QuickMessageBox.h"
#include "gui/ActionCollection.h"
#include "gui/FileDialog.h"
#include "gui/Icons.h"
#include "gui/MainWindow.h"
#include "gui/MessageBox.h"
#include "gui/osutils/OSUtils.h"
#include "keeshare/KeeShare.h"
#include "quickunlock/QuickUnlockInterface.h"

#ifdef KPXC_FEATURE_BROWSER
#include "browser/BrowserService.h"
#include "browser/BrowserSettings.h"
#endif
#ifdef KPXC_FEATURE_SSHAGENT
#include "sshagent/OpenSSHKey.h"
#include "sshagent/SSHAgent.h"
#endif

namespace ModernUI
{
    namespace
    {
        // The standard pages' own strings, so that their translations are used
        QString general(const char* text)
        {
            return QCoreApplication::translate("ApplicationSettingsWidgetGeneral", text);
        }
        QString security(const char* text)
        {
            return QCoreApplication::translate("ApplicationSettingsWidgetSecurity", text);
        }
        QString settingsWidget(const char* text)
        {
            return QCoreApplication::translate("ApplicationSettingsWidget", text);
        }
        QString browser(const char* text)
        {
            return QCoreApplication::translate("BrowserSettingsWidget", text);
        }
        QString agent(const char* text)
        {
            return QCoreApplication::translate("AgentSettingsWidget", text);
        }
        QString keeShare(const char* text)
        {
            return QCoreApplication::translate("SettingsWidgetKeeShare", text);
        }
        QString object(const char* text)
        {
            return QCoreApplication::translate("QObject", text);
        }

        bool quickUnlockAvailable()
        {
            return getQuickUnlock() && getQuickUnlock()->isAvailable();
        }

        bool globalShortcutEditable()
        {
            return autoType()->isAvailable() && !osUtils->externalGlobalShortcutsConfigurator();
        }

        QString actionName(const QAction* action)
        {
            // ShortcutSettingsWidget: the tooltip, else the text without mnemonics
            if (!action->toolTip().isEmpty()) {
                return action->toolTip();
            }
            auto text = action->text();
            for (int i = 0; i < text.size(); ++i) {
                if (text.at(i) == QLatin1Char('&') && i + 1 < text.size() && text.at(i + 1) != QLatin1Char('&')) {
                    text.remove(i, 1);
                }
            }
            return text;
        }

        QVariantMap option(const QVariant& value, const QString& label)
        {
            return {{QStringLiteral("value"), value}, {QStringLiteral("label"), label}};
        }
    } // namespace

    QuickSettings::QuickSettings(QObject* parent)
        : QObject(parent)
    {
        reload();
    }

    void QuickSettings::reload()
    {
        m_own = KeeShare::own();
        m_ownChanged = false;

#ifdef KPXC_FEATURE_SSHAGENT
        // Connection check of AgentSettingsWidget::loadSettings()
        m_sshStatus.clear();
        m_sshStatusLevel.clear();
        if (sshAgent()->isEnabled()) {
            if (sshAgent()->socketPath(false).isEmpty() && sshAgent()->authSockOverride().isEmpty()) {
                m_sshStatus = agent("No SSH Agent socket available. Either make sure SSH_AUTH_SOCK environment "
                                    "variable exists or set an override.");
                m_sshStatusLevel = QStringLiteral("warning");
            } else {
                QList<QSharedPointer<OpenSSHKey>> keys;
                if (sshAgent()->listIdentities(keys)) {
                    m_sshStatus = agent("SSH Agent connection is working!");
                    m_sshStatusLevel = QStringLiteral("positive");
                } else {
                    m_sshStatus = sshAgent()->errorString();
                    m_sshStatusLevel = QStringLiteral("error");
                }
            }
        }
#endif

        buildRegistry();
        buildSections();
    }

    // Getter and setter of every id, with the conversions of ApplicationSettingsWidget and the pages
    void QuickSettings::buildRegistry()
    {
        m_registry.clear();
        auto add = [this](const QString& id,
                          std::function<QVariant()> get,
                          std::function<void(const QVariant&)> set,
                          bool managed = false) { m_registry.insert(id, {std::move(get), std::move(set), managed}); };
        auto configBool = [&add](const QString& id, Config::ConfigKey key, bool inverted = false) {
            add(
                id,
                [key, inverted] { return config()->get(key).toBool() != inverted; },
                [key, inverted](const QVariant& value) { config()->set(key, value.toBool() != inverted); },
                config()->isManaged(key));
        };
        auto configInt = [&add](const QString& id, Config::ConfigKey key, int from, int to) {
            add(
                id,
                [key] { return config()->get(key).toInt(); },
                [key, from, to](const QVariant& value) { config()->set(key, qBound(from, value.toInt(), to)); },
                config()->isManaged(key));
        };
        auto configString = [&add](const QString& id, Config::ConfigKey key) {
            add(
                id,
                [key] { return config()->get(key).toString(); },
                [key](const QVariant& value) { config()->set(key, value.toString()); },
                config()->isManaged(key));
        };

        // ---- General
        configBool(QStringLiteral("singleInstance"), Config::SingleInstance);
        add(
            QStringLiteral("launchAtStartup"),
            [] { return osUtils->isLaunchAtStartupEnabled(); },
            [](const QVariant& value) {
#ifndef QT_DEBUG
                osUtils->setLaunchAtStartup(value.toBool());
#else
                Q_UNUSED(value)
#endif
            },
#ifdef QT_DEBUG
            true
#else
            false
#endif
        );
        configBool(QStringLiteral("rememberLastDatabases"), Config::RememberLastDatabases);
        configInt(QStringLiteral("numberOfRememberedLastDatabases"), Config::NumberOfRememberedLastDatabases, 1, 25);
        configBool(QStringLiteral("rememberLastKeyFiles"), Config::RememberLastKeyFiles);
        configBool(QStringLiteral("openPreviousDatabasesOnStartup"), Config::OpenPreviousDatabasesOnStartup);
        configBool(QStringLiteral("minimizeOnStartup"), Config::GUI_MinimizeOnStartup);
        configBool(QStringLiteral("checkForUpdates"), Config::GUI_CheckForUpdates);
        configBool(QStringLiteral("checkForUpdatesIncludeBetas"), Config::GUI_CheckForUpdatesIncludeBetas);
        configBool(QStringLiteral("autoSaveAfterEveryChange"), Config::AutoSaveAfterEveryChange);
        configBool(QStringLiteral("autoSaveOnExit"), Config::AutoSaveOnExit);
        configBool(QStringLiteral("autoSaveNonDataChanges"), Config::AutoSaveNonDataChanges);
        configBool(QStringLiteral("backupBeforeSave"), Config::BackupBeforeSave);
        configString(QStringLiteral("backupFilePath"), Config::BackupFilePathPattern);
        configBool(QStringLiteral("useAlternativeSave"), Config::UseAtomicSaves, true);
        add(
            QStringLiteral("alternativeSaveMethod"),
            [] { return config()->get(Config::UseDirectWriteSaves).toBool() ? 1 : 0; },
            [](const QVariant& value) { config()->set(Config::UseDirectWriteSaves, value.toInt() == 1); },
            config()->isManaged(Config::UseDirectWriteSaves));
        configBool(QStringLiteral("autoReloadOnChange"), Config::AutoReloadOnChange);
        configBool(QStringLiteral("useGroupIconOnEntryCreation"), Config::UseGroupIconOnEntryCreation);
        configBool(QStringLiteral("autoGeneratePasswordForNewEntries"), Config::AutoGeneratePasswordForNewEntries);
        configBool(QStringLiteral("autocompleteSuggestions"), Config::AutocompleteSuggestions);
        configBool(QStringLiteral("confirmMoveToRecycleBin"), Config::Security_NoConfirmMoveEntryToRecycleBin, true);
        configBool(QStringLiteral("copyOnDoubleClick"), Config::Security_EnableCopyOnDoubleClick);
        configInt(QStringLiteral("urlDoubleClickAction"), Config::URLDoubleClickAction, 0, 2);
        configBool(QStringLiteral("showExpiredOnUnlock"), Config::GUI_ShowExpiredEntriesOnDatabaseUnlock);
        configInt(
            QStringLiteral("showExpiredOnUnlockDays"), Config::GUI_ShowExpiredEntriesOnDatabaseUnlockOffsetDays, 0, 90);
        configBool(QStringLiteral("minimizeAfterUnlock"), Config::MinimizeAfterUnlock);
        configBool(QStringLiteral("minimizeOnOpenUrl"), Config::MinimizeOnOpenUrl);
        configBool(QStringLiteral("hideWindowOnCopy"), Config::HideWindowOnCopy);
        // Minimize / drop to background: the two radio buttons of the standard page
        add(
            QStringLiteral("hideWindowMode"),
            [] {
                return config()->get(Config::DropToBackgroundOnCopy).toBool() ? QStringLiteral("background")
                                                                              : QStringLiteral("minimize");
            },
            [](const QVariant& value) {
                const bool background = value.toString() == QLatin1String("background");
                config()->set(Config::MinimizeOnCopy, !background);
                config()->set(Config::DropToBackgroundOnCopy, background);
            },
            config()->isManaged(Config::MinimizeOnCopy) || config()->isManaged(Config::DropToBackgroundOnCopy));
#ifdef KPXC_FEATURE_NETWORK
        configInt(QStringLiteral("faviconTimeout"), Config::FaviconDownloadTimeout, 1, 60);
        configBool(QStringLiteral("iconDownloadFallback"), Config::Security_IconDownloadFallback);
#endif
        configString(QStringLiteral("language"), Config::GUI_Language);
        add(
            QStringLiteral("fontSize"),
            [] { return config()->get(Config::GUI_FontSizeOffset).toInt(); },
            [](const QVariant& value) { config()->set(Config::GUI_FontSizeOffset, value.toInt()); },
            config()->isManaged(Config::GUI_FontSizeOffset));
        configBool(QStringLiteral("showToolbar"), Config::GUI_HideToolbar, true);
        configBool(QStringLiteral("movableToolbar"), Config::GUI_MovableToolbar);
        add(
            QStringLiteral("toolButtonStyle"),
            [] {
                bool ok = false;
                const int style = config()->get(Config::GUI_ToolButtonStyle).toInt(&ok);
                return ok ? style : static_cast<int>(Qt::ToolButtonIconOnly);
            },
            // Read back with toInt() by MainWindow::applySettingsChanges()
            [](const QVariant& value) {
                config()->set(Config::GUI_ToolButtonStyle,
                              QString::number(qBound(0, value.toInt(), static_cast<int>(Qt::ToolButtonFollowStyle))));
            },
            config()->isManaged(Config::GUI_ToolButtonStyle));
#ifndef Q_OS_MACOS
        configBool(QStringLiteral("showMenubar"), Config::GUI_HideMenubar, true);
#endif
        configBool(QStringLiteral("monospaceNotes"), Config::GUI_MonospaceNotes);
        configBool(QStringLiteral("colorPasswords"), Config::GUI_ColorPasswords);
        configBool(QStringLiteral("showTrayIcon"), Config::GUI_ShowTrayIcon);
        add(
            QStringLiteral("trayIconAppearance"),
            [] { return icons()->trayIconAppearance(); },
            [](const QVariant& value) { config()->set(Config::GUI_TrayIconAppearance, value.toString()); },
            config()->isManaged(Config::GUI_TrayIconAppearance));
        configBool(QStringLiteral("minimizeToTray"), Config::GUI_MinimizeToTray);
        configBool(QStringLiteral("minimizeOnClose"), Config::GUI_MinimizeOnClose);

        // Auto-Type
        configBool(QStringLiteral("autoTypeAsk"), Config::Security_AutoTypeAsk);
        configBool(QStringLiteral("autoTypeSkipMainWindowConfirmation"),
                   Config::Security_AutoTypeSkipMainWindowConfirmation);
        configBool(QStringLiteral("autoTypeRelock"), Config::Security_RelockAutoType);
        configBool(QStringLiteral("autoTypeTitleMatch"), Config::AutoTypeEntryTitleMatch);
        configBool(QStringLiteral("autoTypeUrlMatch"), Config::AutoTypeEntryURLMatch);
        configBool(QStringLiteral("autoTypeHideExpired"), Config::AutoTypeHideExpiredEntry);
        configInt(QStringLiteral("autoTypeRetypeTime"), Config::GlobalAutoTypeRetypeTime, 0, 60);
        configInt(QStringLiteral("autoTypeDelay"), Config::AutoTypeDelay, 0, 1000);
        configInt(QStringLiteral("autoTypeStartDelay"), Config::AutoTypeStartDelay, 100, 10000);
        add(
            QStringLiteral("globalAutoType"),
            [this] {
                const int key = config()->get(Config::GlobalAutoTypeKey).toInt();
                const int modifiers = config()->get(Config::GlobalAutoTypeModifiers).toInt();
                return key > 0 && modifiers > 0 ? keySequence(key, modifiers) : QVariantMap();
            },
            // Stored and registered as by the standard page's ShortcutWidget
            [this](const QVariant& value) {
                const auto map = value.toMap();
                const auto key = static_cast<Qt::Key>(map.value(QStringLiteral("key")).toInt());
                const auto modifiers =
                    static_cast<Qt::KeyboardModifiers>(map.value(QStringLiteral("modifiers")).toInt());
                const bool valid = key > 0 && modifiers != Qt::NoModifier;
                config()->set(Config::GlobalAutoTypeKey, valid ? static_cast<int>(key) : 0);
                config()->set(Config::GlobalAutoTypeModifiers, valid ? static_cast<int>(modifiers) : 0);
                if (!valid) {
                    autoType()->unregisterGlobalShortcut();
                    return;
                }
                QString error;
                if (!autoType()->registerGlobalShortcut(key, modifiers, &error)) {
                    emit message(error);
                }
            },
            config()->isManaged(Config::GlobalAutoTypeKey) || config()->isManaged(Config::GlobalAutoTypeModifiers));

        // ---- Security
        configBool(QStringLiteral("clearClipboard"), Config::Security_ClearClipboard);
        configInt(QStringLiteral("clearClipboardTimeout"), Config::Security_ClearClipboardTimeout, 1, 999);
        configBool(QStringLiteral("clearSearch"), Config::Security_ClearSearch);
        configInt(QStringLiteral("clearSearchTimeout"), Config::Security_ClearSearchTimeout, 1, 1440);
        configBool(QStringLiteral("lockIdle"), Config::Security_LockDatabaseIdle);
        configInt(QStringLiteral("lockIdleSeconds"), Config::Security_LockDatabaseIdleSeconds, 10, 43200);
        configBool(QStringLiteral("lockOnScreenLock"), Config::Security_LockDatabaseScreenLock);
        configBool(QStringLiteral("lockOnUserSwitch"), Config::Security_LockDatabaseOnUserSwitch);
        configBool(QStringLiteral("lockOnMinimize"), Config::Security_LockDatabaseMinimize);
        configBool(QStringLiteral("quickUnlock"), Config::Security_QuickUnlock);
        m_registry[QStringLiteral("quickUnlock")].managed |= !quickUnlockAvailable();
        configBool(QStringLiteral("passwordsHidden"), Config::Security_PasswordsHidden);
        configBool(QStringLiteral("passwordEmptyPlaceholder"), Config::Security_PasswordEmptyPlaceholder);
        configBool(QStringLiteral("hidePasswordPreview"), Config::Security_HidePasswordPreviewPanel);
        configBool(QStringLiteral("hideTotpPreview"), Config::Security_HideTotpPreviewPanel);
        configBool(QStringLiteral("hideNotesPreview"), Config::Security_HideNotes);

#ifdef KPXC_FEATURE_BROWSER
        // ---- Browser Integration (BrowserSettingsWidget)
        auto browserBool =
            [&add](const QString& id, bool (BrowserSettings::*get)(), void (BrowserSettings::*set)(bool)) {
                add(
                    id,
                    [get] { return (browserSettings()->*get)(); },
                    [set](const QVariant& value) { (browserSettings()->*set)(value.toBool()); });
            };
        browserBool(QStringLiteral("browserEnabled"), &BrowserSettings::isEnabled, &BrowserSettings::setEnabled);
        browserBool(QStringLiteral("browserUnlockDatabase"),
                    &BrowserSettings::unlockDatabase,
                    &BrowserSettings::setUnlockDatabase);
        browserBool(QStringLiteral("browserMatchUrlScheme"),
                    &BrowserSettings::matchUrlScheme,
                    &BrowserSettings::setMatchUrlScheme);
        browserBool(QStringLiteral("browserBestMatchOnly"),
                    &BrowserSettings::bestMatchOnly,
                    &BrowserSettings::setBestMatchOnly);
        browserBool(QStringLiteral("browserAllowExpired"),
                    &BrowserSettings::allowExpiredCredentials,
                    &BrowserSettings::setAllowExpiredCredentials);
        browserBool(QStringLiteral("browserSearchAllDatabases"),
                    &BrowserSettings::searchInAllDatabases,
                    &BrowserSettings::setSearchInAllDatabases);
        browserBool(QStringLiteral("browserAlwaysAllowAccess"),
                    &BrowserSettings::alwaysAllowAccess,
                    &BrowserSettings::setAlwaysAllowAccess);
        browserBool(QStringLiteral("browserAlwaysAllowUpdate"),
                    &BrowserSettings::alwaysAllowUpdate,
                    &BrowserSettings::setAlwaysAllowUpdate);
        browserBool(QStringLiteral("browserHttpAuthPermission"),
                    &BrowserSettings::httpAuthPermission,
                    &BrowserSettings::setHttpAuthPermission);
        browserBool(QStringLiteral("browserSupportKphFields"),
                    &BrowserSettings::supportKphFields,
                    &BrowserSettings::setSupportKphFields);
        browserBool(QStringLiteral("browserAllowLocalhostWithPasskeys"),
                    &BrowserSettings::allowLocalhostWithPasskeys,
                    &BrowserSettings::setAllowLocalhostWithPasskeys);
        browserBool(QStringLiteral("browserNoMigrationPrompt"),
                    &BrowserSettings::noMigrationPrompt,
                    &BrowserSettings::setNoMigrationPrompt);
        browserBool(QStringLiteral("browserUpdateBinaryPath"),
                    &BrowserSettings::updateBinaryPath,
                    &BrowserSettings::setUpdateBinaryPath);
        browserBool(QStringLiteral("browserAllowGetDatabaseEntries"),
                    &BrowserSettings::allowGetDatabaseEntriesRequest,
                    &BrowserSettings::setAllowGetDatabaseEntriesRequest);
        browserBool(QStringLiteral("browserUseCustomProxy"),
                    &BrowserSettings::useCustomProxy,
                    &BrowserSettings::setUseCustomProxy);
        add(
            QStringLiteral("browserCustomProxyLocation"),
            [] { return browserSettings()->replaceHomePath(browserSettings()->customProxyLocation()); },
            [](const QVariant& value) {
                browserSettings()->setCustomProxyLocation(
                    browserSettings()->replaceTildeHomePath(value.toString().trimmed()));
            });
        const QList<QPair<QString, BrowserShared::SupportedBrowsers>> browsers = {
            {QStringLiteral("browserChrome"), BrowserShared::CHROME},
            {QStringLiteral("browserChromium"), BrowserShared::CHROMIUM},
            {QStringLiteral("browserFirefox"), BrowserShared::FIREFOX},
            {QStringLiteral("browserEdge"), BrowserShared::EDGE},
#ifndef Q_OS_WIN
            {QStringLiteral("browserBrave"), BrowserShared::BRAVE},
            {QStringLiteral("browserVivaldi"), BrowserShared::VIVALDI},
            {QStringLiteral("browserTorBrowser"), BrowserShared::TOR_BROWSER},
#endif
        };
        for (const auto& browserId : browsers) {
            const auto type = browserId.second;
            add(
                browserId.first,
                [type] { return browserSettings()->browserSupport(type); },
                [type](const QVariant& value) { browserSettings()->setBrowserSupport(type, value.toBool()); });
        }
#ifndef Q_OS_WIN
        // Applied together in save() (the location is cleared when the custom browser is off)
        add(QStringLiteral("browserCustom"), [] { return browserSettings()->customBrowserSupport(); }, nullptr);
        add(
            QStringLiteral("browserCustomType"),
            [] { return browserSettings()->customBrowserType(); },
            [](const QVariant& value) { browserSettings()->setCustomBrowserType(value.toInt()); });
        add(
            QStringLiteral("browserCustomLocation"),
            [] { return browserSettings()->replaceHomePath(browserSettings()->customBrowserLocation()); },
            nullptr);
#endif
#endif

#ifdef KPXC_FEATURE_SSHAGENT
        // ---- SSH Agent (AgentSettingsWidget), applied in save(): the overrides before enabling
        add(QStringLiteral("sshEnabled"), [] { return sshAgent()->isEnabled(); }, nullptr);
        add(QStringLiteral("sshAuthSockOverride"), [] { return sshAgent()->authSockOverride(); }, nullptr);
        add(
            QStringLiteral("sshSecurityKeyProviderOverride"),
            [] { return sshAgent()->securityKeyProviderOverride(); },
            nullptr);
#endif

        // ---- KeeShare (SettingsWidgetKeeShare), applied in save()
        add(QStringLiteral("keeShareImport"), [] { return KeeShare::active().in; }, nullptr);
        add(QStringLiteral("keeShareExport"), [] { return KeeShare::active().out; }, nullptr);
        configBool(QStringLiteral("keeShareQuietSuccess"), Config::KeeShare_QuietSuccess);
        add(QStringLiteral("keeShareSigner"), [this] { return m_own.certificate.signer; }, nullptr);
    }

    QVariantMap QuickSettings::numberInfo(const QString& id, int from, int to, const QString& suffix) const
    {
        const auto setting = m_registry.value(id);
        return {{QStringLiteral("id"), id},
                {QStringLiteral("value"), setting.get ? setting.get() : QVariant()},
                {QStringLiteral("from"), from},
                {QStringLiteral("to"), to},
                {QStringLiteral("suffix"), suffix.trimmed()},
                {QStringLiteral("managed"), setting.managed}};
    }

    QVariantMap
    QuickSettings::item(const QString& id, const QString& type, const QString& label, const QVariantMap& extra) const
    {
        const auto setting = m_registry.value(id);
        QVariantMap map{{QStringLiteral("id"), id},
                        {QStringLiteral("type"), type},
                        {QStringLiteral("label"), label},
                        {QStringLiteral("value"), setting.get ? setting.get() : QVariant()},
                        {QStringLiteral("managed"), setting.managed},
                        {QStringLiteral("enabled"), !setting.managed}};
        map.insert(extra);
        return map;
    }

    void QuickSettings::buildSections()
    {
        auto boolItem = [this](const QString& id, const QString& label, const QVariantMap& extra = {}) {
            return item(id, QStringLiteral("bool"), label, extra);
        };
        auto numberItem = [this](const QString& id,
                                 const QString& label,
                                 int from,
                                 int to,
                                 const QString& suffix,
                                 const QVariantMap& extra = {}) {
            QVariantMap map{{QStringLiteral("from"), from},
                            {QStringLiteral("to"), to},
                            {QStringLiteral("suffix"), suffix.trimmed()}};
            map.insert(extra);
            return item(id, QStringLiteral("number"), label, map);
        };
        auto choiceItem = [this](const QString& id,
                                 const QString& label,
                                 const QVariantList& options,
                                 const QVariantMap& extra = {}) {
            QVariantMap map{{QStringLiteral("options"), options}};
            map.insert(extra);
            return item(id, QStringLiteral("choice"), label, map);
        };
        auto textItem = [this](const QString& id, const QString& label, const QVariantMap& extra = {}) {
            return item(id, QStringLiteral("text"), label, extra);
        };
        auto readonlyItem = [](const QString& label, const QString& text) {
            return QVariantMap{{QStringLiteral("type"), QStringLiteral("readonly")},
                               {QStringLiteral("label"), label},
                               {QStringLiteral("value"), text},
                               {QStringLiteral("enabled"), true}};
        };
        auto infoItem = [](const QString& text, const QString& level) {
            return QVariantMap{{QStringLiteral("type"), QStringLiteral("info")},
                               {QStringLiteral("label"), text},
                               {QStringLiteral("level"), level},
                               {QStringLiteral("enabled"), true}};
        };
        auto buttonItem = [](const QString& action, const QString& label, const QString& icon) {
            return QVariantMap{{QStringLiteral("type"), QStringLiteral("button")},
                               {QStringLiteral("action"), action},
                               {QStringLiteral("label"), label},
                               {QStringLiteral("icon"), icon},
                               {QStringLiteral("enabled"), true}};
        };
        auto section = [](const QString& page, const QString& title, const QString& icon, const QVariantList& items) {
            return QVariantMap{{QStringLiteral("page"), page},
                               {QStringLiteral("title"), title},
                               {QStringLiteral("icon"), icon},
                               {QStringLiteral("items"), items}};
        };
        auto by = [](const QString& key, const QString& id) { return QVariantMap{{key, id}}; };
        const auto enabledBy = QStringLiteral("enabledBy");

        m_sections.clear();
        const QString generalPage = QStringLiteral("general");
        const QString securityPage = QStringLiteral("security");

        // Interface mode, as InterfaceModeComboBox
        const QVariantList modes{option(toString(InterfaceMode::Classic), tr("Classic")),
                                 option(toString(InterfaceMode::Modern), tr("Modern"))};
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

        // ---- General
        QVariantList startup{
            boolItem(QStringLiteral("singleInstance"), general("Start only a single instance of KeePassXC")),
            boolItem(QStringLiteral("launchAtStartup"), general("Automatically launch KeePassXC at system startup")),
            boolItem(QStringLiteral("minimizeOnStartup"), general("Minimize window at application startup")),
            boolItem(QStringLiteral("minimizeAfterUnlock"),
                     general("Minimize window after unlocking database"),
                     {{QStringLiteral("enabled"),
                       !lockMinimizeEnforced && !config()->isManaged(Config::MinimizeAfterUnlock)},
                      {QStringLiteral("value"),
                       !lockMinimizeEnforced && config()->get(Config::MinimizeAfterUnlock).toBool()},
                      {QStringLiteral("whenOn"), QVariantMap{{QStringLiteral("lockOnMinimize"), false}}}}),
            boolItem(QStringLiteral("rememberLastDatabases"),
                     general("Remember previously used databases"),
                     {{QStringLiteral("number"),
                       numberInfo(QStringLiteral("numberOfRememberedLastDatabases"), 1, 25, general(" recent files"))},
                      {QStringLiteral("whenOff"),
                       QVariantMap{{QStringLiteral("rememberLastKeyFiles"), false},
                                   {QStringLiteral("openPreviousDatabasesOnStartup"), false}}}}),
            boolItem(QStringLiteral("openPreviousDatabasesOnStartup"),
                     general("Load previously open databases on startup"),
                     by(enabledBy, QStringLiteral("rememberLastDatabases"))),
            boolItem(QStringLiteral("rememberLastKeyFiles"),
                     general("Remember database key files and security dongles"),
                     by(enabledBy, QStringLiteral("rememberLastDatabases")))};
#ifdef KPXC_FEATURE_UPDATES
        startup << boolItem(QStringLiteral("checkForUpdates"),
                            general("Check for updates at application startup once per week"))
                << boolItem(QStringLiteral("checkForUpdatesIncludeBetas"),
                            general("Include beta releases when checking for updates"),
                            by(enabledBy, QStringLiteral("checkForUpdates")));
#endif
        m_sections << section(generalPage, general("Startup"), QStringLiteral("clock"), startup);

        m_sections << section(
            generalPage,
            general("File Management"),
            QStringLiteral("save"),
            {boolItem(QStringLiteral("autoSaveAfterEveryChange"),
                      general("Automatically save after every change"),
                      {{QStringLiteral("whenOn"),
                        QVariantMap{{QStringLiteral("autoSaveOnExit"), true},
                                    {QStringLiteral("autoSaveNonDataChanges"), true}}}}),
             boolItem(QStringLiteral("autoSaveOnExit"),
                      general("Automatically save when locking database"),
                      by(QStringLiteral("disabledBy"), QStringLiteral("autoSaveAfterEveryChange"))),
             boolItem(QStringLiteral("autoSaveNonDataChanges"),
                      general("Automatically save non-data changes when locking database"),
                      by(QStringLiteral("disabledBy"), QStringLiteral("autoSaveAfterEveryChange"))),
             boolItem(QStringLiteral("autoReloadOnChange"),
                      general("Automatically reload the database when modified externally")),
             boolItem(QStringLiteral("backupBeforeSave"), general("Backup database file before saving")),
             textItem(QStringLiteral("backupFilePath"),
                      general("Destination format:"),
                      {{enabledBy, QStringLiteral("backupBeforeSave")},
                       {QStringLiteral("placeholder"), QStringLiteral("{DB_FILENAME}.old.kdbx")},
                       {QStringLiteral("browse"), QStringLiteral("backup")},
                       {QStringLiteral("browseLabel"), general("Choose folder...")}}),
             boolItem(QStringLiteral("useAlternativeSave"),
                      general("Use alternative saving method (may solve problems with Dropbox, Google Drive, GVFS, "
                              "etc.)")),
             choiceItem(QStringLiteral("alternativeSaveMethod"),
                        QString(),
                        {option(0, general("Temporary file moved into place")),
                         option(1, general("Directly write to database file (dangerous)"))},
                        by(enabledBy, QStringLiteral("useAlternativeSave")))});

        QVariantList entries{
            boolItem(QStringLiteral("autocompleteSuggestions"),
                     general("Show autocomplete suggestions for username and additional attributes")),
            boolItem(QStringLiteral("confirmMoveToRecycleBin"),
                     general("Show confirmation before moving entries to recycle bin")),
            boolItem(QStringLiteral("autoGeneratePasswordForNewEntries"),
                     general("Auto-generate password for new entries")),
            boolItem(QStringLiteral("copyOnDoubleClick"), general("Copy data on double clicking field in entry view")),
            choiceItem(QStringLiteral("urlDoubleClickAction"),
                       general("Double-click action for URL:"),
                       {option(0, general("Open entry URL in browser")),
                        option(1, general("Copy entry URL to clipboard")),
                        option(2, general("Edit entry"))}),
            boolItem(QStringLiteral("useGroupIconOnEntryCreation"), general("Use group icon on entry creation")),
            boolItem(QStringLiteral("minimizeOnOpenUrl"), general("Minimize when opening a URL")),
            boolItem(QStringLiteral("hideWindowOnCopy"), general("Hide window when copying to clipboard")),
            choiceItem(QStringLiteral("hideWindowMode"),
                       QString(),
                       {option(QStringLiteral("minimize"), general("Minimize")),
                        option(QStringLiteral("background"), general("Drop to background"))},
                       by(enabledBy, QStringLiteral("hideWindowOnCopy"))),
            boolItem(QStringLiteral("showExpiredOnUnlock"),
                     general("On database unlock, show entries that will expire within"),
                     {{QStringLiteral("number"),
                       numberInfo(QStringLiteral("showExpiredOnUnlockDays"), 0, 90, general(" days"))}})};
#ifdef KPXC_FEATURE_NETWORK
        entries << numberItem(
            QStringLiteral("faviconTimeout"), general("Favicon download timeout:"), 1, 60, general(" sec"));
#endif
        m_sections << section(generalPage, general("Entry Management"), QStringLiteral("key"), entries);

        // Languages, tool button styles, tray icons and font sizes of ApplicationSettingsWidget::loadSettings()
        QVariantList languages;
        for (const auto& language : Translator::availableLanguages()) {
            languages << option(language.first, language.second);
        }
        QVariantList fontSizes{option(-1, settingsWidget("Small")),
                               option(0, settingsWidget("Normal")),
                               option(1, settingsWidget("Medium")),
                               option(2, settingsWidget("Large"))};
        const int fontSize = config()->get(Config::GUI_FontSizeOffset).toInt();
        if (fontSize < -1 || fontSize > 2) {
            fontSizes << option(fontSize, settingsWidget("Custom"));
        }
        QVariantList trayIcons;
#if defined(Q_OS_MACOS) || defined(Q_OS_WIN)
        trayIcons << option(QStringLiteral("monochrome"), settingsWidget("Monochrome"));
#else
        trayIcons << option(QStringLiteral("monochrome-light"), settingsWidget("Monochrome (light)"))
                  << option(QStringLiteral("monochrome-dark"), settingsWidget("Monochrome (dark)"));
#endif
        trayIcons << option(QStringLiteral("colorful"), settingsWidget("Colorful"));

        QVariantList ui{
            choiceItem(QStringLiteral("language"),
                       general("Language:"),
                       languages,
                       {{QStringLiteral("note"), general("(restart program to activate)")}}),
            choiceItem(QStringLiteral("fontSize"), general("Font size:"), fontSizes),
            interfaceMode,
            boolItem(QStringLiteral("showToolbar"), general("Show toolbar")),
            boolItem(QStringLiteral("movableToolbar"),
                     general("Movable toolbar"),
                     by(enabledBy, QStringLiteral("showToolbar"))),
            choiceItem(QStringLiteral("toolButtonStyle"),
                       general("Toolbar button style:"),
                       {option(static_cast<int>(Qt::ToolButtonIconOnly), settingsWidget("Icon only")),
                        option(static_cast<int>(Qt::ToolButtonTextOnly), settingsWidget("Text only")),
                        option(static_cast<int>(Qt::ToolButtonTextBesideIcon), settingsWidget("Text beside icon")),
                        option(static_cast<int>(Qt::ToolButtonTextUnderIcon), settingsWidget("Text under icon")),
                        option(static_cast<int>(Qt::ToolButtonFollowStyle), settingsWidget("Follow style"))},
                       by(enabledBy, QStringLiteral("showToolbar")))};
#ifndef Q_OS_MACOS
        ui << boolItem(QStringLiteral("showMenubar"), general("Show menubar"));
#endif
        ui << boolItem(QStringLiteral("monospaceNotes"), general("Use monospaced font for notes"))
           << boolItem(QStringLiteral("colorPasswords"), general("Show passwords in color"))
           << boolItem(QStringLiteral("minimizeOnClose"), general("Minimize instead of app exit"))
           << boolItem(QStringLiteral("showTrayIcon"), general("Show a system tray icon"))
           << choiceItem(QStringLiteral("trayIconAppearance"),
                         general("Tray icon type:"),
                         trayIcons,
                         by(enabledBy, QStringLiteral("showTrayIcon")))
           << boolItem(QStringLiteral("minimizeToTray"),
                       general("Hide window to system tray when minimized"),
                       by(enabledBy, QStringLiteral("showTrayIcon")));
        m_sections << section(generalPage, general("User Interface"), QStringLiteral("layers"), ui);

        // Auto-Type, as the standard page: hidden when Auto-Type is not available, window matching only with
        // window access (otherwise "always ask" is on and fixed)
        if (autoType()->isAvailable()) {
            const bool windowAccess = autoType()->hasWindowAccess();
            QVariantList autoTypeItems;
            if (globalShortcutEditable()) {
                autoTypeItems << item(QStringLiteral("globalAutoType"),
                                      QStringLiteral("shortcut"),
                                      general("Global Auto-Type shortcut:"));
            }
            autoTypeItems << boolItem(
                QStringLiteral("autoTypeAsk"),
                general("Always ask before performing Auto-Type"),
                windowAccess ? QVariantMap()
                             : QVariantMap{{QStringLiteral("value"), true}, {QStringLiteral("enabled"), false}})
                          << boolItem(QStringLiteral("autoTypeSkipMainWindowConfirmation"),
                                      general("Skip confirmation for main window Auto-Type actions"),
                                      by(enabledBy, QStringLiteral("autoTypeAsk")))
                          << boolItem(QStringLiteral("autoTypeRelock"),
                                      general("Re-lock previously locked database after performing Auto-Type"));
            if (windowAccess) {
                autoTypeItems << boolItem(QStringLiteral("autoTypeTitleMatch"),
                                          general("Use entry title to match windows for global Auto-Type"))
                              << boolItem(QStringLiteral("autoTypeUrlMatch"),
                                          general("Use entry URL to match windows for global Auto-Type"));
            }
            autoTypeItems
                << boolItem(QStringLiteral("autoTypeHideExpired"), general("Hide expired entries from Auto-Type"))
                << numberItem(QStringLiteral("autoTypeRetypeTime"),
                              general("Remember last typed entry for:"),
                              0,
                              60,
                              general(" sec"))
                << numberItem(
                       QStringLiteral("autoTypeDelay"), general("Auto-Type typing delay:"), 0, 1000, general(" ms"))
                << numberItem(QStringLiteral("autoTypeStartDelay"),
                              general("Auto-Type start delay:"),
                              100,
                              10000,
                              general(" ms"));
            m_sections << section(generalPage, tr("Auto-Type"), QStringLiteral("keyboard"), autoTypeItems);
        }

        m_sections << section(
            generalPage,
            tr("Settings file"),
            QStringLiteral("gear"),
            {buttonItem(QStringLiteral("reset"), general("Reset settings to default…"), QStringLiteral("reset")),
             buttonItem(QStringLiteral("import"), general("Import settings…"), QStringLiteral("folder-open")),
             buttonItem(QStringLiteral("export"), general("Export settings…"), QStringLiteral("save"))});

        // ---- Security
        m_sections << section(
            securityPage,
            security("Timeouts"),
            QStringLiteral("clock"),
            {boolItem(QStringLiteral("clearClipboard"),
                      security("Clear clipboard after"),
                      {{QStringLiteral("number"),
                        numberInfo(QStringLiteral("clearClipboardTimeout"), 1, 999, security(" sec"))}}),
             boolItem(QStringLiteral("clearSearch"),
                      security("Clear search query after"),
                      {{QStringLiteral("number"),
                        numberInfo(QStringLiteral("clearSearchTimeout"), 1, 1440, security(" min"))}}),
             boolItem(QStringLiteral("lockIdle"),
                      security("Lock databases after inactivity of"),
                      {{QStringLiteral("number"),
                        numberInfo(QStringLiteral("lockIdleSeconds"), 10, 43200, security(" sec"))}})});
        QVariantList lockItems{boolItem(QStringLiteral("lockOnScreenLock"),
                                        security("Lock databases when session is locked or lid is closed"))};
#ifdef Q_OS_MACOS
        lockItems << boolItem(QStringLiteral("lockOnUserSwitch"), security("Lock databases when switching user"));
#endif
        lockItems << boolItem(
            QStringLiteral("lockOnMinimize"),
            security("Lock databases after minimizing the window"),
            {{QStringLiteral("value"), lockMinimize},
             {QStringLiteral("disabledBy"), lockMinimizeManaged ? QString() : QStringLiteral("minimizeAfterUnlock")}})
                  << boolItem(QStringLiteral("quickUnlock"),
                              security("Enable database quick unlock (Touch ID / Windows Hello)"),
                              {{QStringLiteral("managed"), config()->isManaged(Config::Security_QuickUnlock)}});
        m_sections << section(securityPage, security("Lock Options"), QStringLiteral("lock"), lockItems);
        m_sections << section(
            securityPage,
            security("Convenience"),
            QStringLiteral("eye-off"),
            {boolItem(QStringLiteral("passwordsHidden"), security("Hide passwords when editing them")),
             boolItem(QStringLiteral("passwordEmptyPlaceholder"),
                      security("Use placeholder for empty password fields")),
             boolItem(QStringLiteral("hidePasswordPreview"), security("Hide passwords in the entry preview panel")),
             boolItem(QStringLiteral("hideTotpPreview"), security("Hide TOTP in the entry preview panel")),
             boolItem(QStringLiteral("hideNotesPreview"), security("Hide notes in the entry preview panel"))});
#ifdef KPXC_FEATURE_NETWORK
        m_sections << section(securityPage,
                              security("Privacy"),
                              QStringLiteral("shield"),
                              {boolItem(QStringLiteral("iconDownloadFallback"),
                                        security("Use DuckDuckGo service to download website icons"))});
#endif

#ifdef KPXC_FEATURE_BROWSER
        // ---- Browser Integration
        const QString browserPage = QStringLiteral("browser");
        const auto onlyEnabled = by(enabledBy, QStringLiteral("browserEnabled"));
        QVariantList browserGeneral{
            boolItem(QStringLiteral("browserEnabled"), browser("Enable browser integration")),
            QVariantMap{{QStringLiteral("type"), QStringLiteral("info")},
                        {QStringLiteral("label"),
                         browser("KeePassXC-Browser is needed for the browser integration to work. <br />Download it "
                                 "for %1 and %2 and %3.")
                             .arg(QStringLiteral("<a href=\"https://addons.mozilla.org/firefox/addon/keepassxc-browser/"
                                                 "\">Firefox</a>"),
                                  QStringLiteral("<a href=\"https://chromewebstore.google.com/detail/keepassxc-browser/"
                                                 "oboonakemofpalcgghocfoadofidjkkk\">Google Chrome / Chromium / "
                                                 "Vivaldi / Brave</a>"),
                                  QStringLiteral("<a href=\"https://microsoftedge.microsoft.com/addons/detail/"
                                                 "pdffhmdngciaglkoonimfcmckehcpafo\">Microsoft Edge</a>"))},
                        {QStringLiteral("level"), QStringLiteral("info")},
                        {QStringLiteral("rich"), true},
                        {QStringLiteral("enabled"), true}},
            // Filled by the page from proxyMessage() with the values being edited
            QVariantMap{{QStringLiteral("type"), QStringLiteral("proxyMessage")}, {QStringLiteral("enabled"), true}}};
        m_sections << section(browserPage, tr("Browser Integration"), QStringLiteral("globe"), browserGeneral);

        QVariantList browserItems{boolItem(QStringLiteral("browserChrome"), browser("Google Chrome"), onlyEnabled),
                                  boolItem(QStringLiteral("browserChromium"), browser("Chromium"), onlyEnabled),
                                  boolItem(QStringLiteral("browserFirefox"), browser("Firefox"), onlyEnabled),
                                  boolItem(QStringLiteral("browserEdge"), QStringLiteral("Edge"), onlyEnabled)};
#ifndef Q_OS_WIN
        browserItems << boolItem(QStringLiteral("browserBrave"), browser("Brave"), onlyEnabled)
                     << boolItem(QStringLiteral("browserVivaldi"), browser("Vivaldi"), onlyEnabled)
                     << boolItem(QStringLiteral("browserTorBrowser"), browser("Tor Browser"), onlyEnabled);
#endif
        m_sections << section(
            browserPage, browser("Enable integration for these browsers:"), QStringLiteral("layers"), browserItems);

        m_sections << section(
            browserPage,
            tr("General"),
            QStringLiteral("sliders"),
            {boolItem(QStringLiteral("browserUnlockDatabase"),
                      browser("Request to unlock the database if it is locked"),
                      onlyEnabled),
             boolItem(QStringLiteral("browserMatchUrlScheme"),
                      browser("Match URL scheme (e.g., https://example.com)"),
                      onlyEnabled),
             boolItem(
                 QStringLiteral("browserBestMatchOnly"), browser("Return only best-matching credentials"), onlyEnabled),
             boolItem(
                 QStringLiteral("browserAllowExpired"), browser("Allow returning expired credentials"), onlyEnabled),
             boolItem(QStringLiteral("browserSearchAllDatabases"),
                      browser("Search in all opened databases for matching credentials"),
                      onlyEnabled)});

        QVariantList advanced{
            infoItem(browser("<b>Warning:</b> Only adjust these settings if necessary."), QStringLiteral("warning")),
            boolItem(QStringLiteral("browserAlwaysAllowAccess"),
                     browser("Never ask before accessing credentials"),
                     onlyEnabled),
            boolItem(QStringLiteral("browserAlwaysAllowUpdate"),
                     browser("Never ask before updating credentials"),
                     onlyEnabled),
            boolItem(QStringLiteral("browserHttpAuthPermission"),
                     browser("Do not ask permission for HTTP Basic Auth"),
                     onlyEnabled),
            boolItem(QStringLiteral("browserSupportKphFields"),
                     browser("Return advanced string fields which start with \"KPH: \""),
                     onlyEnabled),
            boolItem(QStringLiteral("browserAllowLocalhostWithPasskeys"),
                     browser("Allow using localhost with passkeys"),
                     onlyEnabled),
            boolItem(QStringLiteral("browserNoMigrationPrompt"),
                     browser("Do not prompt for KeePassHTTP settings migration."),
                     onlyEnabled),
            boolItem(QStringLiteral("browserUpdateBinaryPath"),
                     browser("Update native messaging manifest files at startup"),
                     onlyEnabled),
            boolItem(QStringLiteral("browserAllowGetDatabaseEntries"),
                     browser("Allow limited access to all entries in connected databases (ignores site access "
                             "restrictions)"),
                     onlyEnabled),
            boolItem(QStringLiteral("browserUseCustomProxy"), browser("Use a custom proxy location:"), onlyEnabled),
            textItem(QStringLiteral("browserCustomProxyLocation"),
                     QString(),
                     {{enabledBy, QStringLiteral("browserUseCustomProxy")},
                      {QStringLiteral("browse"), QStringLiteral("proxy")},
                      {QStringLiteral("browseLabel"), browser("Browse…")}})};
#ifndef Q_OS_WIN
        advanced << boolItem(
            QStringLiteral("browserCustom"), browser("Use a custom browser configuration location:"), onlyEnabled)
                 << choiceItem(QStringLiteral("browserCustomType"),
                               browser("Browser type:"),
                               {option(static_cast<int>(BrowserShared::FIREFOX), browser("Firefox")),
                                option(static_cast<int>(BrowserShared::CHROMIUM), browser("Chromium"))},
                               by(enabledBy, QStringLiteral("browserCustom")))
                 << textItem(
                        QStringLiteral("browserCustomLocation"),
                        browser("Config Location:"),
                        {{enabledBy, QStringLiteral("browserCustom")},
                         {QStringLiteral("placeholder"), QStringLiteral("~/.config/mozilla/native-messaging-hosts/")},
                         {QStringLiteral("browse"), QStringLiteral("browserFolder")},
                         {QStringLiteral("browseLabel"), browser("Browse…")}});
#endif
        m_sections << section(browserPage, tr("Advanced"), QStringLiteral("shield"), advanced);
#endif

#ifdef KPXC_FEATURE_SSHAGENT
        // ---- SSH Agent
        const auto sshOnly = by(enabledBy, QStringLiteral("sshEnabled"));
        const auto socket = sshAgent()->socketPath(false);
        const auto provider = sshAgent()->securityKeyProvider(false);
        QVariantList sshItems{boolItem(QStringLiteral("sshEnabled"), agent("Enable SSH Agent integration"))};
        if (!m_sshStatus.isEmpty()) {
            sshItems << infoItem(m_sshStatus, m_sshStatusLevel);
        }
        sshItems << readonlyItem(agent("SSH_AUTH_SOCK value"), socket.isEmpty() ? agent("(empty)") : socket)
                 << textItem(QStringLiteral("sshAuthSockOverride"), agent("SSH_AUTH_SOCK override"), sshOnly)
                 << readonlyItem(agent("SSH_SK_PROVIDER value"), provider.isEmpty() ? agent("(empty)") : provider)
                 << textItem(
                        QStringLiteral("sshSecurityKeyProviderOverride"), agent("SSH_SK_PROVIDER override"), sshOnly);
        m_sections << section(QStringLiteral("ssh"), tr("SSH Agent"), QStringLiteral("key"), sshItems);
#endif

        // ---- KeeShare
        m_sections << section(
            QStringLiteral("keeshare"),
            keeShare("Active"),
            QStringLiteral("layers"),
            {boolItem(QStringLiteral("keeShareImport"), keeShare("Allow import")),
             boolItem(QStringLiteral("keeShareExport"), keeShare("Allow export")),
             boolItem(QStringLiteral("keeShareQuietSuccess"), keeShare("Only show warnings and errors"))});
        m_sections << section(QStringLiteral("keeshare"),
                              keeShare("Own certificate"),
                              QStringLiteral("shield"),
                              {textItem(QStringLiteral("keeShareSigner"), keeShare("Signer:")),
                               QVariantMap{{QStringLiteral("type"), QStringLiteral("certificate")},
                                           {QStringLiteral("label"), keeShare("Fingerprint:")},
                                           {QStringLiteral("value"), m_own.certificate.fingerprint()},
                                           {QStringLiteral("buttonLabel"), keeShare("Generate")},
                                           {QStringLiteral("enabled"), true}}});
    }

    QVariantList QuickSettings::pages() const
    {
        QVariantList list{
            QVariantMap{{QStringLiteral("id"), QStringLiteral("general")},
                        {QStringLiteral("title"), tr("General")},
                        {QStringLiteral("icon"), QStringLiteral("gear")}},
            QVariantMap{{QStringLiteral("id"), QStringLiteral("security")},
                        {QStringLiteral("title"), tr("Security")},
                        {QStringLiteral("icon"), QStringLiteral("shield")}},
#ifdef KPXC_FEATURE_BROWSER
            QVariantMap{{QStringLiteral("id"), QStringLiteral("browser")},
                        {QStringLiteral("title"), tr("Browser Integration")},
                        {QStringLiteral("icon"), QStringLiteral("globe")}},
#endif
#ifdef KPXC_FEATURE_SSHAGENT
            QVariantMap{{QStringLiteral("id"), QStringLiteral("ssh")},
                        {QStringLiteral("title"), tr("SSH Agent")},
                        {QStringLiteral("icon"), QStringLiteral("key")}},
#endif
            QVariantMap{{QStringLiteral("id"), QStringLiteral("keeshare")},
                        {QStringLiteral("title"), QStringLiteral("KeeShare")},
                        {QStringLiteral("icon"), QStringLiteral("layers")}},
            QVariantMap{{QStringLiteral("id"), QStringLiteral("shortcuts")},
                        {QStringLiteral("title"), object("Shortcuts")},
                        {QStringLiteral("icon"), QStringLiteral("keyboard")}},
        };
        return list;
    }

    QVariantList QuickSettings::sections() const
    {
        return m_sections;
    }

    QVariantList QuickSettings::shortcuts() const
    {
        QVariantList list;
        const auto actions = ActionCollection::instance()->actions();
        for (int i = 0; i < actions.size(); ++i) {
            list << QVariantMap{{QStringLiteral("index"), i},
                                {QStringLiteral("name"), actionName(actions.at(i))},
                                {QStringLiteral("shortcut"), actions.at(i)->shortcut().toString()}};
        }
        return list;
    }

    QAction* QuickSettings::actionAt(int index) const
    {
        const auto actions = ActionCollection::instance()->actions();
        return index >= 0 && index < actions.size() ? actions.at(index) : nullptr;
    }

    // Same rules as ApplicationSettingsWidget::saveSettings() and the pages' saveSettings()
    bool QuickSettings::save(const QVariantMap& values)
    {
        if (config()->hasAccessError()) {
            emit message(settingsWidget("Access error for config file %1").arg(config()->getFileName()));
            return false;
        }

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
        // Auto-save after every change turns the other auto-save options on (autoSaveToggled())
        if (effective.value(QStringLiteral("autoSaveAfterEveryChange")).toBool()) {
            effective.insert(QStringLiteral("autoSaveOnExit"), true);
            effective.insert(QStringLiteral("autoSaveNonDataChanges"), true);
        }
        // Without window access, Auto-Type always asks
        if (autoType()->isAvailable() && !autoType()->hasWindowAccess()) {
            effective.remove(QStringLiteral("autoTypeAsk"));
        }
        if (!globalShortcutEditable()) {
            effective.remove(QStringLiteral("globalAutoType"));
        }

        const auto languageBefore = config()->get(Config::GUI_Language).toString();
        for (auto it = effective.cbegin(); it != effective.cend(); ++it) {
            const auto setting = m_registry.value(it.key());
            if (!setting.set || setting.managed) {
                continue;
            }
            // Unchanged shortcut: not registered again
            if (it.key() == QLatin1String("globalAutoType") && setting.get().toMap() == it.value().toMap()) {
                continue;
            }
            setting.set(it.value());
        }

        bool restartForMode = false;
        if (effective.contains(QStringLiteral("interfaceMode")) && !config()->isManaged(Config::GUI_InterfaceMode)) {
            const auto mode = fromString(effective.value(QStringLiteral("interfaceMode")).toString());
            if (mode && *mode != configuredMode()) {
                setConfiguredMode(*mode);
                restartForMode = true;
            }
        }
        const bool restartForLanguage = config()->get(Config::GUI_Language).toString() != languageBefore;

#ifdef KPXC_FEATURE_BROWSER
        bool browserTouched = false;
        for (auto it = effective.cbegin(); it != effective.cend(); ++it) {
            browserTouched |= it.key().startsWith(QLatin1String("browser"));
        }
#ifndef Q_OS_WIN
        if (effective.contains(QStringLiteral("browserCustom"))) {
            const bool custom = effective.value(QStringLiteral("browserCustom")).toBool();
            const auto location = effective.value(QStringLiteral("browserCustomLocation"),
                                                  m_registry.value(QStringLiteral("browserCustomLocation")).get());
            browserSettings()->setCustomBrowserLocation(
                custom ? browserSettings()->replaceTildeHomePath(location.toString()) : QString());
            browserSettings()->setCustomBrowserSupport(custom);
            browserSettings()->setBrowserSupport(BrowserShared::CUSTOM, custom);
        }
#endif
        if (browserTouched) {
            // BrowserSettingsPage::saveSettings()
            browserService()->setEnabled(browserSettings()->isEnabled());
        }
#endif

#ifdef KPXC_FEATURE_SSHAGENT
        if (effective.contains(QStringLiteral("sshAuthSockOverride"))) {
            auto value = effective.value(QStringLiteral("sshAuthSockOverride")).toString().trimmed();
            sshAgent()->setAuthSockOverride(value);
        }
        if (effective.contains(QStringLiteral("sshSecurityKeyProviderOverride"))) {
            auto value = effective.value(QStringLiteral("sshSecurityKeyProviderOverride")).toString().trimmed();
            sshAgent()->setSecurityKeyProviderOverride(value);
        }
        if (effective.contains(QStringLiteral("sshEnabled"))) {
            sshAgent()->setEnabled(effective.value(QStringLiteral("sshEnabled")).toBool());
        }
#endif

        // KeeShare: the signer goes into the own certificate, then own and active are stored
        if (effective.contains(QStringLiteral("keeShareSigner"))) {
            const auto signer = effective.value(QStringLiteral("keeShareSigner")).toString();
            if (signer != m_own.certificate.signer) {
                m_own.certificate.signer = signer;
                m_ownChanged = true;
            }
        }
        if (m_ownChanged) {
            KeeShare::setOwn(m_own);
            m_ownChanged = false;
        }
        if (effective.contains(QStringLiteral("keeShareImport"))
            || effective.contains(QStringLiteral("keeShareExport"))) {
            auto active = KeeShare::active();
            active.in = effective.value(QStringLiteral("keeShareImport"), active.in).toBool();
            active.out = effective.value(QStringLiteral("keeShareExport"), active.out).toBool();
            KeeShare::setActive(active);
        }

        // Shortcuts: {index: portable text}
        const auto shortcutChanges = effective.value(QStringLiteral("shortcuts")).toMap();
        if (!shortcutChanges.isEmpty()) {
            for (auto it = shortcutChanges.cbegin(); it != shortcutChanges.cend(); ++it) {
                if (auto action = actionAt(it.key().toInt())) {
                    action->setShortcut(QKeySequence::fromString(it.value().toString(), QKeySequence::PortableText));
                }
            }
            ActionCollection::instance()->saveShortcuts();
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

        // Inactivity timer, tray icon, toolbar and chrome, as after the standard settings
        if (auto mainWindow = getMainWindow()) {
            QMetaObject::invokeMethod(mainWindow, "applySettingsChanges", Qt::QueuedConnection);
            if (restartForLanguage || restartForMode) {
                const auto text = restartForLanguage
                                      ? settingsWidget("You must restart the application to set the new language. "
                                                       "Would you like to restart now?")
                                      : tr("You must restart the application to change the interface style. "
                                           "Would you like to restart now?");
                QTimer::singleShot(200, mainWindow, [mainWindow, text] { mainWindow->restartApp(text); });
            }
        }
        reload();
        emit sectionsChanged();
        emit finished();
        return true;
    }

    QString QuickSettings::browse(const QString& kind, const QString& current)
    {
        // Closed while one of the dialogs below was open (lock, reload, another page): stop there
        SessionCall call(this);
        auto parent = getMainWindow();
        if (kind == QLatin1String("backup")) {
            // ApplicationSettingsWidget::selectBackupDirectory()
            const auto directory = fileDialog()->getExistingDirectory(
                parent, general("Select backup storage directory"), QDir::homePath());
            if (call.abandoned()) {
                return {};
            }
            return directory.isEmpty()
                       ? QString()
                       : QDir(directory).filePath(config()->getDefault(Config::BackupFilePathPattern).toString());
        }
#ifdef KPXC_FEATURE_BROWSER
        if (kind == QLatin1String("proxy")) {
            // BrowserSettingsWidget::showProxyLocationFileDialog()
            auto initial = browserSettings()->replaceTildeHomePath(current.trimmed());
            if (!QFileInfo::exists(initial)) {
                initial = QFileInfo(browserSettings()->proxyLocationAsInstalled()).filePath();
            }
            const auto location =
                QFileDialog::getOpenFileName(parent,
                                             browser("Select custom proxy location"),
                                             initial,
                                             QStringLiteral("%1 (*)").arg(browser("Executable Files")));
            if (call.abandoned()) {
                return {};
            }
            return location.isEmpty() ? QString() : browserSettings()->replaceHomePath(location);
        }
        if (kind == QLatin1String("browserFolder")) {
            const auto location =
                QFileDialog::getExistingDirectory(parent,
                                                  browser("Select native messaging host folder location"),
                                                  QFileInfo(QCoreApplication::applicationDirPath()).filePath());
            if (call.abandoned()) {
                return {};
            }
            return location.isEmpty() ? QString() : browserSettings()->replaceHomePath(location);
        }
#else
        Q_UNUSED(current)
#endif
        return {};
    }

    bool QuickSettings::resetSettings()
    {
        // Closed while one of the dialogs below was open (lock, reload, another page): stop there
        SessionCall call(this);
        // ApplicationSettingsWidget::resetSettings(): the pages added by plugins are not reset
        auto answer =
            QuickMessageBox::question(getMainWindow(),
                                      settingsWidget("Confirm Reset"),
                                      settingsWidget("Are you sure you want to reset all settings to default?"),
                                      MessageBox::Reset | MessageBox::Cancel,
                                      MessageBox::Cancel);
        if (call.abandoned()) {
            return {};
        }
        if (answer != MessageBox::Reset) {
            return false;
        }
        if (config()->hasAccessError()) {
            emit message(settingsWidget("Access error for config file %1").arg(config()->getFileName()));
            return false;
        }
        config()->resetToDefaults();
        config()->remove(Config::LastDatabases);
        config()->remove(Config::LastActiveDatabase);
        config()->remove(Config::LastKeyFiles);
        config()->remove(Config::LastDir);
        config()->sync();
        if (auto mainWindow = getMainWindow()) {
            QMetaObject::invokeMethod(mainWindow, "applySettingsChanges", Qt::QueuedConnection);
        }
        reload();
        emit sectionsChanged();
        return true;
    }

    bool QuickSettings::importSettings()
    {
        // Closed while one of the dialogs below was open (lock, reload, another page): stop there
        SessionCall call(this);
        const auto file =
            fileDialog()->getOpenFileName(getMainWindow(), settingsWidget("Import KeePassXC Settings"), {}, "*.ini");
        if (call.abandoned()) {
            return {};
        }
        if (file.isEmpty()) {
            return false;
        }
        if (!config()->importSettings(file)) {
            emit message(settingsWidget("Failed to import settings from %1, not a valid settings file.").arg(file));
            return false;
        }
        if (auto mainWindow = getMainWindow()) {
            QMetaObject::invokeMethod(mainWindow, "applySettingsChanges", Qt::QueuedConnection);
        }
        reload();
        emit sectionsChanged();
        return true;
    }

    void QuickSettings::exportSettings()
    {
        // Closed while one of the dialogs below was open (lock, reload, another page): stop there
        SessionCall call(this);
        const auto file =
            fileDialog()->getSaveFileName(getMainWindow(), settingsWidget("Export KeePassXC Settings"), {}, "*.ini");
        if (call.abandoned()) {
            return;
        }
        if (!file.isEmpty()) {
            config()->exportSettings(file);
        }
    }

    QVariantMap QuickSettings::generateCertificate()
    {
        // SettingsWidgetKeeShare::generateCertificate(); stored on save
        m_own = KeeShareSettings::Own::generate();
        m_ownChanged = true;
        return {{QStringLiteral("signer"), m_own.certificate.signer},
                {QStringLiteral("fingerprint"), m_own.certificate.fingerprint()}};
    }

    QString QuickSettings::proxyMessage(bool enabled, bool custom, const QString& location) const
    {
#if defined(KPXC_FEATURE_BROWSER) && !defined(KEEPASSXC_DIST_SNAP) && !defined(KEEPASSXC_DIST_FLATPAK)
        if (!enabled) {
            return {};
        }
        if (custom) {
            if (!QFile::exists(browserSettings()->replaceTildeHomePath(location.trimmed()))) {
                return browser("<b>Error:</b> The custom proxy location does not exist. Correct this in the advanced "
                               "settings tab.");
            }
            return {};
        }
        const auto installed = browserSettings()->proxyLocationAsInstalled();
        if (!QFile::exists(installed)) {
            return browser("<b>Error:</b> The installed proxy executable is missing from the expected location: "
                           "%1<br/>Please set a custom proxy location in the advanced settings or reinstall the "
                           "application.")
                .arg(installed);
        }
        return {};
#else
        Q_UNUSED(enabled)
        Q_UNUSED(custom)
        Q_UNUSED(location)
        return {};
#endif
    }

    QVariantMap QuickSettings::keySequence(int key, int modifiers) const
    {
        switch (key) {
        case 0:
        case Qt::Key_unknown:
        case Qt::Key_Shift:
        case Qt::Key_Control:
        case Qt::Key_Meta:
        case Qt::Key_Alt:
        case Qt::Key_AltGr:
            return {};
        default:
            break;
        }
        const auto mods = static_cast<Qt::KeyboardModifiers>(modifiers)
                          & (Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier);
        if (mods == Qt::NoModifier) {
            return {};
        }
        const QKeySequence sequence(QKeyCombination(mods, static_cast<Qt::Key>(key)));
        return {{QStringLiteral("key"), key},
                {QStringLiteral("modifiers"), static_cast<int>(mods)},
                {QStringLiteral("text"), sequence.toString(QKeySequence::NativeText)},
                {QStringLiteral("portable"), sequence.toString(QKeySequence::PortableText)}};
    }

    QString QuickSettings::nativeShortcut(const QString& portable) const
    {
        return QKeySequence::fromString(portable, QKeySequence::PortableText).toString(QKeySequence::NativeText);
    }

    QString QuickSettings::defaultShortcut(int index) const
    {
        auto action = actionAt(index);
        return action ? ActionCollection::instance()->defaultShortcut(action).toString() : QString();
    }

    bool QuickSettings::confirmShortcutConflict(const QString& name, const QString& portable)
    {
        // Closed while one of the dialogs below was open (lock, reload, another page): stop there
        SessionCall call(this);
        // ShortcutSettingsWidget::onDoubleClicked()
        auto answer = QuickMessageBox::question(
            getMainWindow(),
            object("Shortcut Conflict"),
            object("Shortcut %1 conflicts with '%2'. Overwrite shortcut?")
                .arg(QKeySequence::fromString(portable, QKeySequence::PortableText).toString(), name),
            MessageBox::Overwrite | MessageBox::Discard,
            MessageBox::Discard);
        if (call.abandoned()) {
            return {};
        }
        return answer == MessageBox::Overwrite;
    }

    QVariantMap QuickSettings::shortcutConflict(int index, const QString& portable, const QVariantMap& changes) const
    {
        auto action = actionAt(index);
        const auto change = QKeySequence::fromString(portable, QKeySequence::PortableText);
        if (!action || change.isEmpty()) {
            return {};
        }
        auto changed = [&changes](QAction* other, QKeySequence* sequence) {
            const auto actions = ActionCollection::instance()->actions();
            const auto key = QString::number(actions.indexOf(other));
            if (!changes.contains(key)) {
                return false;
            }
            *sequence = QKeySequence::fromString(changes.value(key).toString(), QKeySequence::PortableText);
            return true;
        };
        QAction* conflict = ActionCollection::instance()->isConflictingShortcut(action, change);
        bool hasConflict = false;
        if (conflict) {
            // A conflict with an action whose shortcut is being changed counts only if it keeps this one
            QKeySequence pending;
            hasConflict = !changed(conflict, &pending) || pending == change;
        } else {
            const auto actions = ActionCollection::instance()->actions();
            for (auto it = changes.cbegin(); it != changes.cend(); ++it) {
                const int other = it.key().toInt();
                if (other != index
                    && QKeySequence::fromString(it.value().toString(), QKeySequence::PortableText) == change) {
                    conflict = actionAt(other);
                    hasConflict = conflict != nullptr;
                    break;
                }
            }
        }
        if (!hasConflict) {
            return {};
        }
        return {{QStringLiteral("index"), ActionCollection::instance()->actions().indexOf(conflict)},
                {QStringLiteral("name"), actionName(conflict)}};
    }
} // namespace ModernUI
