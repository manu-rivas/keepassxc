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

#include "TestInterfaceMode.h"

#include <QTest>

#include "core/Config.h"
#include "gui-modernui/InterfaceMode.h"
#include "util/TemporaryFile.h"

QTEST_GUILESS_MAIN(TestInterfaceMode)

using ModernUI::InterfaceMode;

void TestInterfaceMode::init()
{
    m_configFile.reset(new TemporaryFile());
    m_localConfigFile.reset(new TemporaryFile());
    QVERIFY(m_configFile->open());
    QVERIFY(m_localConfigFile->open());
    m_configFile->close();
    m_localConfigFile->close();
    reloadConfig();
}

void TestInterfaceMode::cleanup()
{
    m_configFile->remove();
    m_localConfigFile->remove();
}

// Simulates a new process: the config is re-read from disk.
void TestInterfaceMode::reloadConfig()
{
    if (Config::instance()) {
        config()->sync();
    }
    Config::createConfigFromFile(m_configFile->fileName(), m_localConfigFile->fileName());
}

void TestInterfaceMode::testParsing()
{
    QCOMPARE(ModernUI::toString(InterfaceMode::Classic), QString("classic"));
    QCOMPARE(ModernUI::toString(InterfaceMode::Modern), QString("modern"));
    QVERIFY(ModernUI::fromString("classic") == InterfaceMode::Classic);
    QVERIFY(!ModernUI::fromString("").has_value());
    QVERIFY(!ModernUI::fromString("fancy").has_value());
    QCOMPARE(ModernUI::fromString(" Modern ") == InterfaceMode::Modern, ModernUI::isModernAvailable());
}

void TestInterfaceMode::testDefaultIsClassic()
{
    QVERIFY(ModernUI::configuredMode() == InterfaceMode::Classic);

    ModernUI::StartupResult result;
    QVERIFY(ModernUI::resolveStartupMode({}, result));
    QVERIFY(result.mode == InterfaceMode::Classic);
    QVERIFY(ModernUI::currentMode() == InterfaceMode::Classic);
    QVERIFY(!result.overridden);
    QVERIFY(!result.recoveredFromFailedStartup);
    QVERIFY(!config()->get(Config::GUI_InterfaceStartupPending).toBool());
}

void TestInterfaceMode::testPreferencePersistsAcrossRestart()
{
    if (!ModernUI::isModernAvailable()) {
        QSKIP("Built without the Modern UI");
    }
    ModernUI::setConfiguredMode(InterfaceMode::Modern);
    reloadConfig();
    QVERIFY(ModernUI::configuredMode() == InterfaceMode::Modern);

    ModernUI::StartupResult result;
    QVERIFY(ModernUI::resolveStartupMode({}, result));
    QVERIFY(result.mode == InterfaceMode::Modern);
    QVERIFY(ModernUI::currentMode() == InterfaceMode::Modern);
    ModernUI::markStartupComplete();

    ModernUI::setConfiguredMode(InterfaceMode::Classic);
    reloadConfig();
    QVERIFY(ModernUI::configuredMode() == InterfaceMode::Classic);
}

void TestInterfaceMode::testInvalidStoredValueFallsBackToClassic()
{
    config()->set(Config::GUI_InterfaceMode, "garbage");
    reloadConfig();
    QVERIFY(ModernUI::configuredMode() == InterfaceMode::Classic);

    ModernUI::StartupResult result;
    QVERIFY(ModernUI::resolveStartupMode({}, result));
    QVERIFY(result.mode == InterfaceMode::Classic);
}

void TestInterfaceMode::testOverrideClassic()
{
    if (!ModernUI::isModernAvailable()) {
        QSKIP("Built without the Modern UI");
    }
    ModernUI::setConfiguredMode(InterfaceMode::Modern);

    ModernUI::StartupResult result;
    QVERIFY(ModernUI::resolveStartupMode("classic", result));
    QVERIFY(result.mode == InterfaceMode::Classic);
    QVERIFY(result.overridden);
    // Override is never persisted and does not arm the crash guard
    QVERIFY(ModernUI::configuredMode() == InterfaceMode::Modern);
    QVERIFY(!config()->get(Config::GUI_InterfaceStartupPending).toBool());
}

void TestInterfaceMode::testOverrideModern()
{
    if (!ModernUI::isModernAvailable()) {
        QSKIP("Built without the Modern UI");
    }
    ModernUI::StartupResult result;
    QVERIFY(ModernUI::resolveStartupMode("modern", result));
    QVERIFY(result.mode == InterfaceMode::Modern);
    QVERIFY(ModernUI::currentMode() == InterfaceMode::Modern);
    QVERIFY(result.overridden);
    QVERIFY(ModernUI::configuredMode() == InterfaceMode::Classic);
}

