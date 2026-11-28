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

#include "QuickContextMenu.h"

#include <QAction>
#include <QHash>
#include <QMenu>
#include <QTimer>

namespace ModernUI
{
    namespace
    {
        // Icons of the Modern icon set for the actions that have one; the rest show text only
        QString iconFor(const QAction* action)
        {
            static const QHash<QString, QString> icons = {
                {QStringLiteral("actionEntryCopyUsername"), QStringLiteral("user")},
                {QStringLiteral("actionEntryCopyPassword"), QStringLiteral("key")},
                {QStringLiteral("actionEntryCopyURL"), QStringLiteral("globe")},
                {QStringLiteral("menuEntryCopyAttribute"), QStringLiteral("copy")},
                {QStringLiteral("menuEntryTotp"), QStringLiteral("clock")},
                {QStringLiteral("menuTags"), QStringLiteral("tag")},
                {QStringLiteral("actionEntryAutoType"), QStringLiteral("keyboard")},
                {QStringLiteral("actionEntryImportPasskey"), QStringLiteral("key")},
                {QStringLiteral("actionEntryEdit"), QStringLiteral("pencil")},
                {QStringLiteral("actionEntryExpire"), QStringLiteral("calendar")},
                {QStringLiteral("actionEntryClone"), QStringLiteral("layers")},
                {QStringLiteral("actionEntryDelete"), QStringLiteral("trash")},
                {QStringLiteral("actionEntryNew"), QStringLiteral("plus")},
                {QStringLiteral("actionEntryOpenUrl"), QStringLiteral("external")},
                {QStringLiteral("actionEntryDownloadIcon"), QStringLiteral("image")},
                {QStringLiteral("actionEntryRestore"), QStringLiteral("reset")},
                {QStringLiteral("actionGroupNew"), QStringLiteral("folder-plus")},
                {QStringLiteral("actionGroupEdit"), QStringLiteral("pencil")},
                {QStringLiteral("actionGroupClone"), QStringLiteral("layers")},
                {QStringLiteral("actionGroupDelete"), QStringLiteral("trash")},
                {QStringLiteral("actionGroupEmptyRecycleBin"), QStringLiteral("trash")},
                {QStringLiteral("actionGroupDownloadFavicons"), QStringLiteral("image")},
                {QStringLiteral("actionGroupSortAsc"), QStringLiteral("sort")},
                {QStringLiteral("actionGroupSortDesc"), QStringLiteral("sort")},
            };
            const auto name =
                action->menu() && action->objectName().isEmpty() ? action->menu()->objectName() : action->objectName();
            return icons.value(name);
        }

        QString plainText(QString text)
        {
            // Mnemonics: "&&" is a literal ampersand
            text.replace(QStringLiteral("&&"), QStringLiteral("\x01"));
            text.remove(QLatin1Char('&'));
            text.replace(QLatin1Char('\x01'), QLatin1Char('&'));
            return text;
        }
    } // namespace

    QuickContextMenu::QuickContextMenu(QObject* parent)
        : QObject(parent)
    {
    }

    QVariantList QuickContextMenu::open(QMenu* menu)
    {
        close();
        m_actions.clear();
        if (!menu) {
            return {};
        }
        m_menu = menu;
        return describe(menu);
    }

    QVariantList QuickContextMenu::describe(QMenu* menu)
    {
        emit menu->aboutToShow();
        m_shown.append(menu);

        QVariantList items;
        for (auto action : menu->actions()) {
            if (!action->isVisible()) {
                continue;
            }
            if (action->isSeparator()) {
                // Collapsed like QMenu::setSeparatorsCollapsible(true): no leading or repeated separators
                if (!items.isEmpty() && !items.last().toMap().value(QStringLiteral("separator")).toBool()) {
                    items.append(QVariantMap{{QStringLiteral("separator"), true}});
                }
                continue;
            }
            QVariantMap item;
            item.insert(QStringLiteral("separator"), false);
            item.insert(QStringLiteral("text"), plainText(action->text()));
            item.insert(QStringLiteral("shortcut"), action->shortcut().toString(QKeySequence::NativeText));
            // Tag items (MainWindow::updateSetTagsMenu) get the tag icon
            const bool tagItem = menu->objectName() == QLatin1String("menuTags") && !action->menu();
            item.insert(QStringLiteral("icon"), tagItem ? QStringLiteral("tag") : iconFor(action));
            item.insert(QStringLiteral("enabled"), action->isEnabled());
            item.insert(QStringLiteral("checkable"), action->isCheckable());
            item.insert(QStringLiteral("checked"), action->isChecked());
            if (auto submenu = action->menu()) {
                const auto subitems = describe(submenu);
                if (subitems.isEmpty()) {
                    continue;
                }
                item.insert(QStringLiteral("items"), subitems);
            }
            item.insert(QStringLiteral("id"), m_actions.size());
            m_actions.append(action);
            items.append(item);
        }
        while (!items.isEmpty() && items.last().toMap().value(QStringLiteral("separator")).toBool()) {
            items.removeLast();
        }
        return items;
    }

    void QuickContextMenu::trigger(int id)
    {
        if (id < 0 || id >= m_actions.size()) {
            return;
        }
        QPointer<QAction> action = m_actions.at(id);
        close();
        // After the Qt Quick menu is gone, so that confirmations open over the window, not over the menu
        QTimer::singleShot(0, this, [action] {
            if (action && action->isEnabled()) {
                action->trigger();
            }
        });
    }

    void QuickContextMenu::close()
    {
        // Submenus first, the menu itself last (MainWindow releases its focus lock on it)
        for (int i = m_shown.size() - 1; i >= 0; --i) {
            if (auto menu = m_shown.at(i).data()) {
                emit menu->aboutToHide();
            }
        }
        m_shown.clear();
        m_menu.clear();
        // m_actions stays: the Qt Quick menu may report "closed" before the item that was picked, so the
        // ids must outlive it. They are replaced when the next menu opens.
    }

    bool QuickContextMenu::isOpen() const
    {
        return !m_menu.isNull();
    }

    QMenu* QuickContextMenu::entryMenu(QObject* mainWindow, bool entrySelected)
    {
        if (!mainWindow) {
            return nullptr;
        }
        // MainWindow's two unnamed entry menus: the full one and the one holding only "New Entry"
        for (auto menu : mainWindow->findChildren<QMenu*>(QString(), Qt::FindDirectChildrenOnly)) {
            if (!menu->objectName().isEmpty()) {
                continue;
            }
            bool hasEdit = false;
            bool hasNew = false;
            for (auto action : menu->actions()) {
                hasEdit |= action->objectName() == QLatin1String("actionEntryEdit");
                hasNew |= action->objectName() == QLatin1String("actionEntryNew");
            }
            if (entrySelected && hasEdit) {
                return menu;
            }
            if (!entrySelected && hasNew && !hasEdit && menu->actions().size() == 1) {
                return menu;
            }
        }
        return nullptr;
    }

    QMenu* QuickContextMenu::groupMenu(QObject* mainWindow)
    {
        return mainWindow ? mainWindow->findChild<QMenu*>(QStringLiteral("menuGroups")) : nullptr;
    }
} // namespace ModernUI
