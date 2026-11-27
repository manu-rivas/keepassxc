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

#include "QuickEntryEditor.h"

#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QQuickItem>
#include <QRegularExpression>

#include "config-keepassx.h"

#include "core/AutoTypeAssociations.h"
#include "core/Clock.h"
#include "core/Config.h"
#include "core/CustomData.h"
#include "core/Database.h"
#include "core/Entry.h"
#include "core/EntryAttachments.h"
#include "core/EntryAttributes.h"
#include "core/Global.h"
#include "core/Group.h"
#include "core/Metadata.h"
#include "core/PasswordHealth.h"
#include "core/Tools.h"
#include "core/Totp.h"
#include "gui-modernui/components/Components.h"
#include "gui-modernui/theme/Theme.h"
#include "gui/DatabaseWidget.h"
#include "gui/FileDialog.h"
#include "gui/MessageBox.h"
#include "gui/PasswordGeneratorWidget.h"

#ifdef KPXC_FEATURE_BROWSER
#include "browser/BrowserService.h"
#endif

namespace ModernUI
{
    namespace
    {
        const char* const TextProperty = "text";
        const QString DateFormat = QStringLiteral("yyyy-MM-dd");

        QString singleLine(QString text)
        {
            static const QRegularExpression newLine(QStringLiteral("(?:\\r?\\n|\\r)"));
            return text.replace(newLine, QStringLiteral(" "));
        }

        // Custom attributes that other flows manage; kept untouched on save
        bool isPreservedKey(const QString& key)
        {
            return key.startsWith(QStringLiteral("KPEX_PASSKEY_")) || key == Totp::ATTRIBUTE_OTP
                   || key == Totp::ATTRIBUTE_SEED || key == Totp::ATTRIBUTE_SETTINGS
                   || key.startsWith(QStringLiteral("TimeOtp-"));
        }

        struct BrowserOption
        {
            QString key;
            QString label;
        };

        QList<BrowserOption> browserOptionList()
        {
            QList<BrowserOption> list;
#ifdef KPXC_FEATURE_BROWSER
            if (config()->get(Config::Browser_Enabled).toBool()) {
                list << BrowserOption{BrowserService::OPTION_HIDE_ENTRY,
                                      QuickEntryEditor::tr("Hide this entry from the browser extension")}
                     << BrowserOption{BrowserService::OPTION_SKIP_AUTO_SUBMIT, QuickEntryEditor::tr("Skip auto-submit")}
                     << BrowserOption{BrowserService::OPTION_ONLY_HTTP_AUTH,
                                      QuickEntryEditor::tr("Use only for HTTP Basic Auth")}
                     << BrowserOption{BrowserService::OPTION_NOT_HTTP_AUTH,
                                      QuickEntryEditor::tr("Do not use for HTTP Basic Auth")};
            }
#endif
            return list;
        }

        QString inputText(const QVariant& value)
        {
            auto item = qobject_cast<QQuickItem*>(value.value<QObject*>());
            return item ? item->property(TextProperty).toString() : QString();
        }
    } // namespace

    QuickEntryEditor::QuickEntryEditor(DatabaseWidget* dbWidget,
                                       Entry* entry,
                                       Group* parentGroup,
                                       int imageKey,
                                       QObject* parent)
        : QObject(parent)
        , m_dbWidget(dbWidget)
        , m_entry(entry)
        , m_parent(entry ? entry->group() : parentGroup)
        , m_create(!entry)
        , m_attachments(new EntryAttachments())
        , m_icons(new QuickIconLibrary(dbWidget, imageKey, this))
    {
        if (entry) {
            for (const auto& key : entry->attributes()->customKeys()) {
                if (isPreservedKey(key)) {
                    m_preservedKeys << key;
                }
            }
        }
        loadFrom(entry);
    }

    QuickEntryEditor::~QuickEntryEditor() = default;

    void QuickEntryEditor::loadFrom(Entry* source)
    {
        m_source = source;
        m_fieldKeys.clear();
        m_attachments->clear();
        if (source) {
            for (const auto& key : source->attributes()->customKeys()) {
                if (!isPreservedKey(key)) {
                    m_fieldKeys << key;
                }
            }
            m_attachments->copyDataFrom(source->attachments());
        }
        emit loaded();
        emit attachmentsChanged();
    }

    bool QuickEntryEditor::creating() const
    {
        return m_create;
    }

