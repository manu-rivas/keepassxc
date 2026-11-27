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

#include "EntryListPanel.h"

#include <QAction>
#include <QActionGroup>
#include <QHeaderView>
#include <QLabel>
#include <QListView>
#include <QMenu>
#include <QMouseEvent>
#include <QStackedWidget>
#include <QToolButton>
#include <QVBoxLayout>

#include "core/Group.h"
#include "gui-modernui/components/Components.h"
#include "gui-modernui/components/EntryListDelegate.h"
#include "gui/DatabaseWidget.h"
#include "gui/MainWindow.h"
#include "gui/entry/EntryModel.h"
#include "gui/entry/EntryView.h"

namespace ModernUI
{
    EntryListPanel::EntryListPanel(DatabaseWidget* dbWidget, EntryView* entryView, QWidget* parent)
        : QWidget(parent)
        , m_dbWidget(dbWidget)
        , m_entryView(entryView)
        , m_title(createLabel({}, QStringLiteral("title"), TextStyle::Title, this))
        , m_count(createLabel({}, QStringLiteral("tertiary"), TextStyle::Caption, this))
        , m_sortButton(createIconButton(QStringLiteral("sort-alphabetical-ascending"), tr("Sort entries"), this))
        , m_stack(new QStackedWidget(this))
        , m_list(new QListView(this))
        , m_emptyState(new EmptyState(this))
        , m_delegate(new EntryListDelegate(entryView, this))
    {
        setObjectName(QStringLiteral("modernEntryListPanel"));
        setAttribute(Qt::WA_StyledBackground);
        setMinimumWidth(Metrics::EntryListMinWidth);

        auto layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);

        // Header
        auto header = new QHBoxLayout();
        header->setContentsMargins(Metrics::SpaceLg, Metrics::SpaceMd, Metrics::SpaceSm, Metrics::SpaceSm);
        m_title->setAccessibleName(tr("Entry list title"));
        header->addWidget(m_title, 1);
        // "New Entry" lives in the top bar; the header keeps only list controls.

        auto sortMenu = new QMenu(m_sortButton);
        connect(sortMenu, &QMenu::aboutToShow, this, &EntryListPanel::updateSortMenu);
        m_sortButton->setMenu(sortMenu);
        m_sortButton->setPopupMode(QToolButton::InstantPopup);
        header->addWidget(m_sortButton);
        layout->addLayout(header);

        // List sharing the Classic EntryView's model and selection
        m_list->setObjectName(QStringLiteral("modernEntryList"));
        m_list->setAccessibleName(tr("Entries"));
        m_list->setFrameShape(QFrame::NoFrame);
        m_list->setAttribute(Qt::WA_MacShowFocusRect, false);
        m_list->setMouseTracking(true);
        m_list->setUniformItemSizes(true);
        m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        m_list->setSelectionMode(QAbstractItemView::ExtendedSelection);
        m_list->setSelectionBehavior(QAbstractItemView::SelectRows);
        m_list->setEditTriggers(QAbstractItemView::NoEditTriggers);
        m_list->setDragEnabled(true);
        m_list->setDragDropMode(QAbstractItemView::DragOnly);
        m_list->setDefaultDropAction(Qt::MoveAction);
        m_list->setContextMenuPolicy(Qt::CustomContextMenu);
        m_list->setItemDelegate(m_delegate);

        m_list->setModel(entryView->model());
        m_list->setModelColumn(EntryModel::Title);
        // Replace the list's own selection model with the Classic view's (Qt does not delete the old one)
        auto defaultSelectionModel = m_list->selectionModel();
        m_list->setSelectionModel(entryView->selectionModel());
        if (defaultSelectionModel && defaultSelectionModel != entryView->selectionModel()) {
            defaultSelectionModel->deleteLater();
        }

        // Keyboard focus requests aimed at the hidden Classic view land here
        entryView->setFocusProxy(m_list);

