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

#include "InterfaceModeComboBox.h"

#include "core/Config.h"
#include "gui-modernui/InterfaceMode.h"

namespace ModernUI
{
    InterfaceModeComboBox::InterfaceModeComboBox(QWidget* parent)
        : QComboBox(parent)
    {
        setObjectName(QStringLiteral("interfaceModeComboBox"));
        setFocusPolicy(Qt::StrongFocus);
        setSizeAdjustPolicy(QComboBox::AdjustToContents);
        setAccessibleName(tr("Interface style selection"));

        addItem(tr("Classic"), toString(InterfaceMode::Classic));
        addItem(tr("Modern (preview)"), toString(InterfaceMode::Modern));
        if (isQuickAvailable()) {
            addItem(tr("Modern, Qt Quick (experimental)"), toString(InterfaceMode::ModernQuick));
        }
    }

    void InterfaceModeComboBox::loadSettings()
    {
        const int index = findData(toString(configuredMode()));
        setCurrentIndex(index >= 0 ? index : 0);
        setEnabled(!config()->isManaged(Config::GUI_InterfaceMode));
    }

    bool InterfaceModeComboBox::saveSettings()
    {
        if (config()->isManaged(Config::GUI_InterfaceMode)) {
            return false;
        }

        const auto selected = fromString(currentData().toString()).value_or(InterfaceMode::Classic);
        if (selected == configuredMode()) {
            return false;
        }

        setConfiguredMode(selected);
        return true;
    }
} // namespace ModernUI
