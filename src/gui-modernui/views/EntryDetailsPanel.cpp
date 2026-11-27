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

#include "EntryDetailsPanel.h"

#include <QAbstractButton>
#include <QAction>
#include <QFrame>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QStackedWidget>
#include <QToolButton>
#include <QVBoxLayout>

#include "core/Clock.h"
#include "core/Config.h"
#include "core/Entry.h"
#include "core/EntryAttributes.h"
#include "core/Group.h"
#include "core/PasswordHealth.h"
#include "core/Totp.h"
#include "gui-modernui/components/Components.h"
#include "gui-modernui/components/FieldRow.h"
#include "gui-modernui/components/TotpRing.h"
#include "gui-modernui/theme/Theme.h"
#include "gui/DatabaseWidget.h"
#include "gui/Icons.h"
#include "gui/entry/EntryAttachmentsWidget.h"

namespace ModernUI
{
    namespace
    {
        QFrame* createCard(QWidget* parent, QVBoxLayout** layout)
        {
            auto card = new QFrame(parent);
            setRole(card, QStringLiteral("card"));
            card->setAttribute(Qt::WA_StyledBackground);
            *layout = new QVBoxLayout(card);
            (*layout)->setContentsMargins(0, 2, 0, 2);
            (*layout)->setSpacing(0);
            return card;
        }

        void addRow(QVBoxLayout* card, QWidget* row)
        {
            if (card->count() > 0) {
                auto divider = createDivider(card->parentWidget());
                divider->setContentsMargins(Metrics::SpaceLg, 0, 0, 0);
                card->addWidget(divider);
            }
            card->addWidget(row);
        }

        QString groupPath(const Entry* entry)
        {
            QStringList path;
            for (auto group = entry->group(); group && group->parentGroup(); group = group->parentGroup()) {
                path.prepend(group->name());
            }
            return path.join(QStringLiteral(" / "));
        }

        QString formatTotp(QString code)
        {
            if (code.size() >= 6) {
                code.insert(code.size() / 2, QLatin1Char(' '));
            }
            return code;
        }

        bool isPasskeyAttribute(const QString& key)
        {
            return key.startsWith(QStringLiteral("KPEX_PASSKEY_"));
        }

        // Attributes that store TOTP configuration; represented by the one-time password row instead.
        bool isTotpAttribute(const QString& key)
        {
            return key == Totp::ATTRIBUTE_OTP || key == Totp::ATTRIBUTE_SEED || key == Totp::ATTRIBUTE_SETTINGS
                   || key.startsWith(QStringLiteral("TimeOtp-"));
        }
    } // namespace

    EntryDetailsPanel::EntryDetailsPanel(DatabaseWidget* dbWidget, QWidget* parent)
        : QWidget(parent)
        , m_dbWidget(dbWidget)
        , m_stack(new QStackedWidget(this))
        , m_emptyState(new EmptyState(this))
        , m_scrollArea(new QScrollArea(this))
    {
        setObjectName(QStringLiteral("modernDetailsPanel"));
        setAttribute(Qt::WA_StyledBackground);
        setMinimumWidth(Metrics::DetailsMinWidth);

        auto layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->addWidget(m_stack);

        m_scrollArea->setWidgetResizable(true);
        m_scrollArea->setFrameShape(QFrame::NoFrame);
        m_scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        m_stack->addWidget(m_emptyState);
        m_stack->addWidget(m_scrollArea);

        m_totpTimer.setInterval(1000);
        connect(&m_totpTimer, &QTimer::timeout, this, &EntryDetailsPanel::updateTotp);

        connect(dbWidget, &DatabaseWidget::entrySelectionChanged, this, &EntryDetailsPanel::updateFromSelection);
        connect(dbWidget, &DatabaseWidget::groupChanged, this, &EntryDetailsPanel::updateFromSelection);
        connect(dbWidget, &DatabaseWidget::listModeActivated, this, &EntryDetailsPanel::updateFromSelection);
        connect(dbWidget, &DatabaseWidget::searchModeActivated, this, &EntryDetailsPanel::updateFromSelection);
        // Drop everything before the database locks or is swapped out
        connect(dbWidget, &DatabaseWidget::databaseLockRequested, this, &EntryDetailsPanel::clear);
        connect(dbWidget, &DatabaseWidget::databaseLocked, this, &EntryDetailsPanel::clear);
        connect(dbWidget, &DatabaseWidget::databaseReplaced, this, &EntryDetailsPanel::clear);
        connect(config(), &Config::changed, this, &EntryDetailsPanel::scheduleRebuild);

        updateFromSelection();
    }