    Entry* QuickEntryEditor::entry() const
    {
        return m_entry;
    }

    QString QuickEntryEditor::groupName() const
    {
        return m_parent ? m_parent->name() : QString();
    }

    QString QuickEntryEditor::title() const
    {
        return m_source ? m_source->title() : QString();
    }

    QString QuickEntryEditor::username() const
    {
        if (m_source) {
            return m_source->username();
        }
        auto db = m_dbWidget ? m_dbWidget->database() : QSharedPointer<Database>();
        return db ? db->metadata()->defaultUserName() : QString();
    }

    QString QuickEntryEditor::url() const
    {
        return m_source ? m_source->url() : QString();
    }

    QString QuickEntryEditor::notes() const
    {
        return m_source ? m_source->notes() : QString();
    }

    QStringList QuickEntryEditor::tags() const
    {
        return m_source ? m_source->tagList() : QStringList();
    }

    QStringList QuickEntryEditor::knownTags() const
    {
        auto db = m_dbWidget ? m_dbWidget->database() : QSharedPointer<Database>();
        return db ? db->tagList() : QStringList();
    }

    bool QuickEntryEditor::expires() const
    {
        return m_source && m_source->timeInfo().expires();
    }

    QString QuickEntryEditor::expiry() const
    {
        const auto time = m_source && m_source->timeInfo().expires() ? m_source->timeInfo().expiryTime().toLocalTime()
                                                                     : Clock::currentDateTime().addYears(1);
        return time.toString(DateFormat);
    }

    QVariantList QuickEntryEditor::fields() const
    {
        QVariantList list;
        for (const auto& key : m_fieldKeys) {
            list << QVariantMap{{QStringLiteral("name"), key},
                                {QStringLiteral("protected"), m_source && m_source->attributes()->isProtected(key)}};
        }
        return list;
    }

    int QuickEntryEditor::attachmentCount() const
    {
        return m_attachments->keys().size();
    }

    QVariantList QuickEntryEditor::attachments() const
    {
        QVariantList list;
        for (const auto& key : m_attachments->keys()) {
            list << QVariantMap{
                {QStringLiteral("name"), key},
                {QStringLiteral("size"), QLocale().formattedDataSize(m_attachments->value(key).size())}};
        }
        return list;
    }

    QuickIconLibrary* QuickEntryEditor::icons() const
    {
        return m_icons;
    }

    bool QuickEntryEditor::browserAvailable() const
    {
        return !browserOptionList().isEmpty();
    }

    int QuickEntryEditor::iconNumber() const
    {
        if (m_source) {
            return m_source->iconNumber();
        }
        // A new entry gets its group's icon (Group::applyGroupIconOnCreateTo)
        return m_parent && m_parent->iconUuid().isNull() ? m_parent->iconNumber() : Entry::DefaultIconNumber;
    }

    QString QuickEntryEditor::iconUuid() const
    {
        if (m_source) {
            return m_source->iconUuid().isNull() ? QString() : Tools::uuidToHex(m_source->iconUuid());
        }
        return m_parent && !m_parent->iconUuid().isNull() ? Tools::uuidToHex(m_parent->iconUuid()) : QString();
    }

    bool QuickEntryEditor::autoTypeEnabled() const
    {
        return m_source ? m_source->autoTypeEnabled() : true;
    }

    bool QuickEntryEditor::customSequence() const
    {
        return m_source && !m_source->defaultAutoTypeSequence().isEmpty();
    }

    QString QuickEntryEditor::sequence() const
    {
        if (m_source) {
            return m_source->effectiveAutoTypeSequence();
        }
        return m_parent ? m_parent->effectiveAutoTypeSequence() : QString();
    }

    QVariantList QuickEntryEditor::associations() const
    {
        QVariantList list;
        if (m_source) {
            for (const auto& association : m_source->autoTypeAssociations()->getAll()) {
                list << QVariantMap{{QStringLiteral("window"), association.window},
                                    {QStringLiteral("sequence"), association.sequence}};
            }
        }
        return list;
    }

