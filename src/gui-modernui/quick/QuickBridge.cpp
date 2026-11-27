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

#include "QuickBridge.h"

#include <QAction>
#include <QItemSelectionModel>

#include "QuickEntryModel.h"
#include "core/Clock.h"
#include "core/Config.h"
#include "core/Entry.h"
#include "core/EntryAttachments.h"
#include "core/Group.h"
#include "core/Totp.h"
#include "gui-modernui/views/AppearanceDialog.h"
#include "gui/Clipboard.h"
#include "gui/DatabaseWidget.h"
#include "gui/MainWindow.h"
#include "gui/entry/EntryView.h"
#include "gui/group/GroupModel.h"
#include "gui/group/GroupView.h"
#include "gui/tag/TagView.h"

namespace ModernUI
{
    QuickBridge::QuickBridge(DatabaseWidget* dbWidget,
                             GroupView* groupView,
                             TagView* tagView,
                             EntryView* entryView,
                             QObject* parent)
        : QObject(parent)
        , m_dbWidget(dbWidget)
        , m_groupView(groupView)
        , m_tagView(tagView)
        , m_entryView(entryView)
        , m_entryModel(new QuickEntryModel(entryView, this))
    {
        connect(
            entryView->selectionModel(), &QItemSelectionModel::currentChanged, this, [this] { emitCurrentChanged(); });
        // Rows can be replaced without a current-index change (group switch, search, sort)
        connect(m_entryModel, &QAbstractItemModel::modelReset, this, &QuickBridge::emitCurrentChanged);
        connect(m_entryModel, &QAbstractItemModel::layoutChanged, this, &QuickBridge::emitCurrentChanged);
        connect(m_entryModel, &QAbstractItemModel::dataChanged, this, &QuickBridge::emitCurrentChanged);

        for (auto signal : {&DatabaseWidget::databaseModified,
                            &DatabaseWidget::databaseUnlocked,
                            &DatabaseWidget::databaseNonDataChanged,
                            &DatabaseWidget::groupChanged,
                            &DatabaseWidget::listModeActivated,
                            &DatabaseWidget::searchModeActivated}) {
            connect(dbWidget, signal, this, [this] {
                emit databaseChanged();
                emit listChanged();
                emitCurrentChanged();
            });
        }
        connect(dbWidget, &DatabaseWidget::databaseReplaced, this, [this] {
            emit databaseChanged();
            emit listChanged();
            emitCurrentChanged();
        });
        connect(clipboard(), &Clipboard::updateCountdown, this, &QuickBridge::clipboardCountdown);
    }

    QAbstractItemModel* QuickBridge::entryModel() const
    {
        return m_entryModel;
    }

    QAbstractItemModel* QuickBridge::groupModel() const
    {
        return m_groupView ? m_groupView->model() : nullptr;
    }

    QItemSelectionModel* QuickBridge::groupSelectionModel() const
    {
        return m_groupView ? m_groupView->selectionModel() : nullptr;
    }

    QAbstractItemModel* QuickBridge::tagModel() const
    {
        return m_tagView ? m_tagView->model() : nullptr;
    }

    DatabaseWidget* QuickBridge::databaseWidget() const
    {
        return m_dbWidget;
    }

    QString QuickBridge::databaseName() const
    {
        return m_dbWidget ? m_dbWidget->displayName() : QString();
    }

    bool QuickBridge::searchActive() const
    {
        return m_dbWidget && m_dbWidget->isSearchActive();
    }

    bool QuickBridge::allEntriesActive() const
    {
        return m_dbWidget && m_dbWidget->isSearchActive() && m_dbWidget->getCurrentSearch() == QLatin1String("*");
    }

    QString QuickBridge::groupIcon(const QModelIndex& index) const
    {
        auto model = qobject_cast<GroupModel*>(groupModel());
        auto group = model ? model->groupFromIndex(index) : nullptr;
        return group ? QStringLiteral("group/%1").arg(group->uuidToHex()) : QString();
    }

    void QuickBridge::clearClipboard()
    {
        clipboard()->clearCopiedText();
    }

