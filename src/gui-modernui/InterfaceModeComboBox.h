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

#ifndef KEEPASSXC_MODERNUI_INTERFACEMODECOMBOBOX_H
#define KEEPASSXC_MODERNUI_INTERFACEMODECOMBOBOX_H

#include <QComboBox>

namespace ModernUI
{
    /**
     * Classic / Modern interface selector shown in Application Settings > General > User Interface.
     * Reads and writes Config::GUI_InterfaceMode only; the change takes effect after a restart.
     */
    class InterfaceModeComboBox : public QComboBox
    {
        Q_OBJECT

    public:
        explicit InterfaceModeComboBox(QWidget* parent = nullptr);

        // Populate from the persisted preference. Disabled if the setting is admin-managed.
        void loadSettings();
        // Persist the selection. Returns true if the stored preference changed (restart required).
        bool saveSettings();
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_INTERFACEMODECOMBOBOX_H
