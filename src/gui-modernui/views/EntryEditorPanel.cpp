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

#include <QAction>
#include <QButtonGroup>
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
#include <QStackedWidget>
#include <QToolButton>
#include <QUuid>
#include <QVBoxLayout>

#include "core/Clock.h"
#include "core/Database.h"
#include "core/Entry.h"
#include "core/EntryAttachments.h"
#include "core/EntryAttributes.h"
#include "core/Global.h"
#include "core/Group.h"
#include "core/Metadata.h"
#include "core/Totp.h"
#include "gui-modernui/components/Components.h"
#include "gui-modernui/theme/Theme.h"
#include "gui/DatabaseWidget.h"
#include "gui/EditWidgetIcons.h"
#include "gui/MessageBox.h"
#include "gui/PasswordWidget.h"
#include "gui/entry/EntryAttachmentsWidget.h"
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

        QWidget* page(QWidget* parent, QVBoxLayout** layout)
        {
            auto widget = new QWidget(parent);
            *layout = new QVBoxLayout(widget);
            (*layout)->setContentsMargins(0, 0, 0, 0);
            (*layout)->setSpacing(Metrics::SpaceLg);
            return widget;
        }

        // Custom attributes edited elsewhere: TOTP setup and passkeys have their own flows.
        bool isPreservedKey(const QString& key)
        {
            return key.startsWith(QStringLiteral("KPEX_PASSKEY_")) || key == Totp::ATTRIBUTE_OTP
                   || key == Totp::ATTRIBUTE_SEED || key == Totp::ATTRIBUTE_SETTINGS
                   || key.startsWith(QStringLiteral("TimeOtp-"));
        }
    } // namespace

    /**
     * One editable custom attribute: name, value, protect toggle, remove. Protected values are masked and
     * revealed only on request, like the password field.
     */
    class CustomFieldRow : public QWidget
    {
        Q_OBJECT

    public:
        CustomFieldRow(const QString& name, const QString& value, bool protect, QWidget* parent)
            : QWidget(parent)
            , m_name(new QLineEdit(name, this))
            , m_value(new QLineEdit(value, this))
            , m_protect(createIconButton(QStringLiteral("lock"), tr("Protect value"), this))
            , m_remove(createIconButton(QStringLiteral("trash"), tr("Remove field"), this))
        {
            setObjectName(QStringLiteral("modernCustomField"));
            m_name->setObjectName(QStringLiteral("modernCustomFieldName"));
            m_name->setPlaceholderText(tr("Name"));
            m_name->setAccessibleName(tr("Field name"));
            m_value->setObjectName(QStringLiteral("modernCustomFieldValue"));
            m_value->setPlaceholderText(tr("Value"));
            m_value->setAccessibleName(tr("Field value"));

            m_reveal = m_value->addAction(themedIcon(QStringLiteral("eye"), Theme::current().colors().textSecondary),
                                          QLineEdit::TrailingPosition);
            m_reveal->setToolTip(tr("Show value"));
            m_reveal->setCheckable(true);
            connect(m_reveal, &QAction::toggled, this, &CustomFieldRow::updateEcho);

            m_protect->setCheckable(true);
            m_protect->setChecked(protect);
            connect(m_protect, &QToolButton::toggled, this, [this] {
                m_reveal->setChecked(false);
                updateEcho();
                emit changed();
            });
            connect(m_remove, &QToolButton::clicked, this, &CustomFieldRow::removeRequested);
            connect(m_name, &QLineEdit::textChanged, this, &CustomFieldRow::changed);
            connect(m_value, &QLineEdit::textChanged, this, &CustomFieldRow::changed);

            auto layout = new QHBoxLayout(this);
            layout->setContentsMargins(0, 0, 0, 0);
            layout->setSpacing(Metrics::SpaceSm);
            layout->addWidget(m_name, 2);
            layout->addWidget(m_value, 3);
            layout->addWidget(m_protect);
            layout->addWidget(m_remove);
            updateEcho();
        }

        QString name() const
        {
            return m_name->text().trimmed();
        }

        QString value() const
        {
            return m_value->text();
        }

        bool isProtected() const
        {
            return m_protect->isChecked();
        }

        QLineEdit* nameEdit() const
        {
            return m_name;
        }

        QLineEdit* valueEdit() const
        {
            return m_value;
        }

        QToolButton* protectButton() const
        {
            return m_protect;
        }

        QToolButton* removeButton() const
        {
            return m_remove;
        }

    signals:
        void changed();
        void removeRequested();

    private:
        void updateEcho()
        {
            const bool masked = m_protect->isChecked() && !m_reveal->isChecked();
            m_value->setEchoMode(masked ? QLineEdit::Password : QLineEdit::Normal);
            m_reveal->setVisible(m_protect->isChecked());
            m_reveal->setIcon(themedIcon(m_reveal->isChecked() ? QStringLiteral("eye-off") : QStringLiteral("eye"),
                                         Theme::current().colors().textSecondary));
            m_protect->setToolTip(m_protect->isChecked() ? tr("Protected: click to unprotect") : tr("Protect value"));
        }

        QLineEdit* m_name;
        QLineEdit* m_value;
        QToolButton* m_protect;
        QToolButton* m_remove;
        QAction* m_reveal;
    };

    EntryEditorPanel::EntryEditorPanel(DatabaseWidget* dbWidget, QWidget* parent)
        : QWidget(parent)
        , m_dbWidget(dbWidget)
        , m_attachments(new EntryAttachments())
    {
        setObjectName(QStringLiteral("modernEntryEditor"));
        setAttribute(Qt::WA_StyledBackground);
    }

    EntryEditorPanel::~EntryEditorPanel()
    {
        if (m_icons) {
            m_icons->abortRequests();
        }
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

        // ---- Tabs (segmented control with icons)
        auto tabs = new QWidget(content);
        tabs->setObjectName(QStringLiteral("modernEditorTabs"));
        tabs->setProperty("modernRole", QStringLiteral("segmented"));
        tabs->setAttribute(Qt::WA_StyledBackground);
        auto tabsRow = new QHBoxLayout(tabs);
        tabsRow->setContentsMargins(3, 3, 3, 3);
        tabsRow->setSpacing(2);
        m_tabs = new QButtonGroup(this);
        const QList<QPair<QString, QString>> tabDefs = {{tr("General"), QStringLiteral("entry-edit")},
                                                        {tr("Fields"), QStringLiteral("sliders")},
                                                        {tr("Attachments"), QStringLiteral("paperclip")},
                                                        {tr("Icon"), QStringLiteral("image")}};
        for (int i = 0; i < tabDefs.size(); ++i) {
            auto button = new QPushButton(tabDefs.at(i).first, tabs);
            button->setObjectName(QStringLiteral("modernEditorTab_%1").arg(i));
            button->setProperty("modernRole", QStringLiteral("segment"));
            button->setProperty("modernIconName", tabDefs.at(i).second); // re-tinted by refreshIcons()
            button->setProperty("modernTabLabel", tabDefs.at(i).first);
            button->setIcon(themedIcon(tabDefs.at(i).second, Theme::current().colors().textSecondary));
            button->setIconSize({Metrics::IconSm, Metrics::IconSm});
            button->setCheckable(true);
            button->setFlat(true);
            button->setFont(Theme::font(TextStyle::Body));
            button->setCursor(Qt::PointingHandCursor);
            button->setFocusPolicy(Qt::TabFocus);
            m_tabs->addButton(button, i);
            tabsRow->addWidget(button, 1);
        }
        layout->addWidget(tabs);

        // ---- Pages
        m_pages = new QStackedWidget(content);
        m_pages->setObjectName(QStringLiteral("modernEditorPages"));
        m_pages->addWidget(buildGeneralPage(showMoreOptions));
        m_pages->addWidget(buildFieldsPage());
        m_pages->addWidget(buildAttachmentsPage());
        m_pages->addWidget(buildIconPage());
        layout->addWidget(m_pages);
        layout->addStretch(1);
        connect(m_tabs, &QButtonGroup::idClicked, this, [this](int id) { showPage(static_cast<Page>(id)); });
        showPage(Page::General);

        scroll->setWidget(content);
        outer->addWidget(scroll);

        connect(m_title, &QLineEdit::textChanged, this, [this] {
            updateHeader();
            markModified();
        });
        connect(m_username, &QLineEdit::textChanged, this, &EntryEditorPanel::markModified);
        connect(m_password, &PasswordWidget::textChanged, this, &EntryEditorPanel::markModified);
        connect(m_url, &QLineEdit::textChanged, this, &EntryEditorPanel::markModified);
        connect(m_url, &QLineEdit::textChanged, m_icons, &EditWidgetIcons::setUrl);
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

    QWidget* EntryEditorPanel::buildGeneralPage(bool showMoreOptions)
    {
        QVBoxLayout* layout = nullptr;
        auto general = page(this, &layout);

        // ---- Sign-in card
        auto login = card(general);
        m_username = new QLineEdit(login);
        m_username->setObjectName(QStringLiteral("modernUsernameEdit"));
        m_username->setPlaceholderText(tr("Username or email"));
        m_password = new PasswordWidget(login);
        m_password->setObjectName(QStringLiteral("modernPasswordEdit"));
        m_password->enablePasswordGenerator();
        styleGeneratorPopups(m_password);
        m_url = new QLineEdit(login);
        m_url->setObjectName(QStringLiteral("modernUrlEdit"));
        m_url->setPlaceholderText(QStringLiteral("https://"));
        login->layout()->addWidget(field(tr("Username"), m_username, login));
        login->layout()->addWidget(field(tr("Password"), m_password, login));
        login->layout()->addWidget(field(tr("Website"), m_url, login));
        layout->addWidget(login);

        // ---- Organization card
        auto organize = card(general);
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
        auto notesCard = card(general);
        m_notes = new QPlainTextEdit(notesCard);
        m_notes->setObjectName(QStringLiteral("modernNotesEdit"));
        m_notes->setPlaceholderText(tr("Add notes"));
        m_notes->setMinimumHeight(120);
        m_notes->setTabChangesFocus(true);
        notesCard->layout()->addWidget(field(tr("Notes"), m_notes, notesCard));
        layout->addWidget(notesCard);

        if (showMoreOptions) {
            auto more = createButton(
                tr("More options: auto-type, browser integration, history…"), QStringLiteral("link"), general);
            more->setObjectName(QStringLiteral("modernMoreOptions"));
            more->setCursor(Qt::PointingHandCursor);
            connect(more, &QPushButton::clicked, this, [this] { emit moreOptionsRequested(m_entry); });
            layout->addWidget(more, 0, Qt::AlignLeft);
        }
        layout->addStretch(1); // content stays at the top of the page
        return general;
    }

    QWidget* EntryEditorPanel::buildFieldsPage()
    {
        QVBoxLayout* layout = nullptr;
        auto fields = page(this, &layout);

        auto fieldsCard = card(fields);
        fieldsCard->layout()->addWidget(
            createLabel(tr("Custom fields"), QStringLiteral("caption"), TextStyle::Caption, fieldsCard));
        m_fieldsEmpty = createLabel(tr("No custom fields yet. Add one for things like a PIN or a recovery code."),
                                    QStringLiteral("secondary"),
                                    TextStyle::Body,
                                    fieldsCard);
        m_fieldsEmpty->setWordWrap(true);
        fieldsCard->layout()->addWidget(m_fieldsEmpty);

        auto rows = new QWidget(fieldsCard);
        m_fieldsLayout = new QVBoxLayout(rows);
        m_fieldsLayout->setContentsMargins(0, 0, 0, 0);
        m_fieldsLayout->setSpacing(Metrics::SpaceSm);
        fieldsCard->layout()->addWidget(rows);

        auto add = createButton(tr("Add field"), QStringLiteral("secondary"), fieldsCard);
        add->setObjectName(QStringLiteral("modernAddField"));
        add->setProperty("modernIconName", QStringLiteral("plus"));
        add->setIcon(themedIcon(QStringLiteral("plus"), Theme::current().colors().textSecondary));
        connect(add, &QPushButton::clicked, this, [this] {
            addField();
            if (!m_fieldRows.isEmpty() && m_fieldRows.last()) {
                m_fieldRows.last()->nameEdit()->setFocus();
            }
        });
        fieldsCard->layout()->addWidget(add);
        static_cast<QVBoxLayout*>(fieldsCard->layout())->setAlignment(add, Qt::AlignLeft);
        layout->addWidget(fieldsCard);

        auto hint = createLabel(tr("Protected values are hidden on screen until revealed, and stored as protected "
                                   "fields in the database."),
                                QStringLiteral("tertiary"),
                                TextStyle::Caption,
                                fields);
        hint->setWordWrap(true);
        layout->addWidget(hint);
        layout->addStretch(1); // content stays at the top of the page
        return fields;
    }

    QWidget* EntryEditorPanel::buildAttachmentsPage()
    {
        QVBoxLayout* layout = nullptr;
        auto attachments = page(this, &layout);
        auto attachmentsCard = card(attachments);
        // The standard editor's widget, editing a working copy that is committed on save, as in EditEntryWidget
        m_attachmentsWidget = new EntryAttachmentsWidget(attachmentsCard);
        m_attachmentsWidget->setReadOnly(false);
        m_attachmentsWidget->setButtonsVisible(true);
        m_attachmentsWidget->setMinimumHeight(260);
        m_attachmentsWidget->linkAttachments(m_attachments.data());
        connect(m_attachmentsWidget, &EntryAttachmentsWidget::errorOccurred, this, &EntryEditorPanel::showError);
        connect(m_attachments.data(), &EntryAttachments::modified, this, [this] {
            markModified();
            updateTabCounts();
        });
        attachmentsCard->layout()->addWidget(m_attachmentsWidget);
        layout->addWidget(attachmentsCard);
        layout->addStretch(1); // content stays at the top of the page
        return attachments;
    }

    QWidget* EntryEditorPanel::buildIconPage()
    {
        QVBoxLayout* layout = nullptr;
        auto iconPage = page(this, &layout);
        auto iconCard = card(iconPage);
        // The standard editor's icon chooser (built-in and custom icons)
        m_icons = new EditWidgetIcons(iconCard);
        m_icons->setShowApplyIconToButton(false);
        connect(m_icons, &EditWidgetIcons::widgetUpdated, this, [this] {
            if (!m_loading) {
                m_iconChanged = true;
                markModified();
            }
        });
        connect(
            m_icons, &EditWidgetIcons::messageEditEntry, this, [this](const QString& message) { showError(message); });
        iconCard->layout()->addWidget(m_icons);
        layout->addWidget(iconCard);
        layout->addStretch(1); // content stays at the top of the page
        return iconPage;
    }

    void EntryEditorPanel::showPage(Page page)
    {
        if (!m_pages) {
            return;
        }
        const int index = static_cast<int>(page);
        // Only the visible page takes space, so a tall page does not leave blank room under a short one
        for (int i = 0; i < m_pages->count(); ++i) {
            m_pages->widget(i)->setSizePolicy(QSizePolicy::Preferred,
                                              i == index ? QSizePolicy::Preferred : QSizePolicy::Ignored);
        }
        m_pages->setCurrentIndex(index);
        if (auto button = m_tabs->button(index)) {
            button->setChecked(true);
        }
        m_pages->updateGeometry();
    }

    EntryEditorPanel::Page EntryEditorPanel::currentPage() const
    {
        return static_cast<Page>(m_pages ? m_pages->currentIndex() : 0);
    }

    void EntryEditorPanel::addField(const QString& name, const QString& value, bool protect)
    {
        if (!m_fieldsLayout) {
            return;
        }
        auto row = new CustomFieldRow(name, value, protect, m_fieldsLayout->parentWidget());
        refreshIcons(row, Theme::forPanel(ColorRole::Details));
        m_fieldsLayout->addWidget(row);
        m_fieldRows << row;
        connect(row, &CustomFieldRow::changed, this, &EntryEditorPanel::markModified);
        connect(row, &CustomFieldRow::removeRequested, this, [this, row] {
            m_fieldRows.removeAll(row);
            row->hide();
            row->deleteLater(); // drops the value buffer
            markModified();
            updateTabCounts();
        });
        markModified();
        updateTabCounts();
    }

    void EntryEditorPanel::updateTabCounts()
    {
        if (!m_tabs) {
            return;
        }
        auto label = [this](Page page, int count) {
            auto button = m_tabs->button(static_cast<int>(page));
            const auto base = button->property("modernTabLabel").toString();
            button->setText(count > 0 ? QStringLiteral("%1  %2").arg(base).arg(count) : base);
        };
        int fields = 0;
        for (const auto& row : asConst(m_fieldRows)) {
            fields += row ? 1 : 0;
        }
        label(Page::Fields, fields);
        label(Page::Attachments, m_attachments->keys().size());
        if (m_fieldsEmpty) {
            m_fieldsEmpty->setVisible(fields == 0);
        }
    }

    void EntryEditorPanel::loadExtras(Entry* source)
    {
        // Custom attributes, except the ones other flows manage
        m_preservedKeys.clear();
        if (source) {
            const auto attributes = source->attributes();
            // customKeys() leaves out the passkey attributes; they must be preserved too
            for (const auto& key : attributes->keys()) {
                if (EntryAttributes::isDefaultAttribute(key)) {
                    continue;
                }
                if (isPreservedKey(key)) {
                    m_preservedKeys << key;
                } else {
                    addField(key, attributes->value(key), attributes->isProtected(key));
                }
            }
            m_attachments->copyDataFrom(source->attachments());
        }

        // Icon
        if (auto db = m_dbWidget ? m_dbWidget->database() : QSharedPointer<Database>()) {
            IconStruct icon;
            if (source) {
                icon.uuid = source->iconUuid();
                icon.number = source->iconNumber();
            } else {
                // New entry: preview the icon it will get from its group
                Entry preview;
                if (m_parent) {
                    m_parent->applyGroupIconOnCreateTo(&preview);
                }
                icon.uuid = preview.iconUuid();
                icon.number = preview.iconNumber();
            }
            m_icons->load(
                source ? source->uuid() : QUuid::createUuid(), db, icon, source ? source->webUrl() : QString());
        }
        m_iconChanged = false;
        updateTabCounts();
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
        loadExtras(entry);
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
        loadExtras(nullptr);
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

    void EntryEditorPanel::showError(const QString& message)
    {
        m_error->setText(message);
        m_error->setVisible(!message.isEmpty());
    }

    bool EntryEditorPanel::validateFields()
    {
        QStringList names;
        for (const auto& row : asConst(m_fieldRows)) {
            if (!row) {
                continue;
            }
            const auto name = row->name();
            QString problem;
            if (name.isEmpty()) {
                problem = tr("Every custom field needs a name.");
            } else if (EntryAttributes::isDefaultAttribute(name)) {
                problem = tr("\"%1\" is a reserved field name.").arg(name);
            } else if (names.contains(name) || m_preservedKeys.contains(name) || isPreservedKey(name)) {
                problem = tr("There is already a field named \"%1\".").arg(name);
            }
            if (!problem.isEmpty()) {
                showPage(Page::Fields);
                showError(problem);
                row->nameEdit()->setFocus();
                return false;
            }
            names << name;
        }
        return true;
    }

    void EntryEditorPanel::applyExtras(Entry* entry, bool create)
    {
        // Custom attributes: the edited rows plus the preserved keys, committed in one step
        // (EntryAttributes::copyCustomKeysFrom, as EditEntryWidget does)
        EntryAttributes custom;
        for (const auto& key : asConst(m_preservedKeys)) {
            custom.set(key, entry->attributes()->value(key), entry->attributes()->isProtected(key));
        }
        for (const auto& row : asConst(m_fieldRows)) {
            if (row) {
                custom.set(row->name(), row->value(), row->isProtected());
            }
        }
        if (entry->attributes()->areCustomKeysDifferent(&custom)) {
            entry->attributes()->copyCustomKeysFrom(&custom);
        }

        entry->attachments()->copyDataFrom(m_attachments.data());

        // Icon: same mapping as EditEntryWidget; a new entry keeps its group icon unless one was chosen
        if (m_iconChanged || !create) {
            const IconStruct icon = m_icons->state();
            if (icon.number < 0) {
                entry->setIcon(Entry::DefaultIconNumber);
            } else if (icon.uuid.isNull()) {
                entry->setIcon(icon.number);
            } else {
                entry->setIcon(icon.uuid);
            }
        }
    }

    bool EntryEditorPanel::save()
    {
        if (!m_dbWidget || (!m_create && !m_entry) || (m_create && !m_parent)) {
            // The entry or its group was removed meanwhile (e.g. by a merge or another action)
            showError(tr("This entry no longer exists. Your changes could not be saved."));
            return false;
        }
        if (!validateFields()) {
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
            applyExtras(entry, true);
            entry->setGroup(m_parent);
            saved = entry;
        } else {
            m_entry->beginUpdate();
            apply(m_entry);
            applyExtras(m_entry, false);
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

#include "EntryEditorPanel.moc"