    QString QuickBridge::listTitle() const
    {
        if (!m_dbWidget) {
            return {};
        }
        if (m_dbWidget->isSearchActive()) {
            return m_dbWidget->getCurrentSearch() == QLatin1String("*") ? tr("All Entries") : tr("Search Results");
        }
        auto group = m_dbWidget->currentGroup();
        return group ? group->name() : QString();
    }

    Entry* QuickBridge::currentEntry() const
    {
        return m_entryView ? m_entryView->currentEntry() : nullptr;
    }

    int QuickBridge::currentRow() const
    {
        return m_entryModel->rowOf(currentEntry());
    }

    bool QuickBridge::hasEntry() const
    {
        return currentEntry() != nullptr;
    }

    QString QuickBridge::entryTitle() const
    {
        auto entry = currentEntry();
        return entry ? entry->resolveMultiplePlaceholders(entry->title()) : QString();
    }

    QString QuickBridge::entryAvatar() const
    {
        const int row = currentRow();
        return row >= 0 ? m_entryModel->index(row, 0).data(QuickEntryModel::AvatarRole).toString() : QString();
    }

    QString QuickBridge::entryGroup() const
    {
        auto entry = currentEntry();
        return entry && entry->group() ? entry->group()->name() : QString();
    }

    QString QuickBridge::entryUsername() const
    {
        auto entry = currentEntry();
        return entry ? entry->resolveMultiplePlaceholders(entry->username()) : QString();
    }

    QString QuickBridge::entryUrl() const
    {
        auto entry = currentEntry();
        return entry ? entry->resolveMultiplePlaceholders(entry->url()) : QString();
    }

    QString QuickBridge::entryNotes() const
    {
        // Same rule as the preview panels: "Hide notes in the entry preview panel" keeps them out of the view
        auto entry = currentEntry();
        if (!entry || config()->get(Config::Security_HideNotes).toBool()) {
            return {};
        }
        return entry->resolveMultiplePlaceholders(entry->notes());
    }

    QStringList QuickBridge::entryTags() const
    {
        auto entry = currentEntry();
        return entry ? entry->tagList() : QStringList();
    }

    QString QuickBridge::entryExpiry() const
    {
        auto entry = currentEntry();
        if (!entry || !entry->timeInfo().expires()) {
            return {};
        }
        return Clock::toString(entry->timeInfo().expiryTime().toLocalTime());
    }

    bool QuickBridge::entryExpired() const
    {
        auto entry = currentEntry();
        return entry && entry->isExpired();
    }

    QString QuickBridge::entryModified() const
    {
        auto entry = currentEntry();
        return entry ? Clock::toString(entry->timeInfo().lastModificationTime().toLocalTime()) : QString();
    }

    int QuickBridge::entryAttachmentCount() const
    {
        auto entry = currentEntry();
        return entry ? entry->attachments()->keys().size() : 0;
    }

    bool QuickBridge::entryHasPassword() const
    {
        auto entry = currentEntry();
        return entry && !entry->password().isEmpty();
    }

    bool QuickBridge::entryHasTotp() const
    {
        auto entry = currentEntry();
        return entry && entry->hasTotp();
    }

    int QuickBridge::totpPeriod() const
    {
        auto entry = currentEntry();
        if (entry && entry->hasTotp()) {
            if (const auto settings = entry->totpSettings()) {
                return settings->step;
            }
        }
        return Totp::DEFAULT_STEP;
    }

    bool QuickBridge::passwordRevealAllowed() const
    {
        return !config()->get(Config::Security_HidePasswordPreviewPanel).toBool();
    }

    bool QuickBridge::totpVisible() const
    {
        return !config()->get(Config::Security_HideTotpPreviewPanel).toBool();
    }

    QString QuickBridge::secretValue(Secret secret) const
    {
        auto entry = currentEntry();
        if (!entry) {
            return {};
        }
        switch (secret) {
        case Secret::Password:
            return entry->resolveMultiplePlaceholders(entry->password());
        case Secret::Totp: {
            if (!entry->hasTotp()) {
                return {};
            }
            bool valid = false;
            const auto code = entry->totp(&valid);
            return valid ? code : QString();
        }
        }
        return {};
    }

