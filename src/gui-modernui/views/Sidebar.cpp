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

#include "Sidebar.h"

#include <QAction>
#include <QLabel>
#include <QPushButton>
#include <QToolButton>
#include <QVBoxLayout>

#include "core/Database.h"
#include "core/Group.h"
#include "core/Metadata.h"
#include "gui-modernui/components/Components.h"
#include "gui-modernui/components/SidebarItemDelegate.h"
#include "gui-modernui/theme/Theme.h"
#include "gui-modernui/views/AppearanceDialog.h"
#include "gui/DatabaseWidget.h"
#include "gui/MainWindow.h"
#include "gui/group/GroupView.h"
#include "gui/tag/TagView.h"

namespace ModernUI
{
    namespace
    {
        QLabel* sectionLabel(const QString& text, QWidget* parent)
        {
            return createLabel(text.toUpper(), QStringLiteral("sectionLabel"), TextStyle::SectionLabel, parent);
        }
    } // namespace

    Sidebar::Sidebar(DatabaseWidget* dbWidget, GroupView* groupView, TagView* tagView, QWidget* parent)
        : QWidget(parent)
        , m_dbWidget(dbWidget)
        , m_groupView(groupView)
        , m_tagView(tagView)
        , m_databaseName(createLabel({}, QStringLiteral("title"), TextStyle::Title, this))
    {
        setObjectName(QStringLiteral("modernSidebar"));
        setAttribute(Qt::WA_StyledBackground);
        setMinimumWidth(Metrics::SidebarMinWidth);

        auto layout = new QVBoxLayout(this);
        layout->setContentsMargins(Metrics::SpaceSm, Metrics::SpaceMd, Metrics::SpaceSm, Metrics::SpaceMd);
        layout->setSpacing(2);

        // Database header with lock action
        auto header = new QHBoxLayout();
        header->setContentsMargins(Metrics::SpaceSm, 0, 0, 0);
        m_databaseName->setAccessibleName(tr("Database name"));
        auto lockButton = createIconButton(QStringLiteral("database-lock"), tr("Lock database"), this);
        connect(lockButton, &QToolButton::clicked, this, [this] {
            if (m_dbWidget) {
                m_dbWidget->lock();
            }
        });
        header->addWidget(m_databaseName, 1);
        header->addWidget(lockButton);
        layout->addLayout(header);
        layout->addSpacing(Metrics::SpaceMd);

        // Primary navigation
        auto allEntries = createNavButton(QStringLiteral("layers"), tr("All Entries"), this);
        connect(allEntries, &QPushButton::clicked, this, &Sidebar::showAllEntries);
        layout->addWidget(allEntries);

        auto reports = createNavButton(QStringLiteral("health"), tr("Database Reports"), this);
        connect(reports, &QPushButton::clicked, this, [this] {
            if (m_dbWidget) {
                m_dbWidget->switchToDatabaseReports();
            }
        });
        layout->addWidget(reports);

        // The Recycle Bin is reached through the groups tree below (no duplicate entry here).

        // Groups (existing GroupView)
        layout->addSpacing(Metrics::SpaceMd);
        auto groupsHeader = new QHBoxLayout();
        groupsHeader->setContentsMargins(0, 0, 0, 0);
        groupsHeader->addWidget(sectionLabel(tr("Groups"), this), 1);
        auto newGroup = createIconButton(QStringLiteral("group-new"), tr("New group"), this);
        connect(newGroup, &QToolButton::clicked, this, [this] {
            if (m_dbWidget) {
                m_dbWidget->createGroup();
            }
        });
        groupsHeader->addWidget(newGroup);
        layout->addLayout(groupsHeader);

        m_groupDelegate = new SidebarItemDelegate(SidebarItemDelegate::Kind::Groups, this);
        m_tagDelegate = new SidebarItemDelegate(SidebarItemDelegate::Kind::Tags, this);
        groupView->setItemDelegate(m_groupDelegate);
        groupView->setIconSize({Metrics::IconSm, Metrics::IconSm});
        tagView->setItemDelegate(m_tagDelegate);
        tagView->setIconSize({Metrics::IconSm, Metrics::IconSm});

        groupView->setParent(this);
        groupView->setFrameShape(QFrame::NoFrame);
        groupView->setAttribute(Qt::WA_MacShowFocusRect, false);
        layout->addWidget(groupView, 1);

        // Tags and saved searches (existing TagView)
        layout->addSpacing(Metrics::SpaceSm);
        layout->addWidget(sectionLabel(tr("Tags & Searches"), this));
        tagView->setParent(this);
        tagView->setFrameShape(QFrame::NoFrame);
        tagView->setAttribute(Qt::WA_MacShowFocusRect, false);
        layout->addWidget(tagView, 1);
        // "Clear Search" and "All Entries" duplicate the navigation above (selecting a group or
        // All Entries replaces the search). Hide those rows in the view only; the model is untouched.
        if (auto model = tagView->model()) {
            connect(model, &QAbstractItemModel::modelReset, this, &Sidebar::hideRedundantSearches);
            connect(model, &QAbstractItemModel::rowsInserted, this, &Sidebar::hideRedundantSearches);
        }
        hideRedundantSearches();

        // Footer
        layout->addSpacing(Metrics::SpaceSm);
        layout->addWidget(createDivider(this));
        layout->addSpacing(Metrics::SpaceXs);
        auto dbSettings = createNavButton(QStringLiteral("database-settings"), tr("Database Settings"), this);
        connect(dbSettings, &QPushButton::clicked, this, [this] {
            if (m_dbWidget) {
                m_dbWidget->switchToDatabaseSettings();
            }
        });
        layout->addWidget(dbSettings);
        auto appearance = createNavButton(QStringLiteral("palette"), tr("Appearance"), this);
        appearance->setObjectName(QStringLiteral("modernAppearanceNav"));
        connect(appearance, &QPushButton::clicked, this, [this] { AppearanceDialog::open(this); });
        layout->addWidget(appearance);
        auto appSettings = createNavButton(QStringLiteral("configure"), tr("Settings"), this);
        connect(appSettings, &QPushButton::clicked, this, [] {
            // Trigger the existing Settings action, exactly like the menu and toolbar do
            auto mainWindow = getMainWindow();
            auto action = mainWindow ? mainWindow->findChild<QAction*>(QStringLiteral("actionSettings")) : nullptr;
            if (action && !action->isChecked()) {
                action->trigger();
            }
        });
        layout->addWidget(appSettings);

        connect(dbWidget, &DatabaseWidget::databaseModified, this, &Sidebar::refresh);
        connect(dbWidget, &DatabaseWidget::databaseSaved, this, &Sidebar::refresh);
        connect(dbWidget, &DatabaseWidget::databaseUnlocked, this, &Sidebar::refresh);
        connect(dbWidget, &DatabaseWidget::databaseReplaced, this, &Sidebar::refresh);
        connect(dbWidget, &DatabaseWidget::databaseNonDataChanged, this, &Sidebar::refresh);
        refresh();
    }

