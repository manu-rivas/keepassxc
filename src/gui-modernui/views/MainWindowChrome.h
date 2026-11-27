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

#ifndef KEEPASSXC_MODERNUI_MAINWINDOWCHROME_H
#define KEEPASSXC_MODERNUI_MAINWINDOWCHROME_H

class QTabWidget;
class QToolBar;

namespace ModernUI
{
    /**
     * Modern presentation of the existing MainWindow toolbar and database tab bar.
     *
     * The toolbar keeps its QActions and the existing SearchWidget (search
     * clearing timers, Cmd+F, search options are unchanged). Secondary actions
     * are only removed from the toolbar; they stay in the menus with their
     * keyboard shortcuts. Safe to call repeatedly (MainWindow re-applies its
     * toolbar settings when preferences change).
     */
    namespace MainWindowChrome
    {
        void apply(QToolBar* toolBar, QTabWidget* tabWidget);
    } // namespace MainWindowChrome
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_MAINWINDOWCHROME_H