    bool QuickBridge::selectRow(int row)
    {
        if (!m_entryView) {
            return false;
        }
        if (row < 0) {
            return currentEntry() != nullptr;
        }
        auto entry = m_entryModel->entryAt(row);
        if (!entry) {
            return false;
        }
        if (m_entryView->currentEntry() != entry) {
            m_entryView->setCurrentEntry(entry);
        }
        return true;
    }

    void QuickBridge::selectEntry(int row)
    {
        selectRow(row);
    }

    void QuickBridge::editEntry(int row)
    {
        if (m_dbWidget && selectRow(row)) {
            m_dbWidget->switchToEntryEdit();
        }
    }

    void QuickBridge::copyUsername(int row)
    {
        if (m_dbWidget && selectRow(row)) {
            m_dbWidget->copyUsername();
        }
    }

    void QuickBridge::copyPassword(int row)
    {
        if (m_dbWidget && selectRow(row)) {
            m_dbWidget->copyPassword();
        }
    }

    void QuickBridge::copyUrl()
    {
        if (m_dbWidget && currentEntry()) {
            m_dbWidget->copyURL();
        }
    }

    void QuickBridge::copyTotp()
    {
        if (m_dbWidget && currentEntry()) {
            m_dbWidget->copyTotp();
        }
    }

    void QuickBridge::openUrl()
    {
        if (m_dbWidget && currentEntry()) {
            m_dbWidget->openUrl();
        }
    }

    void QuickBridge::triggerAction(const char* objectName)
    {
        // Same path as the menu and toolbar: enabled state and shortcuts stay upstream's
        auto mainWindow = getMainWindow();
        auto action = mainWindow ? mainWindow->findChild<QAction*>(QLatin1String(objectName)) : nullptr;
        if (action && action->isEnabled()) {
            action->trigger();
        }
    }

    void QuickBridge::newEntry()
    {
        triggerAction("actionEntryNew");
    }

    void QuickBridge::newGroup()
    {
        if (m_dbWidget) {
            m_dbWidget->createGroup();
        }
    }

    void QuickBridge::lock()
    {
        if (m_dbWidget) {
            m_dbWidget->lock();
        }
    }

    void QuickBridge::showAllEntries()
    {
        if (m_dbWidget) {
            // Same request as the "All Entries" saved search (routed through the existing SearchWidget)
            emit m_dbWidget->requestSearch(QStringLiteral("*"));
        }
    }

    void QuickBridge::clearSearch()
    {
        if (m_dbWidget) {
            m_dbWidget->endSearch();
        }
    }

    bool QuickBridge::isRedundantTag(int row) const
    {
        auto model = tagModel();
        if (!model || row < 0 || row >= model->rowCount()) {
            return true;
        }
        const auto query = model->index(row, 0).data(Qt::UserRole).toString();
        return query.isEmpty() || query == QLatin1String("*");
    }

    void QuickBridge::activateTag(int row)
    {
        auto model = tagModel();
        if (!m_tagView || !model || row < 0 || row >= model->rowCount()) {
            return;
        }
        // Select the row in the existing TagView and let DatabaseWidget::filterByTag() run the search
        const auto index = model->index(row, 0);
        m_tagView->selectionModel()->select(index, QItemSelectionModel::ClearAndSelect);
        m_tagView->setCurrentIndex(index);
        emit m_tagView->clicked(index);
    }

    void QuickBridge::openReports()
    {
        if (m_dbWidget) {
            m_dbWidget->switchToDatabaseReports();
        }
    }

    void QuickBridge::openDatabaseSettings()
    {
        if (m_dbWidget) {
            m_dbWidget->switchToDatabaseSettings();
        }
    }

    void QuickBridge::openAppearance()
    {
        if (m_dbWidget) {
            AppearanceDialog::open(m_dbWidget);
        }
    }

    void QuickBridge::openSettings()
    {
        auto mainWindow = getMainWindow();
        auto action = mainWindow ? mainWindow->findChild<QAction*>(QStringLiteral("actionSettings")) : nullptr;
        if (action && !action->isChecked()) {
            action->trigger();
        }
    }

    void QuickBridge::emitCurrentChanged()
    {
        emit currentChanged();
    }
} // namespace ModernUI