    void Sidebar::applyTheme(const Theme& theme)
    {
        // The reused item views paint selection from their palette (not only from QSS)
        m_groupDelegate->setTheme(theme);
        m_tagDelegate->setTheme(theme);
        const auto& colors = theme.colors();
        for (QWidget* view : {static_cast<QWidget*>(m_groupView.data()), static_cast<QWidget*>(m_tagView.data())}) {
            if (!view) {
                continue;
            }
            auto palette = view->palette();
            palette.setColor(QPalette::Highlight, colors.surfaceSelected);
            palette.setColor(QPalette::HighlightedText, colors.textPrimary);
            palette.setColor(QPalette::Inactive, QPalette::Highlight, colors.surfaceSelectedInactive);
            palette.setColor(QPalette::Inactive, QPalette::HighlightedText, colors.textPrimary);
            palette.setColor(QPalette::Text, colors.textPrimary);
            view->setPalette(palette);
            if (auto itemView = qobject_cast<QAbstractItemView*>(view)) {
                itemView->doItemsLayout(); // row height depends on the density
                itemView->viewport()->update();
            }
        }
    }

    void Sidebar::refresh()
    {
        if (!m_dbWidget) {
            return;
        }
        // Always query the current database: it is replaced on lock/unlock/reload.
        m_databaseName->setText(m_dbWidget->displayName());
        m_databaseName->setToolTip(m_dbWidget->displayFilePath());
        hideRedundantSearches();
    }

    void Sidebar::hideRedundantSearches()
    {
        auto model = m_tagView ? m_tagView->model() : nullptr;
        if (!model) {
            return;
        }
        for (int row = 0; row < model->rowCount(); ++row) {
            const auto query = model->index(row, 0).data(Qt::UserRole).toString();
            const bool redundant = query.isEmpty() || query == QLatin1String("*");
            m_tagView->setRowHidden(row, redundant);
        }
    }

    void Sidebar::showAllEntries()
    {
        if (m_dbWidget) {
            // Same request the "All Entries" saved search issues; routed through the
            // existing SearchWidget so search clearing timers keep working.
            emit m_dbWidget->requestSearch(QStringLiteral("*"));
        }
    }
} // namespace ModernUI
