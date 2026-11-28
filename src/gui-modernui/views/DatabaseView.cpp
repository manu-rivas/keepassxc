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

#include "DatabaseView.h"

#include <QBoxLayout>
#include <QCoreApplication>
#include <QEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QTimer>

#include "core/Entry.h"
#include "core/Global.h"
#include "core/Group.h"
#include "gui-modernui/components/CategoryListDelegate.h"
#include "gui-modernui/components/Components.h"
#include "gui-modernui/quick/QuickBridge.h"
#include "gui-modernui/quick/QuickDatabaseView.h"
#include "gui-modernui/quick/QuickUnlockScreen.h"
#include "gui-modernui/theme/Appearance.h"
#include "gui-modernui/theme/Theme.h"
#include "gui/DatabaseOpenWidget.h"
#include "gui/DatabaseWidget.h"
#include "gui/entry/EditEntryWidget.h"
#include "gui/entry/EntryView.h"
#include "gui/group/EditGroupWidget.h"
#include "gui/group/GroupView.h"

namespace ModernUI
{
    DatabaseView* DatabaseView::install(DatabaseWidget* dbWidget,
                                        QBoxLayout* pageLayout,
                                        QWidget* classicView,
                                        GroupView* groupView,
                                        TagView* tagView,
                                        EntryView* entryView)
    {
        Q_ASSERT(dbWidget && pageLayout && classicView && groupView && tagView && entryView);

        auto quick = new QuickDatabaseView(dbWidget, groupView, tagView, entryView, nullptr);
        if (!quick->isReady()) {
            qWarning("Modern UI: the Qt Quick view could not be loaded; using the Classic view.");
            delete quick;
            return nullptr;
        }

        auto view = new DatabaseView(dbWidget, quick, entryView);
        // The existing unlock page gets Modern styling (style sheet only; no behavior change)
        view->m_unlockWidget = dbWidget->findChild<QWidget*>(QStringLiteral("databaseOpenWidget"));
        if (view->m_unlockWidget) {
            view->m_unlockWidget->setAttribute(Qt::WA_StyledBackground);
            // The Qt Quick unlock page is drawn over the standard one, which keeps doing the unlocking
            QuickUnlockScreen::install(qobject_cast<DatabaseOpenWidget*>(view->m_unlockWidget));
        }
        // Standard pages still reachable ("More options" of the editors, history, database settings) get the
        // Modern form styling. Style sheet and palette only: their logic, validation and saving are unchanged.
        for (const auto& name : {QStringLiteral("editEntryWidget"),
                                 QStringLiteral("editEntryHistoryWidget"),
                                 QStringLiteral("editGroupWidget"),
                                 QStringLiteral("reportsDialog"),
                                 QStringLiteral("databaseSettingsDialog")}) {
            if (auto page = dbWidget->findChild<QWidget*>(name, Qt::FindDirectChildrenOnly)) {
                page->setProperty("modernPage", true);
                page->setAttribute(Qt::WA_StyledBackground);
                view->m_secondaryPages << page;
            }
        }
        styleMessageWidgets(dbWidget);
        view->m_appliedDark = -1;
        view->applyTheme();
        classicView->hide();
        pageLayout->addWidget(view);
        // Edge-to-edge: drop the page margins inherited from the Classic layout
        if (auto page = classicView->parentWidget(); page && page->layout()) {
            page->layout()->setContentsMargins(0, 0, 0, 0);
            page->layout()->setSpacing(0);
        }
        return view;
    }

    DatabaseView::DatabaseView(DatabaseWidget* dbWidget, QuickDatabaseView* quickView, EntryView* entryView)
        : QWidget(nullptr)
        , m_quickView(quickView)
        , m_dbWidget(dbWidget)
        , m_entryView(entryView)
    {
        setObjectName(QStringLiteral("modernDatabaseView"));
        setAttribute(Qt::WA_StyledBackground);

        auto layout = new QHBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        quickView->setParent(this);
        layout->addWidget(quickView);

        // "More options" in the Qt Quick editors: the standard editors for the remaining settings
        connect(quickView->bridge(), &QuickBridge::groupMoreOptionsRequested, this, [this](Group* group) {
            if (group && m_dbWidget && m_dbWidget->groupView()) {
                m_allowClassicGroupEditor = true;
                m_dbWidget->groupView()->setCurrentGroup(group);
                m_dbWidget->switchToGroupEdit();
            }
        });
        connect(quickView->bridge(), &QuickBridge::moreOptionsRequested, this, [this](Entry* entry) {
            if (entry && m_dbWidget && m_entryView) {
                m_allowClassicEditor = true;
                m_entryView->setCurrentEntry(entry);
                m_dbWidget->switchToEntryEdit();
            }
        });

        // Entry and group editing happen in the Qt Quick editors
        connect(dbWidget, &QStackedWidget::currentChanged, this, &DatabaseView::interceptClassicEditor);

        // Appearance changes (accent, density, corners, palettes) apply live
        connect(Appearance::notifier(), &AppearanceNotifier::changed, this, &DatabaseView::applyTheme);
    }

    QuickDatabaseView* DatabaseView::quickView() const
    {
        return m_quickView;
    }

    bool DatabaseView::isEditing(const DatabaseWidget* dbWidget)
    {
        auto view = dbWidget ? dbWidget->findChild<DatabaseView*>() : nullptr;
        auto bridge = view && view->m_quickView ? view->m_quickView->bridge() : nullptr;
        return bridge && (bridge->editor() || bridge->groupEditor());
    }