        connect(m_list, &QListView::customContextMenuRequested, this, [this](const QPoint& pos) {
            if (m_dbWidget) {
                emit m_dbWidget->entryContextMenuRequested(m_list->viewport()->mapToGlobal(pos));
            }
        });
        connect(m_list, &QListView::activated, this, [this](const QModelIndex& index) {
            if (m_dbWidget && index.isValid()) {
                m_dbWidget->switchToEntryEdit();
            }
        });

        // Hover quick-copy: select the row, then reuse the existing copy slots (clipboard timeout applies)
        connect(m_delegate,
                &EntryListDelegate::copyRequested,
                this,
                [this](const QModelIndex& index, EntryListDelegate::CopyField field) {
                    if (!m_dbWidget || !index.isValid()) {
                        return;
                    }
                    m_list->selectionModel()->setCurrentIndex(
                        index, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
                    if (field == EntryListDelegate::CopyField::Username) {
                        m_dbWidget->copyUsername();
                    } else {
                        m_dbWidget->copyPassword();
                    }
                });
        m_delegate->setCopyToolTips(shortcutToolTip(tr("Copy username"), QStringLiteral("actionEntryCopyUsername")),
                                    shortcutToolTip(tr("Copy password"), QStringLiteral("actionEntryCopyPassword")));
        m_list->viewport()->installEventFilter(this);

        m_stack->addWidget(m_list);
        m_stack->addWidget(m_emptyState);
        layout->addWidget(m_stack, 1);

        // Footer count
        auto footer = new QHBoxLayout();
        footer->setContentsMargins(Metrics::SpaceLg, Metrics::SpaceSm, Metrics::SpaceLg, Metrics::SpaceSm);
        footer->addStretch();
        footer->addWidget(m_count);
        footer->addStretch();
        layout->addLayout(footer);

        auto model = entryView->model();
        connect(model, &QAbstractItemModel::modelReset, this, &EntryListPanel::refreshContent);
        connect(model, &QAbstractItemModel::rowsInserted, this, &EntryListPanel::refreshContent);
        connect(model, &QAbstractItemModel::rowsRemoved, this, &EntryListPanel::refreshContent);
        connect(model, &QAbstractItemModel::layoutChanged, this, &EntryListPanel::refreshContent);

        connect(dbWidget, &DatabaseWidget::groupChanged, this, &EntryListPanel::refreshHeader);
        connect(dbWidget, &DatabaseWidget::searchModeActivated, this, &EntryListPanel::refreshHeader);
        connect(dbWidget, &DatabaseWidget::listModeActivated, this, &EntryListPanel::refreshHeader);
        connect(dbWidget, &DatabaseWidget::databaseModified, this, &EntryListPanel::refreshHeader);
        connect(dbWidget, &DatabaseWidget::databaseReplaced, this, &EntryListPanel::refreshHeader);

        refreshHeader();
        refreshContent();
    }

    bool EntryListPanel::eventFilter(QObject* watched, QEvent* event)
    {
        // Keep the hovered copy button highlight in sync while the cursor moves within a row
        if (watched == m_list->viewport() && event->type() == QEvent::MouseMove) {
            const auto pos = static_cast<QMouseEvent*>(event)->position().toPoint();
            const auto index = m_list->indexAt(pos);
            if (index.isValid()) {
                m_list->viewport()->update(m_list->visualRect(index));
            }
        }
        return QWidget::eventFilter(watched, event);
    }

    QListView* EntryListPanel::listView() const
    {
        return m_list;
    }

    void EntryListPanel::applyTheme(const Theme& theme)
    {
        m_delegate->setTheme(theme);
        m_emptyState->applyTheme(theme);
        m_list->doItemsLayout(); // row height depends on density and the secondary line
        m_list->viewport()->update();
    }

    void EntryListPanel::refreshHeader()
    {
        if (!m_dbWidget) {
            return;
        }

        QString title;
        if (m_dbWidget->isSearchActive()) {
            title = m_dbWidget->getCurrentSearch() == QLatin1String("*") ? tr("All Entries") : tr("Search Results");
        } else if (auto group = m_dbWidget->currentGroup()) {
            title = group->name();
        }
        m_title->setText(title);
        refreshContent();
    }

