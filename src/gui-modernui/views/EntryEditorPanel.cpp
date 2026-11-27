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

#include "EntryEditorPanel.h"

#include <QCheckBox>
#include <QDateTimeEdit>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QShortcut>
#include <QUuid>
#include <QVBoxLayout>

#include "core/Clock.h"
#include "core/Database.h"
#include "core/Entry.h"
#include "core/Group.h"
#include "core/Metadata.h"
#include "gui-modernui/components/Components.h"
#include "gui-modernui/theme/Theme.h"
#include "gui/DatabaseWidget.h"
#include "gui/MessageBox.h"
#include "gui/PasswordWidget.h"
#include "gui/entry/EntryView.h"
#include "gui/tag/TagsEdit.h"

namespace ModernUI
{
    namespace
    {
        QString singleLine(QString text)
        {
            static const QRegularExpression newLine(QStringLiteral("(?:\\r?\\n|\\r)"));
            return text.replace(newLine, QStringLiteral(" "));
        }

        QWidget* field(const QString& label, QWidget* editor, QWidget* parent)
        {
            auto box = new QWidget(parent);
            auto layout = new QVBoxLayout(box);
            layout->setContentsMargins(0, 0, 0, 0);
            layout->setSpacing(6);
            auto caption = createLabel(label, QStringLiteral("caption"), TextStyle::Caption, box);
            caption->setBuddy(editor);
            layout->addWidget(caption);
            layout->addWidget(editor);
            return box;
        }

        QFrame* card(QWidget* parent)
        {
            auto frame = new QFrame(parent);
            setRole(frame, QStringLiteral("card"));
            auto layout = new QVBoxLayout(frame);
            layout->setContentsMargins(Metrics::SpaceLg, Metrics::SpaceLg, Metrics::SpaceLg, Metrics::SpaceLg);
            layout->setSpacing(Metrics::SpaceMd);
            return frame;
        }
    } // namespace

    EntryEditorPanel::EntryEditorPanel(DatabaseWidget* dbWidget, QWidget* parent)
        : QWidget(parent)
        , m_dbWidget(dbWidget)
    {
        setObjectName(QStringLiteral("modernEntryEditor"));
        setAttribute(Qt::WA_StyledBackground);
    }