    bool DatabaseView::isEditModified(const DatabaseWidget* dbWidget)
    {
        auto view = dbWidget ? dbWidget->findChild<DatabaseView*>() : nullptr;
        auto bridge = view && view->m_quickView ? view->m_quickView->bridge() : nullptr;
        if (!bridge) {
            return false;
        }
        return (bridge->editor() && bridge->editor()->modified())
               || (bridge->groupEditor() && bridge->groupEditor()->modified());
    }

    bool DatabaseView::interceptClassicGroupEditor()
    {
        auto groupEditor = qobject_cast<EditGroupWidget*>(
            m_dbWidget->findChild<QWidget*>(QStringLiteral("editGroupWidget"), Qt::FindDirectChildrenOnly));
        if (!groupEditor) {
            return false;
        }
        if (m_dbWidget->currentWidget() != groupEditor) {
            if (m_dbWidget->currentMode() == DatabaseWidget::Mode::ViewMode) {
                m_allowClassicGroupEditor = false;
            }
            return false;
        }
        if (m_allowClassicGroupEditor) {
            return true; // "More options" explicitly asked for the standard group editor
        }

        // Redirect Edit/New/Clone group (toolbar, menus, shortcuts) to the Qt Quick group editor.
        // EditGroupWidget does not expose the group it loaded: an edit is always of the current group
        // (DatabaseWidget::switchToGroupEdit()), a new group has an empty name, a clone has its copied name.
        const bool create =
            groupEditor->headlineLabel()->text() == QCoreApplication::translate("EditGroupWidget", "Add group");
        auto nameEdit = groupEditor->findChild<QLineEdit*>(QStringLiteral("editName"));
        const bool clone = create && nameEdit && !nameEdit->text().isEmpty();
        Group* current = m_dbWidget->currentGroup();
        auto bridge = m_quickView->bridge();
        groupEditor->clear();
        if (clone) {
            // Confirm the clone through the standard path (it is attached to its parent and selected), then
            // edit it; cancelling the Qt Quick editor removes it again.
            m_dbWidget->switchToMainView(true);
            bridge->openGroupEditor(m_dbWidget->currentGroup(), true);
        } else if (create) {
            m_dbWidget->switchToMainView(false); // discards the pending new group
            bridge->openGroupCreator(current);
        } else {
            m_dbWidget->switchToMainView(false);
            bridge->openGroupEditor(current);
        }
        return true;
    }

    void DatabaseView::interceptClassicEditor()
    {
        if (!m_dbWidget) {
            return;
        }
        if (interceptClassicGroupEditor()) {
            return;
        }
        auto classicEditor = qobject_cast<EditEntryWidget*>(
            m_dbWidget->findChild<QWidget*>(QStringLiteral("editEntryWidget"), Qt::FindDirectChildrenOnly));
        if (!classicEditor || m_dbWidget->currentWidget() != classicEditor) {
            if (m_dbWidget->currentMode() == DatabaseWidget::Mode::ViewMode) {
                m_allowClassicEditor = false;
            }
            return;
        }
        if (m_allowClassicEditor) {
            return; // "More options" explicitly asked for the full standard editor
        }

        // Redirect New/Edit (toolbar, menus, shortcuts, double-click) to the Qt Quick editor.
        Entry* entry = classicEditor->currentEntry();
        const bool create = entry && !entry->group();
        Group* parent = m_dbWidget->currentGroup();
        classicEditor->clear(); // do not leave the loaded entry (incl. password) in the hidden editor
        m_dbWidget->switchToMainView(false); // discards a pending new entry, commits nothing
        if (create && parent) {
            m_quickView->bridge()->openCreator(parent);
        } else if (entry && entry->group()) {
            m_quickView->bridge()->openEditor(entry);
        }
    }

    void DatabaseView::changeEvent(QEvent* event)
    {
        QWidget::changeEvent(event);
        if (event->type() == QEvent::PaletteChange || event->type() == QEvent::StyleChange) {
            // Application::applyTheme() changes the palette before it updates isDarkTheme();
            // evaluate the appearance once that call has completed.
            QTimer::singleShot(0, this, &DatabaseView::applyTheme);
        }
    }

    void DatabaseView::applyTheme()
    {
        const auto theme = Theme::current();
        // Key: light/dark plus the Appearance revision (bumped on every saved customization)
        const int key = (Appearance::revision() << 1) | (theme.isDark() ? 1 : 0);
        // Re-applying a style sheet triggers Style/PaletteChange events; only act on real appearance changes.
        if (m_applyingTheme || key == m_appliedDark) {
            return;
        }
        m_applyingTheme = true;
        m_appliedDark = key;
        if (m_unlockWidget) {
            m_unlockWidget->setStyleSheet(theme.styleSheet());
        }
        const auto& colors = theme.colors();
        for (const auto& page : asConst(m_secondaryPages)) {
            if (!page) {
                continue;
            }
            page->setStyleSheet(theme.styleSheet());
            // The category list paints its selection from the palette (custom proxy style), not from QSS
            for (auto list : page->findChildren<QListWidget*>(QStringLiteral("categoryList"))) {
                auto palette = list->palette();
                palette.setColor(QPalette::Active, QPalette::Highlight, colors.surfaceSelected);
                palette.setColor(QPalette::Inactive, QPalette::Highlight, colors.surfaceSelectedInactive);
                palette.setColor(QPalette::HighlightedText, colors.textPrimary);
                palette.setColor(QPalette::Text, colors.textPrimary);
                list->setPalette(palette);
                // Compact Modern rows instead of large stacked icons (presentation only)
                CategoryListDelegate::install(list, theme);
            }
        }
        QuickDatabaseView::refreshTheme();
        m_applyingTheme = false;
    }
} // namespace ModernUI
