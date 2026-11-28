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

#include "InterfaceMode.h"

#include <QObject>

#include "config-keepassx.h"
#include "core/Config.h"

namespace ModernUI
{
    namespace
    {
        InterfaceMode s_currentMode = InterfaceMode::Classic;

        const QString ClassicValue = QStringLiteral("classic");
        const QString ModernValue = QStringLiteral("modern");
        // Value stored by earlier builds that had a separate Qt Quick mode; read as "modern"
        const QString LegacyModernQuickValue = QStringLiteral("modern-quick");

        void setStartupPending(bool pending)
        {
            if (pending) {
                config()->set(Config::GUI_InterfaceStartupPending, true);
            } else if (config()->get(Config::GUI_InterfaceStartupPending).toBool()) {
                config()->remove(Config::GUI_InterfaceStartupPending);
            }
            // Must reach disk now: the guard is only useful if it survives a crash.
            config()->sync();
        }
    } // namespace

    bool isModern(InterfaceMode mode)
    {
        return mode == InterfaceMode::Modern;
    }

    bool isModernAvailable()
    {
#ifdef KPXC_FEATURE_MODERNUI
        return true;
#else
        return false;
#endif
    }

    QString toString(InterfaceMode mode)
    {
        switch (mode) {
        case InterfaceMode::Modern:
            return ModernValue;
        case InterfaceMode::Classic:
            break;
        }
        return ClassicValue;
    }

    std::optional<InterfaceMode> fromString(const QString& value)
    {
        const auto normalized = value.trimmed().toLower();
        if (normalized == ClassicValue) {
            return InterfaceMode::Classic;
        }
        // Not valid in builds without the Modern UI (a stored value then falls back to Classic)
        if ((normalized == ModernValue || normalized == LegacyModernQuickValue) && isModernAvailable()) {
            return InterfaceMode::Modern;
        }
        return std::nullopt;
    }

    InterfaceMode configuredMode()
    {
        // Unknown or corrupted values always fall back to Classic.
        return fromString(config()->get(Config::GUI_InterfaceMode).toString()).value_or(InterfaceMode::Classic);
    }

    void setConfiguredMode(InterfaceMode mode)
    {
        config()->set(Config::GUI_InterfaceMode, toString(mode));
        config()->sync();
    }

    InterfaceMode currentMode()
    {
        return s_currentMode;
    }

    bool resolveStartupMode(const QString& overrideValue, StartupResult& result, QString* error)
    {
        result = {};
        s_currentMode = InterfaceMode::Classic;

        // 1. Command-line override: applies to this process only and is never persisted.
        if (!overrideValue.isEmpty()) {
            const auto mode = fromString(overrideValue);
            if (!mode) {
                if (error) {
                    *error = isModernAvailable()
                                 ? QObject::tr("Invalid value for --ui: \"%1\". Valid values are \"%2\" and \"%3\".")
                                       .arg(overrideValue, ClassicValue, ModernValue)
                                 : QObject::tr("Invalid value for --ui: \"%1\". This build only includes \"%2\".")
                                       .arg(overrideValue, ClassicValue);
                }
                return false;
            }
            result.mode = *mode;
            result.overridden = true;
            s_currentMode = *mode;
            return true;
        }

        const bool pending = config()->get(Config::GUI_InterfaceStartupPending).toBool();

        if (const auto configured = configuredMode(); isModern(configured)) {
            if (pending) {
                // 3. The previous Modern startup never completed: recover to Classic.
                result.recoveredFromFailedStartup = true;
                if (!config()->isManaged(Config::GUI_InterfaceMode)) {
                    setConfiguredMode(InterfaceMode::Classic);
                }
                setStartupPending(false);
                return true;
            }

            // 2. Persisted Modern preference; arm the crash guard until startup completes.
            setStartupPending(true);
            result.mode = configured;
            s_currentMode = configured;
            return true;
        }

        // 2. Persisted Classic preference (default). Clear any stale guard.
        if (pending) {
            setStartupPending(false);
        }
        return true;
    }

    void markStartupComplete()
    {
        setStartupPending(false);
    }
} // namespace ModernUI