    void EntryDetailsPanel::applyTheme(const Theme& theme)
    {
        m_emptyState->applyTheme(theme);
        scheduleRebuild();
    }

    void EntryDetailsPanel::updateFromSelection()
    {
        if (!m_dbWidget) {
            return;
        }
        const int selected = m_dbWidget->numberOfSelectedEntries();
        if (selected > 1) {
            setEntry(nullptr);
            m_emptyState->setContent(QStringLiteral("tag-multiple"),
                                     tr("%n entries selected", nullptr, selected),
                                     tr("Use the context menu to act on all of them."));
            return;
        }
        setEntry(m_dbWidget->currentSelectedEntry());
    }

    void EntryDetailsPanel::clear()
    {
        setEntry(nullptr);
    }

    void EntryDetailsPanel::setEntry(Entry* entry)
    {
        if (m_entry == entry && m_content) {
            return;
        }
        if (m_entry) {
            disconnect(m_entry, nullptr, this, nullptr);
        }
        m_entry = entry;
        if (m_entry) {
            connect(m_entry, &Entry::modified, this, &EntryDetailsPanel::scheduleRebuild);
        }
        rebuild();
    }

    bool EntryDetailsPanel::isCurrent() const
    {
        // Copy actions operate on DatabaseWidget's current selection; only fire them
        // when it is still the entry shown here.
        return m_dbWidget && m_entry && m_dbWidget->currentSelectedEntry() == m_entry;
    }

    void EntryDetailsPanel::scheduleRebuild()
    {
        if (m_rebuildPending) {
            return;
        }
        m_rebuildPending = true;
        QTimer::singleShot(0, this, [this] {
            m_rebuildPending = false;
            rebuild();
        });
    }

    void EntryDetailsPanel::rebuild()
    {
        m_totpTimer.stop();
        if (m_content) {
            // Destroy widgets that may have displayed revealed values
            m_scrollArea->takeWidget();
            delete m_content;
        }

        if (!m_entry || !m_dbWidget) {
            if (!m_dbWidget || m_dbWidget->numberOfSelectedEntries() <= 1) {
                m_emptyState->setContent(
                    QStringLiteral("entry-edit"), tr("No entry selected"), tr("Select an entry to see its details."));
            }
            m_stack->setCurrentWidget(m_emptyState);
            return;
        }

        m_content = buildContent(m_entry);
        refreshIcons(m_content, Theme::forPanel(ColorRole::Details)); // icons follow a custom panel color
        applyShortcutToolTips(m_content);
        m_scrollArea->setWidget(m_content);
        m_stack->setCurrentWidget(m_scrollArea);
        updateTotp();
    }

    void EntryDetailsPanel::applyShortcutToolTips(QWidget* content)
    {
        // Show the existing keyboard shortcut next to each action, so the panel teaches the keyboard path
        const QList<QPair<QString, QString>> actions = {
            {tr("Copy username"), QStringLiteral("actionEntryCopyUsername")},
            {tr("Copy password"), QStringLiteral("actionEntryCopyPassword")},
            {tr("Copy one-time password"), QStringLiteral("actionEntryCopyTotp")},
            {tr("Open website"), QStringLiteral("actionEntryOpenUrl")},
            {tr("Copy website"), QStringLiteral("actionEntryCopyURL")},
            {tr("Copy notes"), QStringLiteral("actionEntryCopyNotes")},
            {tr("Edit"), QStringLiteral("actionEntryEdit")},
        };
        for (auto button : content->findChildren<QAbstractButton*>()) {
            const auto name = button->accessibleName().isEmpty() ? button->text() : button->accessibleName();
            for (const auto& [label, actionName] : actions) {
                if (name == label) {
                    button->setToolTip(shortcutToolTip(label, actionName));
                    break;
                }
            }
        }
    }