    void EntryListPanel::refreshContent()
    {
        if (!m_entryView || !m_dbWidget) {
            return;
        }

        const int rows = m_entryView->model()->rowCount();
        m_count->setText(tr("%n entries", nullptr, rows));
        m_count->setVisible(rows > 0);

        if (rows > 0) {
            m_stack->setCurrentWidget(m_list);
            return;
        }

        // "New Entry" goes through the existing MainWindow action, so its enabled state (read-only
        // database, recycle bin) and the Modern editor redirection apply unchanged.
        auto newEntry = [this] {
            auto mainWindow = getMainWindow();
            auto action = mainWindow ? mainWindow->findChild<QAction*>(QStringLiteral("actionEntryNew")) : nullptr;
            if (action) {
                m_emptyState->setAction(tr("New Entry"), [action] { action->trigger(); }, action->isEnabled());
            }
        };

        const bool allEntries = m_dbWidget->isSearchActive() && m_dbWidget->getCurrentSearch() == QLatin1String("*");
        if (allEntries) {
            m_emptyState->setContent(
                QStringLiteral("entry-new"), tr("No entries yet"), tr("Entries you create will appear here."));
            newEntry();
        } else if (m_dbWidget->isSearchActive()) {
            m_emptyState->setContent(
                QStringLiteral("system-search"), tr("No results"), tr("Try a different search term."));
            m_emptyState->setAction(tr("Clear search"), [this] {
                if (m_dbWidget) {
                    m_dbWidget->endSearch();
                }
            });
        } else {
            m_emptyState->setContent(QStringLiteral("entry-new"),
                                     tr("No entries in this group"),
                                     tr("Create an entry or select another group."));
            newEntry();
        }
        m_stack->setCurrentWidget(m_emptyState);
    }

    void EntryListPanel::updateSortMenu()
    {
        auto menu = m_sortButton->menu();
        menu->clear();
        if (!m_entryView) {
            return;
        }

        const int currentColumn = m_entryView->header()->sortIndicatorSection();
        const auto currentOrder = m_entryView->header()->sortIndicatorOrder();

        const QList<QPair<QString, int>> columns = {
            {tr("Title"), EntryModel::Title},
            {tr("Username"), EntryModel::Username},
            {tr("Website"), EntryModel::Url},
            {tr("Date Modified"), EntryModel::Modified},
            {tr("Date Created"), EntryModel::Created},
        };

        auto columnGroup = new QActionGroup(menu);
        for (const auto& column : columns) {
            auto action = menu->addAction(column.first);
            action->setCheckable(true);
            action->setChecked(column.second == currentColumn);
            columnGroup->addAction(action);
            connect(action, &QAction::triggered, this, [this, column, currentOrder] {
                sortBy(column.second, currentOrder);
            });
        }

        menu->addSeparator();
        auto orderGroup = new QActionGroup(menu);
        auto ascending = menu->addAction(tr("Ascending"));
        auto descending = menu->addAction(tr("Descending"));
        for (auto action : {ascending, descending}) {
            action->setCheckable(true);
            orderGroup->addAction(action);
        }
        ascending->setChecked(currentOrder == Qt::AscendingOrder);
        descending->setChecked(currentOrder == Qt::DescendingOrder);
        connect(
            ascending, &QAction::triggered, this, [this, currentColumn] { sortBy(currentColumn, Qt::AscendingOrder); });
        connect(descending, &QAction::triggered, this, [this, currentColumn] {
            sortBy(currentColumn, Qt::DescendingOrder);
        });
    }

    void EntryListPanel::sortBy(int column, Qt::SortOrder order)
    {
        if (m_entryView) {
            // Uses the Classic view's sorting so both interfaces share one sort state.
            m_entryView->sortByColumn(column, order);
        }
    }
} // namespace ModernUI