    QVariantList QuickEntryEditor::browserOptions() const
    {
        // Same rules as EditEntryWidget: an option set by the group (not "inherit") is shown but locked
        QVariantList list;
        for (const auto& option : browserOptionList()) {
            const bool inherited = m_parent ? m_parent->resolveCustomDataTriState(option.key) == Group::Inherit : true;
            const bool groupValue = m_parent ? m_parent->resolveBrowserOptionEnabled(option.key) : false;
            const bool entryValue = m_source && m_source->customData()->contains(option.key)
                                    && m_source->customData()->value(option.key) == TRUE_STR;
            list << QVariantMap{{QStringLiteral("key"), option.key},
                                {QStringLiteral("label"), option.label},
                                {QStringLiteral("checked"), inherited ? entryValue : groupValue},
                                {QStringLiteral("enabled"), inherited}};
        }
        return list;
    }

    bool QuickEntryEditor::browserOverridden() const
    {
        for (const auto& option : browserOptionList()) {
            if (m_parent && m_parent->resolveCustomDataTriState(option.key) != Group::Inherit) {
                return true;
            }
        }
        return false;
    }

    bool QuickEntryEditor::excludeFromReports() const
    {
        return m_source && m_source->excludeFromReports();
    }

    QList<Entry*> QuickEntryEditor::visibleHistory() const
    {
        QList<Entry*> list;
        if (m_entry) {
            for (auto item : m_entry->historyItems()) {
                if (!m_deletedHistory.contains(item)) {
                    list.prepend(item); // newest first
                }
            }
        }
        return list;
    }

    QVariantList QuickEntryEditor::history() const
    {
        QVariantList list;
        if (!m_entry) {
            return list;
        }
        const auto items = m_entry->historyItems();
        for (auto item : visibleHistory()) {
            list << QVariantMap{
                {QStringLiteral("index"), items.indexOf(item)},
                {QStringLiteral("time"),
                 QLocale().toString(item->timeInfo().lastModificationTime().toLocalTime(), QLocale::ShortFormat)},
                {QStringLiteral("title"), item->title()},
                {QStringLiteral("username"), item->username()}};
        }
        return list;
    }

    QString QuickEntryEditor::restoredFrom() const
    {
        if (!m_source || m_source == m_entry) {
            return {};
        }
        return QLocale().toString(m_source->timeInfo().lastModificationTime().toLocalTime(), QLocale::ShortFormat);
    }

    void QuickEntryEditor::addAttachments()
    {
        if (!m_dbWidget) {
            return;
        }
        // Same checks as EntryAttachmentsWidget::insertAttachments()
        const auto fileNames =
            fileDialog()->getOpenFileNames(m_dbWidget, tr("Select files"), FileDialog::getLastDir("attachments"));
        if (fileNames.isEmpty()) {
            return;
        }
        FileDialog::saveLastDir("attachments", fileNames.first());
        QStringList errors;
        for (const auto& fileName : fileNames) {
            const QFileInfo info(fileName);
            if (m_attachments->hasKey(info.fileName())) {
                auto result = MessageBox::question(
                    m_dbWidget,
                    tr("Confirm Overwrite Attachment"),
                    tr("Attachment \"%1\" already exists. \nWould you like to overwrite the existing attachment?")
                        .arg(info.fileName()),
                    MessageBox::Overwrite | MessageBox::No,
                    MessageBox::No);
                if (result == MessageBox::No) {
                    continue;
                }
            }
            const double megabytes = info.size() / (1024.0 * 1024.0);
            if (megabytes > 5.0) {
                auto result = MessageBox::question(
                    m_dbWidget,
                    tr("Confirm Attachment"),
                    tr("%1 is a big file (%2 MB).\nYour database may get very large and reduce performance.\n\n"
                       "Are you sure to add this file?")
                        .arg(info.fileName(), QString::number(megabytes, 'f', 1)),
                    MessageBox::Yes | MessageBox::No,
                    MessageBox::No);
                if (result == MessageBox::No) {
                    continue;
                }
            }
            QFile file(fileName);
            QByteArray data;
            if (file.open(QIODevice::ReadOnly) && Tools::readAllFromDevice(&file, data)) {
                m_attachments->set(info.fileName(), data);
            } else {
                errors << QStringLiteral("%1 - %2").arg(info.fileName(), file.errorString());
            }
        }
        if (!errors.isEmpty()) {
            MessageBox::warning(
                m_dbWidget,
                tr("Attachments"),
                tr("Unable to open file(s):\n%1", "", errors.size()).arg(errors.join(QLatin1Char('\n'))));
        }
        setModified(true);
        emit attachmentsChanged();
    }