void TestInterfaceMode::testInvalidOverride()
{
    ModernUI::StartupResult result;
    QString error;
    QVERIFY(!ModernUI::resolveStartupMode("fancy", result, &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(ModernUI::currentMode() == InterfaceMode::Classic);
}

void TestInterfaceMode::testCrashGuardRecoversToClassic()
{
    if (!ModernUI::isModernAvailable()) {
        QSKIP("Built without the Modern UI");
    }
    ModernUI::setConfiguredMode(InterfaceMode::Modern);

    // First launch arms the guard and "crashes" before markStartupComplete()
    ModernUI::StartupResult result;
    QVERIFY(ModernUI::resolveStartupMode({}, result));
    QVERIFY(result.mode == InterfaceMode::Modern);
    QVERIFY(config()->get(Config::GUI_InterfaceStartupPending).toBool());

    // Next launch detects the incomplete startup and recovers
    reloadConfig();
    QVERIFY(ModernUI::resolveStartupMode({}, result));
    QVERIFY(result.mode == InterfaceMode::Classic);
    QVERIFY(result.recoveredFromFailedStartup);
    QVERIFY(ModernUI::currentMode() == InterfaceMode::Classic);
    QVERIFY(ModernUI::configuredMode() == InterfaceMode::Classic);
    QVERIFY(!config()->get(Config::GUI_InterfaceStartupPending).toBool());

    // The recovery is durable
    reloadConfig();
    QVERIFY(ModernUI::resolveStartupMode({}, result));
    QVERIFY(result.mode == InterfaceMode::Classic);
    QVERIFY(!result.recoveredFromFailedStartup);
}

void TestInterfaceMode::testCompletedStartupDoesNotRecover()
{
    if (!ModernUI::isModernAvailable()) {
        QSKIP("Built without the Modern UI");
    }
    ModernUI::setConfiguredMode(InterfaceMode::Modern);

    ModernUI::StartupResult result;
    QVERIFY(ModernUI::resolveStartupMode({}, result));
    ModernUI::markStartupComplete();
    QVERIFY(!config()->get(Config::GUI_InterfaceStartupPending).toBool());

    reloadConfig();
    QVERIFY(ModernUI::resolveStartupMode({}, result));
    QVERIFY(result.mode == InterfaceMode::Modern);
    QVERIFY(!result.recoveredFromFailedStartup);
}

void TestInterfaceMode::testStaleGuardClearedInClassic()
{
    config()->set(Config::GUI_InterfaceStartupPending, true);
    reloadConfig();

    ModernUI::StartupResult result;
    QVERIFY(ModernUI::resolveStartupMode({}, result));
    QVERIFY(result.mode == InterfaceMode::Classic);
    QVERIFY(!result.recoveredFromFailedStartup);
    QVERIFY(!config()->get(Config::GUI_InterfaceStartupPending).toBool());
}

// "modern-quick", stored by earlier builds that had a separate Qt Quick mode, is read as Modern. Builds without
// the Modern UI (KPXC_FEATURE_MODERNUI off) accept neither and fall back to Classic.
void TestInterfaceMode::testLegacyModernQuickValue()
{
    ModernUI::StartupResult result;
    if (!ModernUI::isModernAvailable()) {
        QVERIFY(!ModernUI::fromString("modern").has_value());
        QVERIFY(!ModernUI::fromString("modern-quick").has_value());
        config()->set(Config::GUI_InterfaceMode, "modern");
        QVERIFY(ModernUI::configuredMode() == InterfaceMode::Classic);
        QString error;
        QVERIFY(!ModernUI::resolveStartupMode("modern", result, &error));
        QVERIFY(!error.isEmpty());
        return;
    }

    QVERIFY(ModernUI::fromString(" Modern-Quick ") == InterfaceMode::Modern);
    config()->set(Config::GUI_InterfaceMode, "modern-quick");
    reloadConfig();
    QVERIFY(ModernUI::configuredMode() == InterfaceMode::Modern);
    QVERIFY(ModernUI::resolveStartupMode({}, result));
    QVERIFY(result.mode == InterfaceMode::Modern);
    // Saving the preference again writes the current value
    ModernUI::setConfiguredMode(ModernUI::configuredMode());
    QCOMPARE(config()->get(Config::GUI_InterfaceMode).toString(), QString("modern"));
}
