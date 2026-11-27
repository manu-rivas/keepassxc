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

#ifndef KEEPASSXC_MODERNUI_INTERFACEMODE_H
#define KEEPASSXC_MODERNUI_INTERFACEMODE_H

#include <QString>

#include <optional>

/**
 * Interface mode selection (Classic or Modern UI).
 *
 * Decides, once per process and before the main window is created, whether
 * the Classic or the Modern presentation layer is used. Selection is purely
 * presentational: it never touches databases, keys or security settings.
 *
 * Resolution order at startup:
 *   1. --ui=classic|modern command-line override (this process only, never persisted)
 *   2. Persisted preference (Config::GUI_InterfaceMode, default "classic")
 *   3. Crash guard: if the previous Modern startup never completed, fall back to
 *      Classic and persist "classic" so the user is not stuck in a failing UI.
 */
namespace ModernUI
{
    enum class InterfaceMode
    {
        Classic,
        Modern,
        // Modern UI rendered with Qt Quick (experimental; only when built with KPXC_FEATURE_MODERNUI_QUICK)
        ModernQuick
    };

    // Modern and ModernQuick share the Modern chrome, theme and database view hook.
    bool isModern(InterfaceMode mode);
    // True when this build includes the Qt Quick renderer.
    bool isQuickAvailable();

    QString toString(InterfaceMode mode);
    std::optional<InterfaceMode> fromString(const QString& value);

    struct StartupResult
    {
        InterfaceMode mode = InterfaceMode::Classic;
        // The persisted preference was Modern but the previous Modern startup did not complete.
        bool recoveredFromFailedStartup = false;
        // A command-line override was used for this process.
        bool overridden = false;
    };

    /**
     * Resolve the interface mode for this process. Must be called once, after the
     * configuration is loaded and before the main window is constructed.
     *
     * @param overrideValue value of --ui (empty if not given)
     * @param result resolved mode and diagnostics
     * @param error set when overrideValue is not a valid mode
     * @return false if overrideValue is invalid, true otherwise
     */
    bool resolveStartupMode(const QString& overrideValue, StartupResult& result, QString* error = nullptr);

    /**
     * Call once the main window has been constructed and shown (or hidden to tray).
     * Clears the crash guard set by resolveStartupMode().
     */
    void markStartupComplete();

    // Interface mode in effect for this process (Classic until resolveStartupMode() runs).
    InterfaceMode currentMode();

    // Persisted preference, applied on next start.
    InterfaceMode configuredMode();
    void setConfiguredMode(InterfaceMode mode);
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_INTERFACEMODE_H