    void EntryEditorPanel::build(const QString& groupName, bool showMoreOptions)
    {
        auto outer = new QVBoxLayout(this);
        outer->setContentsMargins(0, 0, 0, 0);
        outer->setSpacing(0);

        auto scroll = new QScrollArea(this);
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        auto content = new QWidget(scroll);
        content->setObjectName(QStringLiteral("modernEntryEditorContent"));
        content->setAttribute(Qt::WA_StyledBackground);
        auto layout = new QVBoxLayout(content);
        layout->setContentsMargins(Metrics::SpaceXl, Metrics::SpaceXl, Metrics::SpaceXl, Metrics::SpaceXl);
        layout->setSpacing(Metrics::SpaceLg);

        // ---- Header: live avatar, inline title, group, actions
        auto header = new QHBoxLayout();
        header->setSpacing(Metrics::SpaceMd);
        m_avatar = new QLabel(content);
        m_avatar->setFixedSize(56, 56);
        header->addWidget(m_avatar, 0, Qt::AlignTop);

        auto titles = new QVBoxLayout();
        titles->setSpacing(2);
        m_title = new QLineEdit(content);
        m_title->setObjectName(QStringLiteral("modernTitleEdit"));
        m_title->setPlaceholderText(tr("Title"));
        m_title->setAccessibleName(tr("Title"));
        m_title->setFont(Theme::font(TextStyle::Headline));
        titles->addWidget(m_title);
        titles->addWidget(
            createLabel(m_create ? tr("New entry in %1").arg(groupName) : tr("Editing in %1").arg(groupName),
                        QStringLiteral("secondary"),
                        TextStyle::Caption,
                        content));
        header->addLayout(titles, 1);

        auto cancelButton = createButton(tr("Cancel"), QStringLiteral("secondary"), content);
        auto saveButton = createButton(tr("Save"), QStringLiteral("primary"), content);
        saveButton->setDefault(true);
        saveButton->setToolTip(
            tr("Save (%1)").arg(QKeySequence(Qt::CTRL | Qt::Key_Return).toString(QKeySequence::NativeText)));
        connect(cancelButton, &QPushButton::clicked, this, &EntryEditorPanel::cancel);
        connect(saveButton, &QPushButton::clicked, this, &EntryEditorPanel::save);
        header->addWidget(cancelButton, 0, Qt::AlignTop);
        header->addWidget(saveButton, 0, Qt::AlignTop);
        layout->addLayout(header);

        m_error = createLabel({}, QStringLiteral("error"), TextStyle::Caption, content);
        m_error->setWordWrap(true);
        m_error->hide();
        layout->addWidget(m_error);

        // ---- Sign-in card
        auto login = card(content);
        m_username = new QLineEdit(login);
        m_username->setObjectName(QStringLiteral("modernUsernameEdit"));
        m_username->setPlaceholderText(tr("Username or email"));
        m_password = new PasswordWidget(login);
        m_password->setObjectName(QStringLiteral("modernPasswordEdit"));
        m_password->enablePasswordGenerator();
        m_url = new QLineEdit(login);
        m_url->setObjectName(QStringLiteral("modernUrlEdit"));
        m_url->setPlaceholderText(QStringLiteral("https://"));
        login->layout()->addWidget(field(tr("Username"), m_username, login));
        login->layout()->addWidget(field(tr("Password"), m_password, login));
        login->layout()->addWidget(field(tr("Website"), m_url, login));
        layout->addWidget(login);

        // ---- Organization card
        auto organize = card(content);
        m_tags = new TagsEdit(organize);
        organize->layout()->addWidget(field(tr("Tags"), m_tags, organize));
        auto expiryRow = new QWidget(organize);
        auto expiryLayout = new QHBoxLayout(expiryRow);
        expiryLayout->setContentsMargins(0, 0, 0, 0);
        m_expires = new QCheckBox(tr("Expires"), expiryRow);
        m_expiry = new QDateTimeEdit(expiryRow);
        m_expiry->setCalendarPopup(true);
        m_expiry->setEnabled(false);
        expiryLayout->addWidget(m_expires);
        expiryLayout->addWidget(m_expiry, 1);
        organize->layout()->addWidget(expiryRow);
        layout->addWidget(organize);

        // ---- Notes card
        auto notesCard = card(content);
        m_notes = new QPlainTextEdit(notesCard);
        m_notes->setObjectName(QStringLiteral("modernNotesEdit"));
        m_notes->setPlaceholderText(tr("Add notes"));
        m_notes->setMinimumHeight(120);
        m_notes->setTabChangesFocus(true);
        notesCard->layout()->addWidget(field(tr("Notes"), m_notes, notesCard));
        layout->addWidget(notesCard);

        if (showMoreOptions) {
            auto more = createButton(tr("More options: attachments, custom fields, icon, auto-type, history…"),
                                     QStringLiteral("link"),
                                     content);
            more->setCursor(Qt::PointingHandCursor);
            connect(more, &QPushButton::clicked, this, [this] { emit moreOptionsRequested(m_entry); });
            layout->addWidget(more, 0, Qt::AlignLeft);
        }
        layout->addStretch(1);

        scroll->setWidget(content);
        outer->addWidget(scroll);

        connect(m_title, &QLineEdit::textChanged, this, [this] {
            updateHeader();
            markModified();
        });
        connect(m_username, &QLineEdit::textChanged, this, &EntryEditorPanel::markModified);
        connect(m_password, &PasswordWidget::textChanged, this, &EntryEditorPanel::markModified);
        connect(m_url, &QLineEdit::textChanged, this, &EntryEditorPanel::markModified);
        connect(m_tags, &TagsEdit::tagsEdited, this, &EntryEditorPanel::markModified);
        connect(m_notes, &QPlainTextEdit::textChanged, this, &EntryEditorPanel::markModified);
        connect(m_expiry, &QDateTimeEdit::dateTimeChanged, this, &EntryEditorPanel::markModified);
        connect(m_expires, &QCheckBox::toggled, this, [this](bool on) {
            m_expiry->setEnabled(on);
            markModified();
        });

        auto saveShortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Return), this);
        saveShortcut->setContext(Qt::WidgetWithChildrenShortcut);
        connect(saveShortcut, &QShortcut::activated, this, &EntryEditorPanel::save);
        auto cancelShortcut = new QShortcut(QKeySequence(Qt::Key_Escape), this);
        cancelShortcut->setContext(Qt::WidgetWithChildrenShortcut);
        connect(cancelShortcut, &QShortcut::activated, this, &EntryEditorPanel::cancel);

        setTabOrder(m_title, m_username);
        setTabOrder(m_username, m_password);
        setTabOrder(m_password, m_url);
        setTabOrder(m_url, m_tags);
    }

    void EntryEditorPanel::editEntry(Entry* entry)
    {
        Q_ASSERT(entry && entry->group());
        m_entry = entry;
        m_create = false;
        build(entry->group()->name(), true);

        m_loading = true;
        m_title->setText(entry->title());
        m_username->setText(entry->username());
        m_password->setText(entry->password());
        m_url->setText(entry->url());
        m_tags->tags(entry->tagList());
        m_notes->setPlainText(entry->notes());
        m_expires->setChecked(entry->timeInfo().expires());
        m_expiry->setEnabled(entry->timeInfo().expires());
        m_expiry->setDateTime(entry->timeInfo().expiryTime().toLocalTime());
        if (auto db = m_dbWidget ? m_dbWidget->database() : nullptr) {
            m_tags->completion(db->tagList());
        }
        m_loading = false;
        m_modified = false;
        updateHeader();
        m_title->setFocus();
    }

    void EntryEditorPanel::createEntry(Group* parent)
    {
        Q_ASSERT(parent);
        m_parent = parent;
        m_create = true;
        build(parent->name(), false);

        m_loading = true;
        if (auto db = m_dbWidget ? m_dbWidget->database() : nullptr) {
            m_username->setText(db->metadata()->defaultUserName());
            m_tags->completion(db->tagList());
        }
        m_expiry->setDateTime(Clock::currentDateTime().addYears(1));
        m_loading = false;
        m_modified = false;
        updateHeader();
        m_title->setFocus();
    }

    bool EntryEditorPanel::isModified() const
    {
        return m_modified;
    }

    bool EntryEditorPanel::isCreating() const
    {
        return m_create;
    }

    Entry* EntryEditorPanel::entry() const
    {
        return m_entry;
    }

    void EntryEditorPanel::markModified()
    {
        if (!m_loading) {
            m_modified = true;
        }
    }

    void EntryEditorPanel::updateHeader()
    {
        m_avatar->setPixmap(entryAvatarPixmap(m_create ? nullptr : m_entry.data(),
                                              m_title->text(),
                                              m_avatar->width(),
                                              Theme::forPanel(ColorRole::Details),
                                              qMax<qreal>(2.0, devicePixelRatioF())));
    }

    bool EntryEditorPanel::save()
    {
        if (!m_dbWidget || (!m_create && !m_entry) || (m_create && !m_parent)) {
            // The entry or its group was removed meanwhile (e.g. by a merge or another action)
            m_error->setText(tr("This entry no longer exists. Your changes could not be saved."));
            m_error->show();
            return false;
        }

        auto apply = [this](Entry* entry) {
            entry->setTitle(singleLine(m_title->text()));
            entry->setUsername(singleLine(m_username->text()));
            entry->setUrl(singleLine(m_url->text()));
            entry->setPassword(m_password->text());
            entry->setExpires(m_expires->isChecked());
            entry->setExpiryTime(m_expiry->dateTime().toUTC());
            QStringList tags = m_tags->tags();
            tags.removeDuplicates();
            entry->setTags(tags.join(QStringLiteral(";")));
            entry->setNotes(m_notes->toPlainText());
        };

        Entry* saved = nullptr;
        if (m_create) {
            auto entry = new Entry();
            entry->setUuid(QUuid::createUuid());
            m_parent->applyGroupIconOnCreateTo(entry);
            apply(entry);
            entry->setGroup(m_parent);
            saved = entry;
        } else {
            m_entry->beginUpdate();
            apply(m_entry);
            m_entry->endUpdate();
            saved = m_entry;
        }

        m_modified = false;
        emit finished(saved);
        return true;
    }

    void EntryEditorPanel::cancel()
    {
        if (m_modified) {
            auto result = MessageBox::question(this,
                                               tr("Discard changes?"),
                                               tr("You have unsaved changes to this entry."),
                                               MessageBox::Discard | MessageBox::Cancel,
                                               MessageBox::Cancel);
            if (result == MessageBox::Cancel) {
                return;
            }
        }
        m_modified = false;
        emit finished(nullptr);
    }
} // namespace ModernUI
