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

#include "QuickDisplayText.h"
#include "QuickSession.h"

#include "QuickPasswordGenerator.h"
#include "core/EntryPlaceholders.h"
#include "core/Tools.h"

#include <QAction>
#include <QColorDialog>
#include <QCoreApplication>
#include <QCursor>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeData>
#include <QRegularExpression>
#include <QScopedPointer>
#include <QSortFilterProxyModel>
#include <QTimer>

#include "QuickEntryEditor.h"
#include "QuickEntryModel.h"
#include "QuickThemeEditor.h"
#include "QuickTopBar.h"
#include "core/Clock.h"
#include "core/Config.h"
#include "core/Entry.h"
#include "core/EntryAttachments.h"
#include "core/Group.h"
#include "core/Metadata.h"
#include "core/Totp.h"
#include "gui-modernui/quick/QuickMessageBox.h"
#include "gui/Clipboard.h"
#include "gui/DatabaseWidget.h"
#include "gui/MainWindow.h"
#include "gui/MessageBox.h"
#include "gui/entry/EntryModel.h"
#include "gui/entry/EntryView.h"
#include "gui/group/GroupModel.h"
#include "gui/group/GroupView.h"
#include "gui/tag/TagModel.h"
#include "gui/tag/TagView.h"

namespace ModernUI
{
    QuickBridge::QuickBridge(DatabaseWidget* dbWidget,
                             GroupView* groupView,
                             TagView* tagView,
                             EntryView* entryView,
                             int imageKey,
                             QObject* parent)
        : QObject(parent)
        , m_dbWidget(dbWidget)
        , m_groupView(groupView)
        , m_tagView(tagView)
        , m_entryView(entryView)
        , m_entryModel(new QuickEntryModel(entryView, imageKey, this))
        , m_groupList(
              new QuickGroupListModel(qobject_cast<GroupModel*>(groupView->model()), groupView->selectionModel(), this))
        , m_generator(new QuickPasswordGenerator(this))
        , m_imageKey(imageKey)
        , m_contextMenu(new QuickContextMenu(this))
    {
        connect(
            entryView->selectionModel(), &QItemSelectionModel::currentChanged, this, [this] { emitCurrentChanged(); });
        // Rows can be replaced without a current-index change (group switch, search, sort)
        connect(m_entryModel, &QAbstractItemModel::modelReset, this, &QuickBridge::emitCurrentChanged);
        connect(m_entryModel, &QAbstractItemModel::layoutChanged, this, &QuickBridge::emitCurrentChanged);
        connect(m_entryModel, &QAbstractItemModel::dataChanged, this, &QuickBridge::emitCurrentChanged);
        connect(entryView->header(), &QHeaderView::sortIndicatorChanged, this, &QuickBridge::sortChanged);

        // A selected group lists the entries of its subgroups too. The standard view only ever shows a
        // group's own entries, and shows them again whenever it reloads the list, so the wider list is put
        // back after each of those reloads (queued: never from inside the model's own reset).
        auto relist = [this] {
            if (m_listingSubgroups || m_subgroupsPending) {
                return;
            }
            m_subgroupsPending = true;
            QTimer::singleShot(0, this, [this] {
                m_subgroupsPending = false;
                listSubgroups();
            });
        };
        connect(m_entryModel, &QAbstractItemModel::modelAboutToBeReset, this, [this] {
            if (!m_listingSubgroups && !m_resetSeen) {
                // The selection the standard view is about to drop
                m_currentBeforeReset = currentEntry();
                m_resetSeen = true;
            }
        });
        connect(m_entryModel, &QAbstractItemModel::modelReset, this, relist);
        connect(this, &QuickBridge::databaseChanged, this, relist);
        connect(this, &QuickBridge::sortChanged, this, relist);
        connect(QuickChrome::shared(), &QuickChrome::includeSubgroupsChanged, this, relist);
        // Not while an entry is being edited (the list is left alone under the editor): right after
        connect(this, &QuickBridge::editorChanged, this, relist);

        for (auto signal : {&DatabaseWidget::databaseModified,
                            &DatabaseWidget::databaseUnlocked,
                            &DatabaseWidget::databaseNonDataChanged,
                            &DatabaseWidget::groupChanged,
                            &DatabaseWidget::listModeActivated,
                            &DatabaseWidget::searchModeActivated}) {
            connect(dbWidget, signal, this, [this] {
                watchRecycleBin();
                emit databaseChanged();
                emit listChanged();
                emitCurrentChanged();
            });
        }
        // The Classic unlock opens on a search for expiring entries (when that setting is on). Here the
        // database opens on all entries, with a notice that leads to that search.
        connect(dbWidget, &DatabaseWidget::databaseUnlocked, this, [this] {
            QTimer::singleShot(0, this, &QuickBridge::expiringAfterUnlock);
        });
        connect(dbWidget, &DatabaseWidget::databaseLocked, this, [this] {
            dismissExpiring();
            dismissRecycled();
        });
        m_recycledTimer = new QTimer(this);
        m_recycledTimer->setSingleShot(true);
        m_recycledTimer->setInterval(8000);
        connect(m_recycledTimer, &QTimer::timeout, this, &QuickBridge::dismissRecycled);
        watchRecycleBin();
        // A lock request closes pages and menus right away. The editors stay until the database really
        // locks, since the user may still cancel the lock from a Classic prompt. The Classic
        // DatabaseWidget::lock() does not know the Qt Quick editors and would drop their unsaved changes
        // without a question, so the question is asked here, while the database is still open.
        connect(dbWidget, &DatabaseWidget::databaseLockRequested, this, [this] {
            closePage();
            m_contextMenu->close();
            emit contextMenuDismissed();
            keepUnsavedEdits(tr("The database is about to be locked."));
        });
        // Same before a reload from disk, which replaces the database under the editor
        connect(dbWidget, &DatabaseWidget::reloadBegin, this, [this] {
            if (!m_dbWidget || m_dbWidget->isLocked()) {
                return;
            }
            keepUnsavedEdits(tr("The database file changed and is about to be reloaded."));
        });
        // Editing ends without saving when the database locks or is replaced (no secrets left in inputs)
        connect(dbWidget, &DatabaseWidget::databaseLocked, this, [this] {
            closeEditor(nullptr);
            closeGroupEditor(nullptr);
        });
        // Picking another entry or group while editing asks before discarding changes
        connect(entryView->selectionModel(), &QItemSelectionModel::currentChanged, this, [this] {
            QTimer::singleShot(0, this, &QuickBridge::onSelectionWhileEditing);
        });
        if (groupView && groupView->selectionModel()) {
            connect(groupView->selectionModel(), &QItemSelectionModel::currentChanged, this, [this] {
                QTimer::singleShot(0, this, &QuickBridge::onGroupSelectionWhileEditing);
            });
            // Navigating to a group leaves a full page (reports, settings)
            connect(groupView->selectionModel(), &QItemSelectionModel::currentChanged, this, &QuickBridge::closePage);
        }
        connect(dbWidget, &DatabaseWidget::searchModeActivated, this, &QuickBridge::closePage);
        connect(dbWidget, &DatabaseWidget::databaseReplaced, this, [this] {
            closeEditor(nullptr);
            closeGroupEditor(nullptr);
            closePage();
            m_contextMenu->close();
            emit contextMenuDismissed();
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

    QuickGroupListModel* QuickBridge::groupList() const
    {
        return m_groupList;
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

    int QuickBridge::activeTagRow() const
    {
        auto model = tagModel();
        if (!model || !m_dbWidget || !m_dbWidget->isSearchActive()) {
            return -1;
        }
        const auto search = m_dbWidget->getCurrentSearch();
        for (int row = 0; row < model->rowCount(); ++row) {
            if (model->index(row, 0).data(Qt::UserRole).toString() == search) {
                return row;
            }
        }
        return -1;
    }

    int QuickBridge::expiringCount() const
    {
        return m_expiringCount;
    }

    void QuickBridge::expiringAfterUnlock()
    {
        if (!m_dbWidget || m_dbWidget->isLocked() || !m_dbWidget->isSearchActive()
            || !config()->get(Config::GUI_ShowExpiredEntriesOnDatabaseUnlock).toBool()) {
            return;
        }
        const auto search = m_dbWidget->getCurrentSearch();
        if (!search.startsWith(QLatin1String("is:expired-"))) {
            return;
        }
        m_expiringSearch = search;
        m_expiringCount = m_entryModel->rowCount();
        emit expiringChanged();
        showAllEntries();
    }

    void QuickBridge::showExpiring()
    {
        const auto search = m_expiringSearch;
        dismissExpiring();
        if (m_dbWidget && !m_dbWidget->isLocked() && !search.isEmpty()) {
            closePage();
            emit m_dbWidget->requestSearch(search);
        }
    }

    void QuickBridge::dismissExpiring()
    {
        m_expiringSearch.clear();
        if (m_expiringCount != 0) {
            m_expiringCount = 0;
            emit expiringChanged();
        }
    }

    // Deleting an entry moves it to the recycle bin (when the database has one): for a few seconds it can
    // be put back where it was with one click. Entry::previousParentGroup() remembers that place.
    void QuickBridge::watchRecycleBin()
    {
        auto db = m_dbWidget && !m_dbWidget->isLocked() ? m_dbWidget->database() : QSharedPointer<Database>();
        Group* bin = db && db->metadata()->recycleBinEnabled() ? db->metadata()->recycleBin() : nullptr;
        if (bin == m_recycleBin) {
            m_recycleBinSeen = m_recycleBinSeen || !db.isNull();
            return;
        }
        if (m_recycleBin) {
            disconnect(m_recycleBin, &Group::entryAdded, this, &QuickBridge::entryRecycled);
        }
        const bool justCreated = m_recycleBinSeen && !m_recycleBin && bin;
        m_recycleBin = bin;
        m_recycleBinSeen = !db.isNull();
        if (bin) {
            connect(bin, &Group::entryAdded, this, &QuickBridge::entryRecycled);
            if (justCreated) {
                // The bin is created by the first deletion, with that entry already in it
                for (auto entry : bin->entries()) {
                    entryRecycled(entry);
                }
            }
        }
    }

    void QuickBridge::entryRecycled(Entry* entry)
    {
        if (!entry || !m_recycleBin || !entry->previousParentGroup() || entry->previousParentGroup() == m_recycleBin) {
            return;
        }
        if (!m_recycledTimer->isActive()) {
            m_recycled.clear();
        }
        m_recycled << entry;
        m_recycledTimer->start();
        emit recycledChanged();
    }

    int QuickBridge::recycledCount() const
    {
        int count = 0;
        for (const auto& entry : m_recycled) {
            count += entry && m_recycleBin && entry->group() == m_recycleBin;
        }
        return count;
    }

    void QuickBridge::undoRecycle()
    {
        const auto entries = m_recycled;
        dismissRecycled();
        if (!m_dbWidget || m_dbWidget->isLocked() || !m_recycleBin) {
            return;
        }
        Entry* last = nullptr;
        for (const auto& entry : entries) {
            // Still in the bin, and its former group still exists outside of it
            auto home = entry ? entry->previousParentGroup() : nullptr;
            if (entry && entry->group() == m_recycleBin && home && home != m_recycleBin
                && home->database() == m_recycleBin->database() && !m_recycleBin->findGroupByUuid(home->uuid())) {
                entry->setGroup(home);
                last = entry;
            }
        }
        if (last && m_entryView) {
            m_entryView->setCurrentEntry(last);
        }
    }

    void QuickBridge::dismissRecycled()
    {
        if (m_recycledTimer) {
            m_recycledTimer->stop();
        }
        if (!m_recycled.isEmpty()) {
            m_recycled.clear();
            emit recycledChanged();
        }
    }

    // The group of an index handed in by QML. GroupModel::groupFromIndex() trusts the index blindly (it is
    // a cast of its internal pointer), so only indexes of the group model that still name a row get there.
    Group* QuickBridge::groupAt(const QModelIndex& index) const
    {
        auto model = qobject_cast<GroupModel*>(groupModel());
        if (!model || !index.isValid() || index.model() != model
            || !model->checkIndex(index, QAbstractItemModel::CheckIndexOption::IndexIsValid)) {
            return nullptr;
        }
        return model->groupFromIndex(index);
    }

    QString QuickBridge::groupColor(const QModelIndex& index) const
    {
        return QuickGroupEditor::groupColor(groupAt(index));
    }

    QString QuickBridge::groupIcon(const QModelIndex& index) const
    {
        auto group = groupAt(index);
        if (!group) {
            return {};
        }
        // The icon's state is part of the id, so a changed icon is a new image (Qt Quick caches by id)
        const auto state =
            group->iconUuid().isNull() ? QString::number(group->iconNumber()) : Tools::uuidToHex(group->iconUuid());
        return QStringLiteral("group/%1/%2/%3%4")
            .arg(QString::number(m_imageKey), group->uuidToHex(), state, group->isExpired() ? "x" : "");
    }

    void QuickBridge::clearClipboard()
    {
        clipboard()->clearCopiedText();
    }

    void QuickBridge::showEntryContextMenu(int row, const QPointF& scenePos)
    {
        if (!m_dbWidget || !selectRow(row)) {
            return;
        }
        // Same choice as MainWindow::showEntryContextMenu()
        const bool entrySelected = m_dbWidget->numberOfSelectedEntries() > 0;
        const auto items = m_contextMenu->open(QuickContextMenu::entryMenu(getMainWindow(), entrySelected));
        if (items.isEmpty()) {
            m_contextMenu->close();
            emit m_dbWidget->entryContextMenuRequested(QCursor::pos());
            return;
        }
        emit contextMenuRequested(items, scenePos);
    }

    void QuickBridge::triggerMenuItem(int id)
    {
        m_contextMenu->trigger(id);
    }

    void QuickBridge::contextMenuClosed()
    {
        m_contextMenu->close();
    }

    void QuickBridge::showGroupContextMenu(const QModelIndex& index, const QPointF& scenePos)
    {
        auto selection = groupSelectionModel();
        if (!m_dbWidget || !selection || !groupAt(index)) {
            return;
        }
        selection->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect);
        const auto items = m_contextMenu->open(QuickContextMenu::groupMenu(getMainWindow()));
        if (items.isEmpty()) {
            m_contextMenu->close();
            emit m_dbWidget->groupContextMenuRequested(QCursor::pos());
            return;
        }
        emit contextMenuRequested(items, scenePos);
    }

    bool QuickBridge::isGroupExpanded(const QModelIndex& index) const
    {
        auto group = groupAt(index);
        return group && group->isExpanded();
    }

    void QuickBridge::setGroupExpanded(const QModelIndex& index, bool expanded)
    {
        auto group = groupAt(index);
        if (group && group->isExpanded() != expanded) {
            group->setExpanded(expanded);
        }
    }

    bool QuickBridge::moveEntryToGroup(int row, const QModelIndex& group, bool copy)
    {
        auto groups = groupModel();
        auto entries = m_entryView ? m_entryView->model() : nullptr;
        if (!groups || !entries || row < 0 || row >= entries->rowCount() || !groupAt(group)) {
            return false;
        }
        // Same data and code path as dragging a row of the Classic entry view onto the group tree
        QScopedPointer<QMimeData> data(entries->mimeData({entries->index(row, 0)}));
        const auto action = copy ? Qt::CopyAction : Qt::MoveAction;
        if (!data || !groups->canDropMimeData(data.data(), action, -1, 0, group)) {
            return false;
        }
        // A drop is easy to make by accident, and a move takes the entry out of the list on screen: asked
        // first (a copy leaves everything where it was)
        QPointer<Entry> entry = m_entryModel->entryAt(row);
        QPointer<Group> target = groupAt(group);
        if (!copy && entry && target) {
            if (entry->group() == target) {
                return false;
            }
            const auto db = m_dbWidget ? m_dbWidget->database() : QSharedPointer<Database>();
            const auto answer =
                QuickMessageBox::question(m_dbWidget,
                                          tr("Move entry?"),
                                          tr("Move \"%1\" to the group \"%2\"?").arg(entry->title(), target->name()),
                                          MessageBox::Move | MessageBox::Cancel,
                                          MessageBox::Move);
            // The question waits in a nested event loop: the database may have locked or been replaced
            if (answer != MessageBox::Move || !m_dbWidget || m_dbWidget->isLocked() || m_dbWidget->database() != db
                || !entry || !target || !groupAt(group) || m_entryModel->entryAt(row) != entry) {
                return false;
            }
        }
        return groups->dropMimeData(data.data(), action, -1, 0, group);
    }

    int QuickBridge::findRow(const QString& prefix, int from) const
    {
        const int count = m_entryModel->rowCount();
        if (prefix.isEmpty() || count == 0) {
            return -1;
        }
        for (int i = 0; i < count; ++i) {
            const int row = (qBound(0, from, count - 1) + i) % count;
            const auto title = m_entryModel->index(row, 0).data(QuickEntryModel::TitleRole).toString();
            if (title.startsWith(prefix, Qt::CaseInsensitive)) {
                return row;
            }
        }
        return -1;
    }

    // What the list shows for the selected group: its entries and, when it has subgroups, theirs.
    // Empty when the list is to be left as the standard view has it:
    // - during a search, on the root group (that would be "All Entries") and with the option off;
    // - without a sort order: the order is then the group's own, and "move up/down" works on it.
    QList<Entry*> QuickBridge::listedEntries() const
    {
        if (!m_dbWidget || !m_entryView || m_dbWidget->isLocked() || !m_dbWidget->database()
            || m_dbWidget->isSearchActive() || !m_entryView->isSorted() || !QuickChrome::shared()->includeSubgroups()) {
            return {};
        }
        auto group = m_dbWidget->currentGroup();
        if (!group || group == m_dbWidget->database()->rootGroup() || group->children().isEmpty()) {
            return {};
        }
        return group->entriesRecursive();
    }

    void QuickBridge::listSubgroups()
    {
        if (m_listingSubgroups || !m_entryView || !m_dbWidget || m_editor) {
            return;
        }
        const bool resetSeen = m_resetSeen;
        m_resetSeen = false;
        auto proxy = qobject_cast<QSortFilterProxyModel*>(m_entryView->model());
        auto model = proxy ? qobject_cast<EntryModel*>(proxy->sourceModel()) : nullptr;
        if (!model) {
            return;
        }
        auto group = m_dbWidget->currentGroup();
        const auto wanted = listedEntries();

        QSet<const Entry*> shown;
        for (int row = 0; row < m_entryModel->rowCount(); ++row) {
            shown.insert(m_entryModel->entryAt(row));
        }
        QSet<const Entry*> wantedSet;
        for (auto entry : wanted) {
            wantedSet.insert(entry);
        }

        if (wanted.isEmpty()) {
            // Back to the group's own entries, when the wider list is still there (the option was turned
            // off, the sort order removed)
            if (m_subgroupsOf && m_subgroupsOf == group && !m_dbWidget->isSearchActive()) {
                m_listingSubgroups = true;
                m_entryView->displayGroup(group);
                m_listingSubgroups = false;
            }
            m_subgroupsOf = nullptr;
            m_entryModel->setListedGroup(nullptr);
            return;
        }
        if (shown == wantedSet) {
            m_subgroupsOf = group;
            m_entryModel->setListedGroup(group);
            return;
        }

        // The same group as before: the selection stays where it was
        const bool sameGroup = m_subgroupsOf == group;
        QPointer<Entry> keep;
        if (sameGroup) {
            keep = resetSeen ? m_currentBeforeReset.data() : currentEntry();
            // One entry more than before: it was just created or moved here, and is the one to show
            const auto added = wantedSet - shown;
            if (added.size() == 1) {
                for (auto entry : wanted) {
                    if (entry == *added.constBegin()) {
                        keep = entry;
                    }
                }
            }
        }
        m_listingSubgroups = true;
        // The standard model lists any set of entries (it is how it shows search results) and follows
        // their changes
        model->setEntries(wanted);
        m_subgroupsOf = group;
        m_entryModel->setListedGroup(group);
        if (keep && wantedSet.contains(keep.data())) {
            m_entryView->setCurrentEntry(keep);
        } else {
            m_entryView->setFirstEntryActive();
        }
        m_listingSubgroups = false;
        emit listChanged();
        emitCurrentChanged();
    }

    QModelIndex QuickBridge::rootGroupIndex() const
    {
        auto model = groupModel();
        return model && model->rowCount() > 0 ? model->index(0, 0) : QModelIndex();
    }

    QString QuickBridge::rootGroupName() const
    {
        return rootGroupIndex().data(Qt::DisplayRole).toString();
    }

    bool QuickBridge::rootGroupSelected() const
    {
        if (!m_dbWidget || m_dbWidget->isSearchActive() || !m_dbWidget->database()) {
            return false;
        }
        return m_dbWidget->currentGroup() && m_dbWidget->currentGroup() == m_dbWidget->database()->rootGroup();
    }

    void QuickBridge::selectRootGroup()
    {
        closePage();
        const auto index = rootGroupIndex();
        if (m_groupView && index.isValid()) {
            // As a click on the row of the Classic tree
            m_groupView->selectionModel()->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect);
        }
    }

    QString QuickBridge::listTitle() const
    {
        if (!m_dbWidget) {
            return {};
        }
        if (m_dbWidget->isSearchActive()) {
            if (favoritesActive()) {
                return tr("Favorites");
            }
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

    namespace
    {
        // Text of an entry field as the details pane shows it: placeholders resolved, the ones that yield
        // a secret masked (see QuickDisplayText.h).
        QString shownText(const Entry* entry, const QString& raw)
        {
            return DisplayText::resolve(entry, raw);
        }
    } // namespace

    QString QuickBridge::entryTitle() const
    {
        auto entry = currentEntry();
        return entry ? shownText(entry, entry->title()) : QString();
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
        if (!entry) {
            return {};
        }
        // "Hide usernames": the pane follows it, as the list and the Classic preview do
        if (config()->get(Config::GUI_HideUsernames).toBool()) {
            return entry->username().isEmpty() ? QString() : QString(QChar(0x25cf)).repeated(6);
        }
        return shownText(entry, entry->username());
    }

    QString QuickBridge::entryUrl() const
    {
        auto entry = currentEntry();
        // Think https://user:{PASSWORD}@host
        return entry ? shownText(entry, entry->url()) : QString();
    }

    QString QuickBridge::entryNotes() const
    {
        // Same rule as the preview panels: "Hide notes in the entry preview panel" keeps them out of the view
        auto entry = currentEntry();
        if (!entry || config()->get(Config::Security_HideNotes).toBool()) {
            return {};
        }
        return shownText(entry, entry->notes());
    }

    QStringList QuickBridge::entryTags() const
    {
        auto entry = currentEntry();
        auto tags = entry ? entry->tagList() : QStringList();
        tags.removeAll(favoriteTag());
        return tags;
    }

    QString QuickBridge::favoriteTag()
    {
        return QStringLiteral("Favorite");
    }

    namespace
    {
        // The search TagModel runs for a tag
        QString favoriteSearch()
        {
            return QStringLiteral("tag:\"%1\"").arg(QuickBridge::favoriteTag());
        }

        const QList<QPair<QString, int>>& sortColumns()
        {
            static const QList<QPair<QString, int>> columns = {{QStringLiteral("title"), EntryModel::Title},
                                                               {QStringLiteral("username"), EntryModel::Username},
                                                               {QStringLiteral("group"), EntryModel::ParentGroup},
                                                               {QStringLiteral("modified"), EntryModel::Modified},
                                                               {QStringLiteral("created"), EntryModel::Created}};
            return columns;
        }
    } // namespace

    bool QuickBridge::entryFavorite() const
    {
        auto entry = currentEntry();
        return entry && entry->tagList().contains(favoriteTag());
    }

    void QuickBridge::toggleFavorite()
    {
        auto entry = currentEntry();
        if (!entry || !m_dbWidget || m_dbWidget->isLocked() || m_editor) {
            return;
        }
        // An ordinary edit: it gets a history item and marks the database as modified
        entry->beginUpdate();
        if (entry->tagList().contains(favoriteTag())) {
            entry->removeTag(favoriteTag());
        } else {
            entry->addTag(favoriteTag());
        }
        entry->endUpdate();
        emitCurrentChanged();
    }

    bool QuickBridge::favoritesActive() const
    {
        return m_dbWidget && m_dbWidget->isSearchActive() && m_dbWidget->getCurrentSearch() == favoriteSearch();
    }

    void QuickBridge::showFavorites()
    {
        closePage();
        if (m_dbWidget) {
            emit m_dbWidget->requestSearch(favoriteSearch());
        }
    }

    QString QuickBridge::sortKey() const
    {
        if (!m_entryView) {
            return QStringLiteral("manual");
        }
        const int section = m_entryView->header()->sortIndicatorSection();
        if (section < 0) {
            return QStringLiteral("manual");
        }
        for (const auto& column : sortColumns()) {
            if (column.second == section) {
                return column.first;
            }
        }
        return QStringLiteral("other");
    }

    bool QuickBridge::sortDescending() const
    {
        return m_entryView && m_entryView->header()->sortIndicatorSection() >= 0
               && m_entryView->header()->sortIndicatorOrder() == Qt::DescendingOrder;
    }

    void QuickBridge::setSort(const QString& key, bool descending)
    {
        if (!m_entryView) {
            return;
        }
        for (const auto& column : sortColumns()) {
            if (column.first == key) {
                // The entry view sorts, as a click on the column header of the Classic table does
                m_entryView->header()->setSortIndicator(column.second,
                                                        descending ? Qt::DescendingOrder : Qt::AscendingOrder);
                return;
            }
        }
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
        closePage();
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
        // The favorite tag has its own row at the top of the sidebar
        return query.isEmpty() || query == QLatin1String("*") || query == favoriteSearch();
    }

    namespace
    {
        // Fork addition: tag colors live in the database's custom data, so they travel with the database
        const QString TagColorsKey = QStringLiteral("KPXC_MODERNUI_TAG_COLORS");
        constexpr int MaxTagColorsSize = 64 * 1024;
        constexpr int MaxTagColors = 1000;

        QVariantMap readTagColors(const QSharedPointer<Database>& db)
        {
            QVariantMap colors;
            if (!db || !db->metadata()->customData()->contains(TagColorsKey)) {
                return colors;
            }
            const auto data = db->metadata()->customData()->value(TagColorsKey).toUtf8();
            if (data.size() > MaxTagColorsSize) {
                return colors;
            }
            static const QRegularExpression hexColor(QStringLiteral("^#[0-9a-fA-F]{6}$"));
            const auto object = QJsonDocument::fromJson(data).object();
            for (auto it = object.constBegin(); it != object.constEnd() && colors.size() < MaxTagColors; ++it) {
                const auto color = it.value().toString();
                if (!it.key().isEmpty() && hexColor.match(color).hasMatch()) {
                    colors.insert(it.key(), color.toLower());
                }
            }
            return colors;
        }

        void writeTagColors(const QSharedPointer<Database>& db, const QVariantMap& colors)
        {
            if (!db) {
                return;
            }
            auto customData = db->metadata()->customData();
            if (colors.isEmpty()) {
                if (customData->contains(TagColorsKey)) {
                    customData->remove(TagColorsKey);
                }
                return;
            }
            const auto text =
                QString::fromUtf8(QJsonDocument(QJsonObject::fromVariantMap(colors)).toJson(QJsonDocument::Compact));
            if (customData->value(TagColorsKey) != text) {
                customData->set(TagColorsKey, text);
            }
        }
    } // namespace

    QVariantMap QuickBridge::tagColors() const
    {
        return m_dbWidget && !m_dbWidget->isLocked() ? readTagColors(m_dbWidget->database()) : QVariantMap();
    }

    QString QuickBridge::tagKind(int row) const
    {
        auto model = qobject_cast<TagModel*>(tagModel());
        if (!model || row < 0 || row >= model->rowCount()) {
            return {};
        }
        switch (model->itemType(model->index(row, 0))) {
        case TagModel::TAG:
            return QStringLiteral("tag");
        case TagModel::SAVED_SEARCH:
            return QStringLiteral("search");
        default:
            return QStringLiteral("default");
        }
    }

    void QuickBridge::setTagColor(const QString& tag, const QString& color)
    {
        if (!m_dbWidget || m_dbWidget->isLocked()) {
            return;
        }
        auto db = m_dbWidget->database();
        if (!db || !db->tagList().contains(tag)) {
            return;
        }
        auto colors = readTagColors(db);
        const QColor value(color);
        if (color.isEmpty() || !value.isValid()) {
            colors.remove(tag);
        } else if (colors.size() < MaxTagColors || colors.contains(tag)) {
            colors.insert(tag, value.name());
        }
        // Colors of tags no longer used are dropped
        for (const auto& key : colors.keys()) {
            if (!db->tagList().contains(key)) {
                colors.remove(key);
            }
        }
        writeTagColors(db, colors);
        emit databaseChanged();
    }

    QString QuickBridge::pickTagColor(const QString& tag, const QString& current)
    {
        const auto color = QColorDialog::getColor(QColor(current), m_dbWidget, tr("Color for tag \"%1\"").arg(tag));
        return color.isValid() ? color.name() : QString();
    }

    void QuickBridge::removeTagRow(int row)
    {
        auto model = qobject_cast<TagModel*>(tagModel());
        if (!m_dbWidget || m_dbWidget->isLocked() || !model || row < 0 || row >= model->rowCount()) {
            return;
        }
        auto db = m_dbWidget->database();
        const auto index = model->index(row, 0);
        const auto name = index.data(Qt::DisplayRole).toString();
        // Same messages and calls as TagView::contextMenuRequested()
        const auto kind = model->itemType(index);
        if (kind == TagModel::SAVED_SEARCH) {
            db->metadata()->deleteSavedSearch(name);
        } else if (kind == TagModel::TAG) {
            auto answer = QuickMessageBox::question(
                m_dbWidget,
                QCoreApplication::translate("TagView", "Confirm Remove Tag"),
                QCoreApplication::translate("TagView", "Remove tag \"%1\" from all entries in this database?")
                    .arg(name),
                MessageBox::Remove | MessageBox::Cancel);
            // The question waits in a nested event loop: the database may have locked or been replaced
            if (!m_dbWidget || m_dbWidget->isLocked() || m_dbWidget->database() != db) {
                return;
            }
            if (answer == MessageBox::Remove) {
                db->removeTag(name);
                auto colors = readTagColors(db);
                if (colors.remove(name) > 0) {
                    writeTagColors(db, colors);
                }
            }
        }
        emit databaseChanged();
    }

    void QuickBridge::activateTag(int row)
    {
        closePage();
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
        if (!m_dbWidget || m_dbWidget->isLocked()) {
            return;
        }
        if (m_databaseSettings || m_settings || m_appearance) {
            closePage();
        }
        if (m_reports) {
            m_reports->refresh();
        } else {
            m_reports = new QuickReports(m_dbWidget, this, this);
            Session::adopt(m_reports);
        }
        m_page = QStringLiteral("reports");
        emit pageChanged();
    }

    void QuickBridge::closePage()
    {
        if (m_page.isEmpty() && !m_reports && !m_databaseSettings && !m_settings && !m_appearance) {
            return;
        }
        QList<QObject*> sessions{m_reports.data(), m_databaseSettings.data(), m_settings.data(), m_appearance.data()};
        m_reports.clear();
        m_databaseSettings.clear();
        m_settings.clear();
        m_appearance.clear();
        m_page.clear();
        emit pageChanged();
        // The page is unloaded first; the sessions go once QML no longer references them and none of
        // their own dialogs is still open (see QuickSession.h)
        for (auto session : sessions) {
            if (session) {
                Session::retire(session);
            }
        }
    }

    QString QuickBridge::page() const
    {
        return m_page;
    }

    QuickReports* QuickBridge::reports() const
    {
        return m_reports;
    }

    QuickDatabaseSettings* QuickBridge::databaseSettings() const
    {
        return m_databaseSettings;
    }

    QuickSettings* QuickBridge::settings() const
    {
        return m_settings;
    }

    QuickThemeEditor* QuickBridge::appearance() const
    {
        return m_appearance;
    }

    int QuickBridge::imageKey() const
    {
        return m_imageKey;
    }

    void QuickBridge::openDatabaseSettings()
    {
        if (!m_dbWidget || m_dbWidget->isLocked()) {
            return;
        }
        closePage();
        m_databaseSettings = new QuickDatabaseSettings(m_dbWidget, m_imageKey, this);
        Session::adopt(m_databaseSettings);
        connect(m_databaseSettings, &QuickDatabaseSettings::finished, this, &QuickBridge::closePage);
        m_page = QStringLiteral("databaseSettings");
        emit pageChanged();
    }

    void QuickBridge::openAppearance()
    {
        if (!m_dbWidget || m_dbWidget->isLocked()) {
            return;
        }
        closePage();
        m_appearance = new QuickThemeEditor(m_dbWidget, this);
        Session::adopt(m_appearance);
        connect(m_appearance, &QuickThemeEditor::closeRequested, this, &QuickBridge::closePage);
        m_page = QStringLiteral("appearance");
        emit pageChanged();
    }

    void QuickBridge::openSettings()
    {
        if (!m_dbWidget || m_dbWidget->isLocked()) {
            return;
        }
        closePage();
        m_settings = new QuickSettings(this);
        Session::adopt(m_settings);
        connect(m_settings, &QuickSettings::finished, this, &QuickBridge::closePage);
        m_page = QStringLiteral("settings");
        emit pageChanged();
    }

    QuickEntryEditor* QuickBridge::editor() const
    {
        return m_editor;
    }

    void QuickBridge::openEditor(Entry* entry)
    {
        if (entry && entry->group()) {
            startEditor(new QuickEntryEditor(m_dbWidget, entry, nullptr, m_imageKey, this));
        }
    }

    void QuickBridge::openCreator(Group* parent)
    {
        if (parent) {
            startEditor(new QuickEntryEditor(m_dbWidget, nullptr, parent, m_imageKey, this));
        }
    }

    void QuickBridge::startEditor(QuickEntryEditor* editor)
    {
        closeEditor(nullptr);
        closeGroupEditor(nullptr);
        m_editor = editor;
        Session::adopt(editor);
        connect(editor, &QuickEntryEditor::finished, this, &QuickBridge::closeEditor);
        connect(editor, &QuickEntryEditor::moreOptionsRequested, this, &QuickBridge::moreOptionsRequested);
        emit editorChanged();
    }

    void QuickBridge::closeEditor(Entry* select)
    {
        if (auto editor = m_editor.data()) {
            m_editor.clear();
            emit editorChanged(); // QML unloads the editor and its inputs
            Session::retire(editor);
        }
        if (select && m_entryView) {
            m_entryView->setCurrentEntry(select);
            // Saved: the row may show things the Classic model does not report as changed (colors, expiry)
            m_entryModel->refreshEntry(select);
            emitCurrentChanged();
        }
    }

    void QuickBridge::onSelectionWhileEditing()
    {
        if (!m_editor || !m_dbWidget) {
            return;
        }
        auto current = currentEntry();
        if (!m_editor->creating() && current == m_editor->entry()) {
            return;
        }
        // The user picked another entry while editing
        if (m_editor->modified()) {
            auto result = QuickMessageBox::question(m_dbWidget,
                                                    tr("Discard changes?"),
                                                    tr("You have unsaved changes to the entry you were editing."),
                                                    MessageBox::Discard | MessageBox::Cancel,
                                                    MessageBox::Cancel);
            // The question waits in a nested event loop: the editor may be gone by now (lock, reload)
            if (!m_editor || !m_dbWidget) {
                return;
            }
            if (result != MessageBox::Discard) {
                if (!m_editor->creating() && m_editor->entry() && m_entryView) {
                    m_entryView->setCurrentEntry(m_editor->entry());
                }
                return;
            }
        }
        closeEditor(nullptr);
    }

    // The database is about to go away under an editor with unsaved changes (lock, reload from disk). The
    // Classic widget asks "Discard changes and lock anyway?" for its own editors only, and nothing can
    // cancel its lock from here. So the choice offered is to save the changes first or to lose them.
    void QuickBridge::keepUnsavedEdits(const QString& reason)
    {
        if (m_askingToKeepEdits || !m_dbWidget) {
            return;
        }
        const bool entryEdits = m_editor && m_editor->modified();
        const bool groupEdits = m_groupEditor && m_groupEditor->modified();
        if (!entryEdits && !groupEdits) {
            return;
        }
        m_askingToKeepEdits = true;
        const auto what = entryEdits ? tr("You have unsaved changes to the entry you are editing.")
                                     : tr("You have unsaved changes to the group you are editing.");
        const auto result = QuickMessageBox::question(
            m_dbWidget,
            tr("Save changes?"),
            QStringLiteral("%1\n%2\n\n%3").arg(reason, what, tr("Save them first? Otherwise they are lost.")),
            MessageBox::Save | MessageBox::Discard,
            MessageBox::Save);
        m_askingToKeepEdits = false;
        // The question waited in a nested event loop
        if (!m_dbWidget || m_dbWidget->isLocked() || result != MessageBox::Save) {
            return;
        }
        QString error;
        if (entryEdits && m_editor) {
            QPointer<QuickEntryEditor> editor = m_editor;
            emit editor->commitRequested(); // the page calls save() with its form; success closes the editor
            if (editor && editor == m_editor) {
                error = editor->error();
            }
        } else if (groupEdits && m_groupEditor) {
            QPointer<QuickGroupEditor> editor = m_groupEditor;
            emit editor->commitRequested();
            if (editor && editor == m_groupEditor) {
                error = editor->error();
            }
        }
        if (!error.isEmpty() && m_dbWidget) {
            QuickMessageBox::warning(m_dbWidget,
                                     tr("Changes not saved"),
                                     tr("The changes could not be saved and will be lost:\n%1").arg(error),
                                     MessageBox::Ok);
        }
    }

    QuickGroupEditor* QuickBridge::groupEditor() const
    {
        return m_groupEditor;
    }

    void QuickBridge::openGroupEditor(Group* group, bool discardOnCancel)
    {
        if (group && group->parentGroup()) {
            startGroupEditor(new QuickGroupEditor(m_dbWidget, group, nullptr, m_imageKey, discardOnCancel, this));
        } else if (group) {
            // The root group has no parent: same editor, inheritance shown from the defaults
            startGroupEditor(new QuickGroupEditor(m_dbWidget, group, nullptr, m_imageKey, false, this));
        }
    }

    void QuickBridge::openGroupCreator(Group* parent)
    {
        if (parent) {
            startGroupEditor(new QuickGroupEditor(m_dbWidget, nullptr, parent, m_imageKey, false, this));
        }
    }

    void QuickBridge::startGroupEditor(QuickGroupEditor* editor)
    {
        closeEditor(nullptr);
        closeGroupEditor(nullptr);
        m_groupEditor = editor;
        Session::adopt(editor);
        connect(editor, &QuickGroupEditor::finished, this, &QuickBridge::closeGroupEditor);
        connect(editor, &QuickGroupEditor::moreOptionsRequested, this, &QuickBridge::groupMoreOptionsRequested);
        emit groupEditorChanged();
    }

    void QuickBridge::closeGroupEditor(Group* select)
    {
        if (auto editor = m_groupEditor.data()) {
            m_groupEditor.clear();
            emit groupEditorChanged();
            emit databaseChanged(); // the sidebar reads group colors again
            Session::retire(editor);
        }
        if (select && m_groupView) {
            m_groupView->setCurrentGroup(select);
            if (select->parentGroup()) {
                m_groupView->expandGroup(select->parentGroup());
            }
        }
    }

    void QuickBridge::onGroupSelectionWhileEditing()
    {
        if (!m_groupEditor || !m_dbWidget || !m_groupView) {
            return;
        }
        auto current = m_groupView->currentGroup();
        if (!m_groupEditor->creating() && current == m_groupEditor->group()) {
            return;
        }
        if (m_groupEditor->creating() && m_groupEditor->group() && current == m_groupEditor->group()) {
            return; // the fresh clone is selected while it is being edited
        }
        if (m_groupEditor->modified()) {
            auto result = QuickMessageBox::question(m_dbWidget,
                                                    tr("Discard changes?"),
                                                    tr("You have unsaved changes to the group you were editing."),
                                                    MessageBox::Discard | MessageBox::Cancel,
                                                    MessageBox::Cancel);
            // As above: the group editor may be gone by now
            if (!m_groupEditor || !m_dbWidget) {
                return;
            }
            if (result != MessageBox::Discard) {
                if (m_groupEditor->group() && m_groupView) {
                    m_groupView->setCurrentGroup(m_groupEditor->group());
                }
                return;
            }
        }
        // Leaving an unconfirmed clone discards it, as its own Cancel does
        QPointer<Group> unconfirmedClone = m_groupEditor->creating() ? m_groupEditor->group() : nullptr;
        closeGroupEditor(nullptr);
        delete unconfirmedClone.data();
    }

    void QuickBridge::emitCurrentChanged()
    {
        emit currentChanged();
    }
    QuickPasswordGenerator* QuickBridge::generator() const
    {
        return m_generator;
    }
} // namespace ModernUI