    void QuickEntryEditor::saveAttachment(const QString& name)
    {
        if (!m_dbWidget || !m_attachments->hasKey(name)) {
            return;
        }
        // Same as EntryAttachmentsWidget::saveSelectedAttachments() for one attachment
        const auto dirPath = fileDialog()->getExistingDirectory(
            m_dbWidget, tr("Save attachments"), FileDialog::getLastDir("attachments"));
        if (dirPath.isEmpty()) {
            return;
        }
        FileDialog::saveLastDir("attachments", dirPath);
        QString fileName = name;
        fileName.remove(QRegularExpression(QStringLiteral("[/\\\\]")));
        const auto path = QDir(dirPath).absoluteFilePath(fileName);
        if (QFileInfo::exists(path)) {
            auto result = MessageBox::question(
                m_dbWidget,
                tr("Confirm overwrite"),
                tr("Are you sure you want to overwrite the existing file \"%1\" with the attachment?").arg(fileName),
                MessageBox::Overwrite | MessageBox::Cancel,
                MessageBox::Cancel);
            if (result != MessageBox::Overwrite) {
                return;
            }
        }
        QFile file(path);
        const auto data = m_attachments->value(name);
        const bool ok = file.open(QIODevice::WriteOnly) && file.setPermissions(QFile::ReadUser | QFile::WriteUser)
                        && file.write(data) == data.size();
        if (!ok) {
            MessageBox::warning(
                m_dbWidget, tr("Attachments"), tr("Unable to save attachments:\n%1").arg(file.errorString()));
        }
    }

    void QuickEntryEditor::openAttachment(const QString& name)
    {
        QString errorMessage;
        if (m_attachments->hasKey(name) && !m_attachments->openAttachment(name, &errorMessage)) {
            MessageBox::warning(m_dbWidget, tr("Attachments"), tr("Unable to open attachment:\n%1").arg(errorMessage));
        }
    }

    bool QuickEntryEditor::renameAttachment(const QString& name, const QString& newName)
    {
        const auto trimmed = newName.trimmed();
        if (!m_attachments->hasKey(name) || trimmed.isEmpty() || trimmed == name) {
            return trimmed == name;
        }
        if (m_attachments->hasKey(trimmed)) {
            setError(tr("There is already an attachment named \"%1\".").arg(trimmed));
            return false;
        }
        m_attachments->rename(name, trimmed);
        setError({});
        setModified(true);
        emit attachmentsChanged();
        return true;
    }

    void QuickEntryEditor::removeAttachment(const QString& name)
    {
        if (!m_attachments->hasKey(name)) {
            return;
        }
        auto result = MessageBox::question(m_dbWidget,
                                           tr("Confirm remove"),
                                           tr("Are you sure you want to remove %n attachment(s)?", "", 1),
                                           MessageBox::Remove | MessageBox::Cancel,
                                           MessageBox::Cancel);
        if (result == MessageBox::Remove) {
            m_attachments->remove(name);
            setModified(true);
            emit attachmentsChanged();
        }
    }

    void QuickEntryEditor::restoreHistory(int index)
    {
        if (!m_entry || index < 0 || index >= m_entry->historyItems().size()) {
            return;
        }
        // Like EditEntryWidget::restoreHistoryEntry(): load the values; they are committed by Save
        loadFrom(m_entry->historyItems().at(index));
        setModified(true);
    }

    void QuickEntryEditor::deleteHistory(int index)
    {
        if (!m_entry || index < 0 || index >= m_entry->historyItems().size()) {
            return;
        }
        auto item = m_entry->historyItems().at(index);
        if (!m_deletedHistory.contains(item)) {
            m_deletedHistory << item;
            if (m_source == item) {
                loadFrom(m_entry);
            }
            setModified(true);
            emit historyChanged();
        }
    }

    void QuickEntryEditor::deleteAllHistory()
    {
        if (!m_entry || m_entry->historyItems().isEmpty()) {
            return;
        }
        auto result = MessageBox::question(m_dbWidget,
                                           tr("Delete history?"),
                                           tr("All previous versions of this entry will be deleted when you save."),
                                           MessageBox::Delete | MessageBox::Cancel,
                                           MessageBox::Cancel);
        if (result != MessageBox::Delete) {
            return;
        }
        for (auto item : m_entry->historyItems()) {
            if (!m_deletedHistory.contains(item)) {
                m_deletedHistory << item;
            }
        }
        if (m_source != m_entry) {
            loadFrom(m_entry);
        }
        setModified(true);
        emit historyChanged();
    }