    QWidget* EntryDetailsPanel::buildContent(Entry* entry)
    {
        const auto theme = Theme::forPanel(ColorRole::Details);
        QPointer<Entry> entryPtr(entry);

        auto content = new QWidget();
        content->setObjectName(QStringLiteral("modernDetailsContent"));
        content->setAttribute(Qt::WA_StyledBackground);
        auto layout = new QVBoxLayout(content);
        layout->setContentsMargins(Metrics::SpaceXl, Metrics::SpaceXl, Metrics::SpaceXl, Metrics::SpaceXl);
        layout->setSpacing(Metrics::SpaceLg);

        // ---- Header: icon, title, group path, actions
        auto header = new QHBoxLayout();
        header->setSpacing(Metrics::SpaceMd);
        auto icon = new QLabel(content);
        constexpr int AvatarSize = 56;
        icon->setFixedSize(AvatarSize, AvatarSize);
        icon->setPixmap(entryAvatarPixmap(entry,
                                          entry->resolveMultiplePlaceholders(entry->title()),
                                          AvatarSize,
                                          theme,
                                          content->devicePixelRatioF() > 1.0 ? content->devicePixelRatioF() : 2.0));
        header->addWidget(icon, 0, Qt::AlignTop);

        auto titles = new QVBoxLayout();
        titles->setSpacing(2);
        auto title = createLabel(entry->resolveMultiplePlaceholders(entry->title()),
                                 QStringLiteral("headline"),
                                 TextStyle::Headline,
                                 content);
        title->setWordWrap(true);
        title->setTextInteractionFlags(Qt::TextSelectableByMouse);
        title->setAccessibleName(tr("Entry title"));
        titles->addWidget(title);
        const auto path = groupPath(entry);
        if (!path.isEmpty()) {
            titles->addWidget(createLabel(path, QStringLiteral("secondary"), TextStyle::Caption, content));
        }
        header->addLayout(titles, 1);

        auto edit = createButton(tr("Edit"), QStringLiteral("secondary"), content);
        edit->setIcon(themedIcon(QStringLiteral("entry-edit"), theme.colors().textSecondary));
        connect(edit, &QPushButton::clicked, this, [this] {
            if (isCurrent()) {
                m_dbWidget->switchToEntryEdit();
            }
        });
        header->addWidget(edit, 0, Qt::AlignTop);

        auto more = new QToolButton(content);
        setRole(more, QStringLiteral("icon"));
        more->setText(QStringLiteral("⋯"));
        more->setToolTip(tr("More actions"));
        more->setAccessibleName(tr("More actions"));
        more->setFocusPolicy(Qt::TabFocus);
        connect(more, &QToolButton::clicked, this, [this, more] {
            if (isCurrent()) {
                emit m_dbWidget->entryContextMenuRequested(more->mapToGlobal(QPoint(0, more->height())));
            }
        });
        header->addWidget(more, 0, Qt::AlignTop);
        layout->addLayout(header);

        // ---- Expiry warning
        if (entry->isExpired()) {
            auto banner = new QFrame(content);
            setRole(banner, QStringLiteral("banner"));
            banner->setAttribute(Qt::WA_StyledBackground);
            auto bannerLayout = new QHBoxLayout(banner);
            bannerLayout->setContentsMargins(Metrics::SpaceMd, Metrics::SpaceSm, Metrics::SpaceMd, Metrics::SpaceSm);
            bannerLayout->addWidget(createLabel(
                tr("This entry expired on %1.").arg(Clock::toString(entry->timeInfo().expiryTime().toLocalTime())),
                QStringLiteral("value"),
                TextStyle::Body,
                banner));
            layout->addWidget(banner);
        }

        // ---- Credentials card
        QVBoxLayout* credentials = nullptr;
        auto credentialsCard = createCard(content, &credentials);

        if (!entry->username().isEmpty()) {
            auto row = new FieldRow(tr("Username"), credentialsCard);
            row->setValueProvider([entryPtr] {
                return entryPtr ? entryPtr->resolveMultiplePlaceholders(entryPtr->username()) : QString();
            });
            row->setSecret(config()->get(Config::GUI_HideUsernames).toBool());
            row->addAction(QStringLiteral("username-copy"), tr("Copy username"), [this] {
                if (isCurrent()) {
                    m_dbWidget->copyUsername();
                }
            });
            addRow(credentials, row);
        }

        if (!entry->password().isEmpty()) {
            auto row = new FieldRow(tr("Password"), credentialsCard);
            row->setMonospace(true);
            row->setValueProvider([entryPtr] {
                return entryPtr ? entryPtr->resolveMultiplePlaceholders(entryPtr->password()) : QString();
            });
            // Same preference the Classic preview panel uses
            row->setSecret(true, !config()->get(Config::Security_HidePasswordPreviewPanel).toBool());

            const auto quality = entry->passwordHealth()->quality();
            QString strength;
            QString level;
            switch (quality) {
            case PasswordHealth::Quality::Bad:
            case PasswordHealth::Quality::Poor:
                strength = tr("Weak");
                level = QStringLiteral("bad");
                break;
            case PasswordHealth::Quality::Weak:
                strength = tr("Fair");
                level = QStringLiteral("weak");
                break;
            case PasswordHealth::Quality::Good:
                strength = tr("Good");
                level = QStringLiteral("good");
                break;
            case PasswordHealth::Quality::Excellent:
                strength = tr("Excellent");
                level = QStringLiteral("good");
                break;
            }
            auto strengthLabel = createLabel(strength, QStringLiteral("caption"), TextStyle::Caption);
            strengthLabel->setProperty("strength", level);
            strengthLabel->setAccessibleName(tr("Password strength: %1").arg(strength));
            row->addTrailingWidget(strengthLabel);
            row->addAction(QStringLiteral("password-copy"), tr("Copy password"), [this] {
                if (isCurrent()) {
                    m_dbWidget->copyPassword();
                }
            });
            addRow(credentials, row);
        }

        if (entry->hasTotp()) {
            auto row = new FieldRow(tr("One-time password"), credentialsCard);
            row->setMonospace(true);
            row->setValueProvider([entryPtr] {
                if (!entryPtr || !entryPtr->hasTotp()) {
                    return QString();
                }
                bool valid = false;
                const auto code = entryPtr->totp(&valid);
                return valid ? formatTotp(code) : tr("Invalid TOTP settings");
            });
            row->setSecret(true, !config()->get(Config::Security_HideTotpPreviewPanel).toBool());
            // Countdown ring and seconds: derived from the clock and the period only, so they stay
            // visible while the code is hidden.
            m_totpRing = new TotpRing();
            const auto& colors = theme.colors();
            m_totpRing->setColors(colors.border, colors.accent, colors.warning);
            if (const auto settings = entry->totpSettings()) {
                m_totpRing->setPeriod(settings->step);
            }
            row->addTrailingWidget(m_totpRing);
            m_totpRemaining = createLabel({}, QStringLiteral("tertiary"), TextStyle::Caption);
            m_totpRemaining->setMinimumWidth(m_totpRemaining->fontMetrics().horizontalAdvance(QStringLiteral("88 s")));
            row->addTrailingWidget(m_totpRemaining);
            row->addAction(QStringLiteral("totp-copy"), tr("Copy one-time password"), [this] {
                if (isCurrent()) {
                    m_dbWidget->copyTotp();
                }
            });
            m_totpRow = row;
            addRow(credentials, row);
        }

        if (credentials->count() > 0) {
            layout->addWidget(credentialsCard);
        } else {
            delete credentialsCard;
        }

        // ---- Website
        if (!entry->url().isEmpty()) {
            QVBoxLayout* websiteLayout = nullptr;
            auto card = createCard(content, &websiteLayout);
            auto row = new FieldRow(tr("Website"), card);
            row->setValueRole(QStringLiteral("link"));
            row->setValueProvider([entryPtr] { return entryPtr ? entryPtr->displayUrl() : QString(); });
            row->addAction(QStringLiteral("web"), tr("Open website"), [this] {
                if (isCurrent()) {
                    m_dbWidget->openUrlForEntry(m_entry);
                }
            });
            row->addAction(QStringLiteral("url-copy"), tr("Copy website"), [this] {
                if (isCurrent()) {
                    m_dbWidget->copyURL();
                }
            });
            addRow(websiteLayout, row);
            layout->addWidget(card);
        }

        // ---- Notes
        if (!entry->notes().isEmpty()) {
            QVBoxLayout* notesLayout = nullptr;
            auto card = createCard(content, &notesLayout);
            auto row = new FieldRow(tr("Notes"), card);
            row->setMultiline(true);
            row->setMonospace(config()->get(Config::GUI_MonospaceNotes).toBool());
            row->setValueProvider(
                [entryPtr] { return entryPtr ? entryPtr->resolveMultiplePlaceholders(entryPtr->notes()) : QString(); });
            const bool hideNotes = config()->get(Config::Security_HideNotes).toBool();
            row->setSecret(hideNotes, false);
            row->addAction(QStringLiteral("clipboard-text"), tr("Copy notes"), [this] {
                if (isCurrent()) {
                    m_dbWidget->copyNotes();
                }
            });
            addRow(notesLayout, row);
            layout->addWidget(card);
        }

        // ---- Custom fields (passkey internals are summarized separately and never shown raw)
        const auto attributes = entry->attributes();
        QStringList customKeys;
        for (const auto& key : attributes->customKeys()) {
            if (!isPasskeyAttribute(key) && !(entry->hasTotp() && isTotpAttribute(key))) {
                customKeys << key;
            }
        }
        if (!customKeys.isEmpty()) {
            layout->addWidget(createLabel(tr("Custom fields"), QStringLiteral("caption"), TextStyle::Caption, content));
            QVBoxLayout* fieldsLayout = nullptr;
            auto card = createCard(content, &fieldsLayout);
            for (const auto& key : customKeys) {
                auto row = new FieldRow(key, card);
                row->setValueProvider([entryPtr, key] {
                    return entryPtr ? entryPtr->resolveMultiplePlaceholders(entryPtr->attributes()->value(key))
                                    : QString();
                });
                row->setSecret(attributes->isProtected(key), false);
                row->addAction(QStringLiteral("attributes-copy"), tr("Copy %1").arg(key), [this, key] {
                    if (isCurrent()) {
                        // Reuse the existing slot (it reads the value from the current entry itself)
                        QAction action;
                        action.setData(key);
                        m_dbWidget->copyAttribute(&action);
                    }
                });
                addRow(fieldsLayout, row);
            }
            layout->addWidget(card);
        }

        // ---- Passkey (non-secret summary only)
        if (entry->hasPasskey()) {
            QVBoxLayout* passkeyLayout = nullptr;
            auto card = createCard(content, &passkeyLayout);
            auto row = new FieldRow(tr("Passkey"), card);
            row->setValueProvider([entryPtr] {
                if (!entryPtr) {
                    return QString();
                }
                const auto attrs = entryPtr->attributes();
                return tr("%1 on %2")
                    .arg(attrs->value(EntryAttributes::KPEX_PASSKEY_USERNAME),
                         attrs->value(EntryAttributes::KPEX_PASSKEY_RELYING_PARTY));
            });
            addRow(passkeyLayout, row);
            layout->addWidget(card);
        }

        // ---- Attachments: the existing read-only EntryAttachmentsWidget (open/save/preview,
        //      including its temporary-file handling), as in the Classic preview panel.
        if (!entry->attachments()->isEmpty()) {
            layout->addWidget(createLabel(tr("Attachments"), QStringLiteral("caption"), TextStyle::Caption, content));
            QVBoxLayout* attachmentsLayout = nullptr;
            auto card = createCard(content, &attachmentsLayout);
            attachmentsLayout->setContentsMargins(
                Metrics::SpaceSm, Metrics::SpaceSm, Metrics::SpaceSm, Metrics::SpaceSm);
            auto attachmentsWidget = new EntryAttachmentsWidget(card);
            attachmentsWidget->setReadOnly(true);
            attachmentsWidget->setButtonsVisible(true);
            attachmentsWidget->linkAttachments(entry->attachments());
            attachmentsWidget->setMinimumHeight(120);
            connect(attachmentsWidget, &EntryAttachmentsWidget::errorOccurred, this, [this](const QString& error) {
                if (m_dbWidget) {
                    m_dbWidget->showErrorMessage(error);
                }
            });
            attachmentsLayout->addWidget(attachmentsWidget);
            layout->addWidget(card);
        }

        // ---- Tags
        const auto tags = entry->tagList();
        if (!tags.isEmpty()) {
            auto tagsRow = new QHBoxLayout();
            tagsRow->setSpacing(Metrics::SpaceXs);
            for (const auto& tag : tags) {
                tagsRow->addWidget(createLabel(tag, QStringLiteral("tag"), TextStyle::Caption, content));
            }
            tagsRow->addStretch();
            layout->addLayout(tagsRow);
        }

        // ---- Metadata footer
        const auto timeInfo = entry->timeInfo();
        QStringList meta;
        meta << tr("Modified %1").arg(Clock::toString(timeInfo.lastModificationTime().toLocalTime()));
        meta << tr("Created %1").arg(Clock::toString(timeInfo.creationTime().toLocalTime()));
        if (timeInfo.expires() && !entry->isExpired()) {
            meta << tr("Expires %1").arg(Clock::toString(timeInfo.expiryTime().toLocalTime()));
        }
        auto footer =
            createLabel(meta.join(QStringLiteral("  ·  ")), QStringLiteral("tertiary"), TextStyle::Caption, content);
        footer->setWordWrap(true);
        layout->addWidget(footer);

        layout->addStretch(1);
        return content;
    }

    void EntryDetailsPanel::updateTotp()
    {
        if (!m_entry || !m_totpRow || !m_entry->hasTotp()) {
            m_totpTimer.stop();
            return;
        }
        if (!m_totpTimer.isActive()) {
            m_totpTimer.start();
        }

        const auto settings = m_entry->totpSettings();
        const auto step = settings ? qMax<uint>(1, settings->step) : 30;
        const auto remaining = step - (Clock::currentSecondsSinceEpoch() % step);
        if (m_totpRemaining) {
            m_totpRemaining->setText(tr("%1 s").arg(remaining));
        }
        if (m_totpRing) {
            m_totpRing->setAccessibleDescription(tr("%n second(s)", nullptr, static_cast<int>(remaining)));
        }
        if (m_totpRow->isRevealed()) {
            m_totpRow->refresh();
        }
    }
} // namespace ModernUI