    bool QuickEntryEditor::hasTotp() const
    {
        return m_entry && m_entry->hasTotp();
    }

    bool QuickEntryEditor::modified() const
    {
        return m_modified;
    }

    void QuickEntryEditor::setModified(bool modified)
    {
        if (m_modified != modified) {
            m_modified = modified;
            emit modifiedChanged();
        }
    }

    QString QuickEntryEditor::error() const
    {
        return m_error;
    }

    void QuickEntryEditor::setError(const QString& error)
    {
        if (m_error != error) {
            m_error = error;
            emit errorChanged();
        }
    }

    void QuickEntryEditor::fillPassword(QQuickItem* input) const
    {
        if (input && m_source) {
            input->setProperty(TextProperty, m_source->password());
        }
    }

    void QuickEntryEditor::fillField(int index, QQuickItem* input) const
    {
        if (input && m_source && index >= 0 && index < m_fieldKeys.size()) {
            input->setProperty(TextProperty, m_source->attributes()->value(m_fieldKeys.at(index)));
        }
    }

    void QuickEntryEditor::generatePassword(QQuickItem* input)
    {
        if (!m_dbWidget || !input) {
            return;
        }
        // The existing generator (algorithm and settings unchanged), styled like the rest of the Modern UI
        auto generator = PasswordGeneratorWidget::popupGenerator(m_dbWidget);
        stylePasswordGenerator(generator, Theme::current(), false);
        QPointer<QQuickItem> target(input);
        connect(generator, &PasswordGeneratorWidget::appliedPassword, this, [this, target](const QString& password) {
            if (target) {
                target->setProperty(TextProperty, password);
                setModified(true);
                emit passwordGenerated();
            }
        });
    }

    int QuickEntryEditor::passwordQuality(QQuickItem* input) const
    {
        const auto password = input ? input->property(TextProperty).toString() : QString();
        if (password.isEmpty()) {
            return -1;
        }
        return static_cast<int>(PasswordHealth(password).quality());
    }

    bool QuickEntryEditor::save(const QVariantMap& form)
    {
        if (!m_dbWidget || (!m_create && !m_entry) || (m_create && !m_parent)) {
            // The entry or its group was removed meanwhile (e.g. by a merge or another action)
            setError(tr("This entry no longer exists. Your changes could not be saved."));
            return false;
        }

        // Custom fields: names must be unique, non-empty and not reserved
        struct Field
        {
            QString name;
            QString value;
            bool protect;
        };
        QList<Field> fields;
        QStringList names;
        for (const auto& item : form.value(QStringLiteral("fields")).toList()) {
            const auto map = item.toMap();
            const auto name = singleLine(map.value(QStringLiteral("name")).toString()).trimmed();
            if (name.isEmpty()) {
                setError(tr("Every custom field needs a name."));
                return false;
            }
            if (EntryAttributes::isDefaultAttribute(name)) {
                setError(tr("\"%1\" is a reserved field name.").arg(name));
                return false;
            }
            if (names.contains(name) || m_preservedKeys.contains(name) || isPreservedKey(name)) {
                setError(tr("There is already a field named \"%1\".").arg(name));
                return false;
            }
            names << name;
            fields.append(
                {name, inputText(map.value(QStringLiteral("input"))), map.value(QStringLiteral("protected")).toBool()});
        }

        const bool expires = form.value(QStringLiteral("expires")).toBool();
        const auto expiryDate = QDate::fromString(form.value(QStringLiteral("expiry")).toString(), DateFormat);
        if (expires && !expiryDate.isValid()) {
            setError(tr("Enter the expiry date as YYYY-MM-DD."));
            return false;
        }

        auto apply = [&](Entry* entry) {
            entry->setTitle(singleLine(form.value(QStringLiteral("title")).toString()));
            entry->setUsername(singleLine(form.value(QStringLiteral("username")).toString()));
            entry->setUrl(singleLine(form.value(QStringLiteral("url")).toString()));
            entry->setPassword(inputText(form.value(QStringLiteral("password"))));
            entry->setNotes(form.value(QStringLiteral("notes")).toString());
            QStringList tags;
            for (const auto& tag : form.value(QStringLiteral("tags")).toStringList()) {
                if (!tag.trimmed().isEmpty() && !tags.contains(tag.trimmed())) {
                    tags << tag.trimmed();
                }
            }
            entry->setTags(tags.join(QStringLiteral(";")));
            entry->setExpires(expires);
            if (expires) {
                entry->setExpiryTime(QDateTime(expiryDate, QTime(23, 59)).toUTC());
            }

            // Custom attributes: edited fields plus preserved keys, committed in one step
            EntryAttributes custom;
            for (const auto& key : asConst(m_preservedKeys)) {
                custom.set(key, entry->attributes()->value(key), entry->attributes()->isProtected(key));
            }
            for (const auto& field : asConst(fields)) {
                custom.set(field.name, field.value, field.protect);
            }
            if (entry->attributes()->areCustomKeysDifferent(&custom)) {
                entry->attributes()->copyCustomKeysFrom(&custom);
            }

            entry->attachments()->copyDataFrom(m_attachments.data());

            // Icon (as EditEntryWidget::updateEntryData)
            const auto iconUuid = Tools::hexToUuid(form.value(QStringLiteral("iconUuid")).toString());
            const int iconNumber = form.value(QStringLiteral("iconNumber"), Entry::DefaultIconNumber).toInt();
            auto db = m_dbWidget->database();
            if (!iconUuid.isNull() && db && db->metadata()->hasCustomIcon(iconUuid)) {
                entry->setIcon(iconUuid);
            } else {
                entry->setIcon(iconNumber >= 0 ? iconNumber : Entry::DefaultIconNumber);
            }

            // Auto-Type
            if (form.contains(QStringLiteral("autoTypeEnabled"))) {
                entry->setAutoTypeEnabled(form.value(QStringLiteral("autoTypeEnabled")).toBool());
                entry->setDefaultAutoTypeSequence(form.value(QStringLiteral("customSequence")).toBool()
                                                      ? form.value(QStringLiteral("sequence")).toString()
                                                      : QString());
                AutoTypeAssociations associations;
                for (const auto& item : form.value(QStringLiteral("associations")).toList()) {
                    const auto map = item.toMap();
                    associations.add({singleLine(map.value(QStringLiteral("window")).toString()).trimmed(),
                                      map.value(QStringLiteral("sequence")).toString()});
                }
                associations.removeEmpty();
                entry->autoTypeAssociations()->copyDataFrom(&associations);
            }

            // Browser integration (as EditEntryWidget::updateBrowser): options set by the group are not stored
            const auto browser = form.value(QStringLiteral("browser")).toMap();
            for (const auto& option : browserOptionList()) {
                const bool inherited =
                    m_parent ? m_parent->resolveCustomDataTriState(option.key) == Group::Inherit : true;
                if (!inherited || !browser.contains(option.key)) {
                    continue;
                }
                const bool value = browser.value(option.key).toBool();
                if (!entry->customData()->contains(option.key) && !value) {
                    continue;
                }
                entry->customData()->set(option.key, value ? TRUE_STR : FALSE_STR);
            }

            const bool exclude = form.value(QStringLiteral("excludeFromReports")).toBool();
            if (entry->excludeFromReports() != exclude) {
                entry->setExcludeFromReports(exclude);
            }
        };

        // History deletions first, so that they do not create a history item on their own
        if (!m_create && !m_deletedHistory.isEmpty()) {
            m_entry->removeHistoryItems(m_deletedHistory);
            m_deletedHistory.clear();
        }

        if (m_create) {
            auto entry = new Entry();
            entry->setUuid(QUuid::createUuid());
            m_parent->applyGroupIconOnCreateTo(entry);
            apply(entry);
            entry->setGroup(m_parent);
            m_entry = entry;
            m_create = false;
        } else {
            m_entry->beginUpdate();
            apply(m_entry);
            m_entry->endUpdate();
        }
        setError({});
        setModified(false);
        emit finished(m_entry);
        return true;
    }

    void QuickEntryEditor::cancel()
    {
        if (m_modified) {
            auto result = MessageBox::question(m_dbWidget,
                                               tr("Discard changes?"),
                                               tr("You have unsaved changes to this entry."),
                                               MessageBox::Discard | MessageBox::Cancel,
                                               MessageBox::Cancel);
            if (result == MessageBox::Cancel) {
                return;
            }
        }
        setModified(false);
        emit finished(nullptr);
    }

    void QuickEntryEditor::moreOptions(const QVariantMap& form)
    {
        if ((m_modified || m_create) && !save(form)) {
            return;
        }
        if (m_entry) {
            emit moreOptionsRequested(m_entry);
        }
    }
} // namespace ModernUI
