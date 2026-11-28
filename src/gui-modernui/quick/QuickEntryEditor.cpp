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
#include "QuickSession.h"

#include <QColorDialog>
#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QProcessEnvironment>
#include <QQuickItem>
#include <QRegularExpression>
#include <QSysInfo>
#include <QTimer>

#include "config-keepassx.h"

#include "core/AutoTypeAssociations.h"
#include "core/Base32.h"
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
#include "gui-modernui/quick/QuickMessageBox.h"
#include "gui/Clipboard.h"
#include "gui/DatabaseWidget.h"
#include "gui/FileDialog.h"
#include "gui/MessageBox.h"

#ifdef KPXC_FEATURE_BROWSER
#include "browser/BrowserService.h"
#endif
#ifdef KPXC_FEATURE_SSHAGENT
#include "sshagent/KeeAgentSettings.h"
#include "sshagent/OpenSSHKey.h"
#include "sshagent/OpenSSHKeyGen.h"
#include "sshagent/SSHAgent.h"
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

        QString formatTime(const QDateTime& time)
        {
            return QLocale().toString(time.toLocalTime(), QLocale::ShortFormat);
        }

        bool isTotpAttribute(const QString& key)
        {
            return key == Totp::ATTRIBUTE_OTP || key == Totp::ATTRIBUTE_SEED || key == Totp::ATTRIBUTE_SETTINGS;
        }

#ifdef KPXC_FEATURE_SSHAGENT
        const QString KeeAgentAttachment = QStringLiteral("KeeAgent.settings");

        // As EditEntryWidget::toKeeAgentSettings()
        void applySshSettings(KeeAgentSettings& settings, const QVariantMap& ssh)
        {
            settings.setAddAtDatabaseOpen(ssh.value(QStringLiteral("addAtOpen")).toBool());
            settings.setRemoveAtDatabaseClose(ssh.value(QStringLiteral("removeAtClose")).toBool());
            settings.setUseConfirmConstraintWhenAdding(ssh.value(QStringLiteral("confirm")).toBool());
            settings.setUseLifetimeConstraintWhenAdding(ssh.value(QStringLiteral("useLifetime")).toBool());
            settings.setLifetimeConstraintDuration(ssh.value(QStringLiteral("lifetime"), 600).toInt());
            settings.setSelectedType(ssh.value(QStringLiteral("type")).toString() == QStringLiteral("attachment")
                                         ? QStringLiteral("attachment")
                                         : QStringLiteral("file"));
            settings.setAttachmentName(ssh.value(QStringLiteral("attachment")).toString());
            settings.setFileName(ssh.value(QStringLiteral("file")).toString());
            // Not used by KeePassXC; set for compatibility as the standard editor does
            settings.setAllowUseOfSshKey(settings.addAtDatabaseOpen() || settings.removeAtDatabaseClose());
        }
#endif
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
            // keys(), not customKeys(): customKeys() leaves out the passkey attributes, which must be preserved
            for (const auto& key : entry->attributes()->keys()) {
                if (!EntryAttributes::isDefaultAttribute(key) && isPreservedKey(key)) {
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
        m_concealedValues.clear();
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
        emit sshSettingsChanged();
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
            list << QVariantMap{
                {QStringLiteral("name"), key},
                {QStringLiteral("protected"), m_source && m_source->attributes()->isProtected(key)},
                {QStringLiteral("hasValue"), m_source && !m_source->attributes()->value(key).isEmpty()}};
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
        // Closed while one of the dialogs below was open (lock, reload, another page): stop there
        SessionCall call(this);
        if (!m_dbWidget) {
            return;
        }
        // Same checks as EntryAttachmentsWidget::insertAttachments()
        const auto fileNames =
            fileDialog()->getOpenFileNames(m_dbWidget, tr("Select files"), FileDialog::getLastDir("attachments"));
        if (call.abandoned()) {
            return;
        }
        if (fileNames.isEmpty()) {
            return;
        }
        FileDialog::saveLastDir("attachments", fileNames.first());
        QStringList errors;
        for (const auto& fileName : fileNames) {
            const QFileInfo info(fileName);
            if (m_attachments->hasKey(info.fileName())) {
                auto result = QuickMessageBox::question(
                    m_dbWidget,
                    tr("Confirm Overwrite Attachment"),
                    tr("Attachment \"%1\" already exists. \nWould you like to overwrite the existing attachment?")
                        .arg(info.fileName()),
                    MessageBox::Overwrite | MessageBox::No,
                    MessageBox::No);
                if (call.abandoned()) {
                    return;
                }
                if (result == MessageBox::No) {
                    continue;
                }
            }
            const double megabytes = info.size() / (1024.0 * 1024.0);
            if (megabytes > 5.0) {
                auto result = QuickMessageBox::question(
                    m_dbWidget,
                    tr("Confirm Attachment"),
                    tr("%1 is a big file (%2 MB).\nYour database may get very large and reduce performance.\n\n"
                       "Are you sure to add this file?")
                        .arg(info.fileName(), QString::number(megabytes, 'f', 1)),
                    MessageBox::Yes | MessageBox::No,
                    MessageBox::No);
                if (call.abandoned()) {
                    return;
                }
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
            QuickMessageBox::warning(
                m_dbWidget,
                tr("Attachments"),
                tr("Unable to open file(s):\n%1", "", errors.size()).arg(errors.join(QLatin1Char('\n'))));
            if (call.abandoned()) {
                return;
            }
        }
        setModified(true);
        emit attachmentsChanged();
    }

    void QuickEntryEditor::saveAttachment(const QString& name)
    {
        // Closed while one of the dialogs below was open (lock, reload, another page): stop there
        SessionCall call(this);
        if (!m_dbWidget || !m_attachments->hasKey(name)) {
            return;
        }
        // Same as EntryAttachmentsWidget::saveSelectedAttachments() for one attachment
        const auto dirPath = fileDialog()->getExistingDirectory(
            m_dbWidget, tr("Save attachments"), FileDialog::getLastDir("attachments"));
        if (call.abandoned()) {
            return;
        }
        if (dirPath.isEmpty()) {
            return;
        }
        FileDialog::saveLastDir("attachments", dirPath);
        QString fileName = name;
        fileName.remove(QRegularExpression(QStringLiteral("[/\\\\]")));
        const auto path = QDir(dirPath).absoluteFilePath(fileName);
        if (QFileInfo::exists(path)) {
            auto result = QuickMessageBox::question(
                m_dbWidget,
                tr("Confirm overwrite"),
                tr("Are you sure you want to overwrite the existing file \"%1\" with the attachment?").arg(fileName),
                MessageBox::Overwrite | MessageBox::Cancel,
                MessageBox::Cancel);
            if (call.abandoned()) {
                return;
            }
            if (result != MessageBox::Overwrite) {
                return;
            }
        }
        QFile file(path);
        const auto data = m_attachments->value(name);
        const bool ok = file.open(QIODevice::WriteOnly) && file.setPermissions(QFile::ReadUser | QFile::WriteUser)
                        && file.write(data) == data.size();
        if (!ok) {
            QuickMessageBox::warning(
                m_dbWidget, tr("Attachments"), tr("Unable to save attachments:\n%1").arg(file.errorString()));
            if (call.abandoned()) {
                return;
            }
        }
    }

    void QuickEntryEditor::openAttachment(const QString& name)
    {
        // Closed while one of the dialogs below was open (lock, reload, another page): stop there
        SessionCall call(this);
        QString errorMessage;
        if (m_attachments->hasKey(name) && !m_attachments->openAttachment(name, &errorMessage)) {
            QuickMessageBox::warning(
                m_dbWidget, tr("Attachments"), tr("Unable to open attachment:\n%1").arg(errorMessage));
            if (call.abandoned()) {
                return;
            }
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
        // Closed while one of the dialogs below was open (lock, reload, another page): stop there
        SessionCall call(this);
        if (!m_attachments->hasKey(name)) {
            return;
        }
        auto result = QuickMessageBox::question(m_dbWidget,
                                                tr("Confirm remove"),
                                                tr("Are you sure you want to remove %n attachment(s)?", "", 1),
                                                MessageBox::Remove | MessageBox::Cancel,
                                                MessageBox::Cancel);
        if (call.abandoned()) {
            return;
        }
        if (result == MessageBox::Remove) {
            m_attachments->remove(name);
            setModified(true);
            emit attachmentsChanged();
#ifdef KPXC_FEATURE_SSHAGENT
            // Removing the settings attachment by hand resets the SSH agent settings (as the standard editor)
            if (name == KeeAgentAttachment) {
                emit sshSettingsChanged();
            }
#endif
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
        // Closed while one of the dialogs below was open (lock, reload, another page): stop there
        SessionCall call(this);
        if (!m_entry || m_entry->historyItems().isEmpty()) {
            return;
        }
        auto result =
            QuickMessageBox::question(m_dbWidget,
                                      tr("Delete history?"),
                                      tr("All previous versions of this entry will be deleted when you save."),
                                      MessageBox::Delete | MessageBox::Cancel,
                                      MessageBox::Cancel);
        if (call.abandoned()) {
            return;
        }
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

    // ---- SSH agent

    bool QuickEntryEditor::sshAvailable() const
    {
#ifdef KPXC_FEATURE_SSHAGENT
        return sshAgent()->isEnabled();
#else
        return false;
#endif
    }

    bool QuickEntryEditor::sshAgentRunning() const
    {
#ifdef KPXC_FEATURE_SSHAGENT
        return sshAgent()->isEnabled() && sshAgent()->isAgentRunning();
#else
        return false;
#endif
    }

    QVariantMap QuickEntryEditor::sshSettings() const
    {
        QVariantMap map;
#ifdef KPXC_FEATURE_SSHAGENT
        KeeAgentSettings settings;
        if (m_attachments->hasKey(KeeAgentAttachment)) {
            settings.fromXml(m_attachments->value(KeeAgentAttachment));
        }
        map = {{QStringLiteral("addAtOpen"), settings.addAtDatabaseOpen()},
               {QStringLiteral("removeAtClose"), settings.removeAtDatabaseClose()},
               {QStringLiteral("confirm"), settings.useConfirmConstraintWhenAdding()},
               {QStringLiteral("useLifetime"), settings.useLifetimeConstraintWhenAdding()},
               {QStringLiteral("lifetime"), settings.lifetimeConstraintDuration()},
               {QStringLiteral("type"), settings.selectedType()},
               {QStringLiteral("attachment"), settings.attachmentName()},
               {QStringLiteral("file"), settings.fileName()}};
#endif
        return map;
    }

    QString QuickEntryEditor::sshDefaultComment() const
    {
        // As OpenSSHKeyGenDialog (user@host), without a network lookup
        return QStringLiteral("%1@%2").arg(QProcessEnvironment::systemEnvironment().value(QStringLiteral("USER")),
                                           QSysInfo::machineHostName());
    }

    bool QuickEntryEditor::openSshKey(const QVariantMap& ssh,
                                      const QString& username,
                                      QQuickItem* password,
                                      bool decrypt,
                                      OpenSSHKey& key)
    {
#ifdef KPXC_FEATURE_SSHAGENT
        KeeAgentSettings settings;
        applySshSettings(settings, ssh);
        if (!settings.keyConfigured()) {
            return false;
        }
        auto db = m_dbWidget ? m_dbWidget->database() : QSharedPointer<Database>();
        // The password is read from its input here and passed on; it is not kept
        if (!settings.toOpenSSHKey(username,
                                   password ? password->property(TextProperty).toString() : QString(),
                                   db ? db->filePath() : QString(),
                                   m_attachments.data(),
                                   key,
                                   decrypt)) {
            setError(settings.errorString());
            return false;
        }
        return true;
#else
        Q_UNUSED(ssh)
        Q_UNUSED(username)
        Q_UNUSED(password)
        Q_UNUSED(decrypt)
        Q_UNUSED(key)
        return false;
#endif
    }

    QVariantMap
    QuickEntryEditor::sshKeyInfo(const QVariantMap& ssh, const QString& username, QQuickItem* password, bool decrypt)
    {
        QVariantMap info;
#ifdef KPXC_FEATURE_SSHAGENT
        OpenSSHKey key;
        if (!openSshKey(ssh, username, password, decrypt, key)) {
            if (decrypt) {
                setError(tr("Failed to decrypt SSH key, ensure password is correct."));
            }
            return info;
        }
        setError({});
        if (!key.fingerprint().isEmpty()) {
            info.insert(QStringLiteral("fingerprint"),
                        key.fingerprint(QCryptographicHash::Md5) + QLatin1Char('\n')
                            + key.fingerprint(QCryptographicHash::Sha256));
        }
        info.insert(QStringLiteral("comment"), key.comment());
        info.insert(QStringLiteral("publicKey"), key.publicKey());
        info.insert(QStringLiteral("encrypted"), key.encrypted() && !decrypt);
        if (sshAgentRunning()) {
            // As EditEntryWidget::updateSSHAgentKeyInfo()
            sshAgent()->setAutoRemoveOnLock(key, ssh.value(QStringLiteral("removeAtClose")).toBool());
        }
#else
        Q_UNUSED(ssh)
        Q_UNUSED(username)
        Q_UNUSED(password)
        Q_UNUSED(decrypt)
#endif
        return info;
    }

    bool QuickEntryEditor::addKeyToAgent(const QVariantMap& ssh, const QString& username, QQuickItem* password)
    {
#ifdef KPXC_FEATURE_SSHAGENT
        OpenSSHKey key;
        auto db = m_dbWidget ? m_dbWidget->database() : QSharedPointer<Database>();
        if (!db || !openSshKey(ssh, username, password, true, key)) {
            return false;
        }
        KeeAgentSettings settings;
        applySshSettings(settings, ssh);
        if (!sshAgent()->addIdentity(key, settings, db->uuid())) {
            setError(sshAgent()->errorString());
            return false;
        }
        setError({});
        return true;
#else
        Q_UNUSED(ssh)
        Q_UNUSED(username)
        Q_UNUSED(password)
        return false;
#endif
    }

    bool QuickEntryEditor::removeKeyFromAgent(const QVariantMap& ssh, const QString& username, QQuickItem* password)
    {
#ifdef KPXC_FEATURE_SSHAGENT
        OpenSSHKey key;
        if (!openSshKey(ssh, username, password, false, key)) {
            return false;
        }
        if (!sshAgent()->removeIdentity(key)) {
            setError(sshAgent()->errorString());
            return false;
        }
        setError({});
        return true;
#else
        Q_UNUSED(ssh)
        Q_UNUSED(username)
        Q_UNUSED(password)
        return false;
#endif
    }

    bool QuickEntryEditor::clearAgent()
    {
#ifdef KPXC_FEATURE_SSHAGENT
        if (!sshAgent()->clearAllAgentIdentities()) {
            setError(sshAgent()->errorString());
            return false;
        }
        setError({});
        return true;
#else
        return false;
#endif
    }

    QString QuickEntryEditor::browsePrivateKey()
    {
        // Closed while one of the dialogs below was open (lock, reload, another page): stop there
        SessionCall call(this);
        if (!m_dbWidget) {
            return {};
        }
        auto fileName =
            fileDialog()->getOpenFileName(m_dbWidget, tr("Select private key"), FileDialog::getLastDir("sshagent"));
        if (call.abandoned()) {
            return {};
        }
        if (!fileName.isEmpty()) {
            FileDialog::saveLastDir("sshagent", fileName);
            setModified(true);
        }
        return fileName;
    }

    QString QuickEntryEditor::generateSshKey(const QString& type, int bits, const QString& comment)
    {
#ifdef KPXC_FEATURE_SSHAGENT
        // As OpenSSHKeyGenDialog::accept() and EditEntryWidget::generatePrivateKey(); the key goes into the
        // attachments being edited (committed on save), never into QML
        OpenSSHKey key;
        bool ok = false;
        if (type == QStringLiteral("Ed25519")) {
            ok = OpenSSHKeyGen::generateEd25519(key);
        } else if (type == QStringLiteral("RSA") && (bits == 2048 || bits == 3072 || bits == 4096)) {
            ok = OpenSSHKeyGen::generateRSA(key, bits);
        } else if (type == QStringLiteral("ECDSA") && (bits == 256 || bits == 384 || bits == 521)) {
            ok = OpenSSHKeyGen::generateECDSA(key, bits);
        }
        if (!ok) {
            setError(tr("The SSH key could not be generated."));
            return {};
        }
        key.setComment(comment);

        QString keyPrefix = key.type();
        if (keyPrefix.startsWith(QStringLiteral("ecdsa"))) {
            keyPrefix = QStringLiteral("id_ecdsa");
        } else {
            keyPrefix.replace(QStringLiteral("ssh-"), QStringLiteral("id_"));
        }
        for (int i = 0; i < 10; ++i) {
            QString keyName = keyPrefix;
            if (i > 0) {
                keyName += QStringLiteral(".") + QString::number(i);
            }
            if (!m_attachments->hasKey(keyName)) {
                m_attachments->set(keyName, key.privateKey().toUtf8());
                setError({});
                setModified(true);
                emit attachmentsChanged();
                return keyName;
            }
        }
        setError(tr("The SSH key could not be generated."));
#else
        Q_UNUSED(type)
        Q_UNUSED(bits)
        Q_UNUSED(comment)
#endif
        return {};
    }

    void QuickEntryEditor::copyPublicKey(const QString& publicKey)
    {
        if (!publicKey.isEmpty()) {
            clipboard()->setText(publicKey);
        }
    }

    // ---- Colors, properties and plugin data

    QString QuickEntryEditor::foregroundColor() const
    {
        return m_source ? m_source->foregroundColor() : QString();
    }

    QString QuickEntryEditor::backgroundColor() const
    {
        return m_source ? m_source->backgroundColor() : QString();
    }

    QString QuickEntryEditor::pickColor(const QString& current)
    {
        // Closed while one of the dialogs below was open (lock, reload, another page): stop there
        SessionCall call(this);
        const auto color = QColorDialog::getColor(QColor(current), m_dbWidget);
        if (call.abandoned()) {
            return {};
        }
        if (!color.isValid()) {
            return current;
        }
        setModified(true);
        return color.name();
    }

    QString QuickEntryEditor::uuid() const
    {
        return m_entry ? Tools::uuidToHex(m_entry->uuid()) : QString();
    }

    QString QuickEntryEditor::created() const
    {
        return m_entry ? formatTime(m_entry->timeInfo().creationTime()) : QString();
    }

    QString QuickEntryEditor::lastModified() const
    {
        return m_source ? formatTime(m_source->timeInfo().lastModificationTime()) : QString();
    }

    QString QuickEntryEditor::lastAccessed() const
    {
        return m_entry ? formatTime(m_entry->timeInfo().lastAccessTime()) : QString();
    }

    QVariantList QuickEntryEditor::customData() const
    {
        QVariantList list;
        if (m_entry) {
            for (const auto& key : m_entry->customData()->keys()) {
                if (!m_removedCustomData.contains(key)) {
                    list << QVariantMap{{QStringLiteral("key"), key},
                                        {QStringLiteral("value"), m_entry->customData()->value(key)}};
                }
            }
        }
        return list;
    }

    void QuickEntryEditor::removeCustomData(const QString& key)
    {
        // Closed while one of the dialogs below was open (lock, reload, another page): stop there
        SessionCall call(this);
        if (!m_entry || !m_entry->customData()->contains(key) || m_removedCustomData.contains(key)) {
            return;
        }
        // Same confirmation as EditWidgetProperties::removeSelectedPluginData()
        auto result = QuickMessageBox::question(m_dbWidget,
                                                tr("Delete plugin data?"),
                                                tr("Do you really want to delete the selected plugin data?\n"
                                                   "This may cause the affected plugins to malfunction."),
                                                MessageBox::Delete | MessageBox::Cancel,
                                                MessageBox::Cancel);
        if (call.abandoned()) {
            return;
        }
        if (result == MessageBox::Delete) {
            m_removedCustomData << key;
            setModified(true);
            emit customDataChanged();
        }
    }

    // ---- Passkey

    bool QuickEntryEditor::passkeysAvailable() const
    {
#ifdef KPXC_FEATURE_BROWSER
        return true;
#else
        return false;
#endif
    }

    bool QuickEntryEditor::hasPasskey() const
    {
        return m_entry && !m_removePasskey && m_entry->hasPasskey();
    }

    QString QuickEntryEditor::passkeyRelyingParty() const
    {
        return hasPasskey() ? m_entry->attributes()->value(EntryAttributes::KPEX_PASSKEY_RELYING_PARTY) : QString();
    }

    QString QuickEntryEditor::passkeyUsername() const
    {
        return hasPasskey() ? m_entry->attributes()->value(EntryAttributes::KPEX_PASSKEY_USERNAME) : QString();
    }

    void QuickEntryEditor::removePasskey()
    {
        // Closed while one of the dialogs below was open (lock, reload, another page): stop there
        SessionCall call(this);
        if (!hasPasskey()) {
            return;
        }
        // Same confirmation as DatabaseWidget::removePasskeyFromEntry(); applied on save
        auto result = QuickMessageBox::question(m_dbWidget,
                                                tr("Remove passkey from entry"),
                                                tr("Do you want to remove the passkey from this entry?"),
                                                MessageBox::Remove | MessageBox::Cancel);
        if (call.abandoned()) {
            return;
        }
        if (result == MessageBox::Remove) {
            m_removePasskey = true;
            setModified(true);
            emit passkeyChanged();
        }
    }

    void QuickEntryEditor::importPasskey(const QVariantMap& form)
    {
#ifdef KPXC_FEATURE_BROWSER
        QPointer<DatabaseWidget> dbWidget = m_dbWidget;
        if (m_modified || m_create) {
            if (!save(form)) {
                return;
            }
        } else if (m_entry) {
            emit finished(m_entry);
        } else {
            return;
        }
        // The editor is closed and the entry selected; the existing importer works on the selected entry
        QTimer::singleShot(0, dbWidget, [dbWidget] {
            if (dbWidget) {
                dbWidget->showImportPasskeyDialog(true);
            }
        });
#else
        Q_UNUSED(form)
#endif
    }

    // ---- One-time password

    QString QuickEntryEditor::totpType() const
    {
        const auto settings = m_entry ? m_entry->totpSettings() : QSharedPointer<Totp::Settings>();
        if (!settings) {
            return QStringLiteral("default");
        }
        if (settings->encoder.shortName == Totp::STEAM_SHORTNAME) {
            return QStringLiteral("steam");
        }
        return Totp::hasCustomSettings(settings) ? QStringLiteral("custom") : QStringLiteral("default");
    }

    int QuickEntryEditor::totpDigits() const
    {
        const auto settings = m_entry ? m_entry->totpSettings() : QSharedPointer<Totp::Settings>();
        return settings && totpType() == QStringLiteral("custom") ? static_cast<int>(settings->digits)
                                                                  : static_cast<int>(Totp::DEFAULT_DIGITS);
    }

    int QuickEntryEditor::totpStep() const
    {
        const auto settings = m_entry ? m_entry->totpSettings() : QSharedPointer<Totp::Settings>();
        return static_cast<int>(settings ? settings->step : Totp::DEFAULT_STEP);
    }

    int QuickEntryEditor::totpAlgorithm() const
    {
        const auto settings = m_entry ? m_entry->totpSettings() : QSharedPointer<Totp::Settings>();
        return static_cast<int>(settings ? settings->algorithm : Totp::DEFAULT_ALGORITHM);
    }

    QString QuickEntryEditor::totpWarning() const
    {
        const auto settings = m_entry ? m_entry->totpSettings() : QSharedPointer<Totp::Settings>();
        return settings ? Totp::checkValidSettings(settings) : QString();
    }

    QVariantList QuickEntryEditor::totpAlgorithms() const
    {
        QVariantList list;
        for (const auto& item : Totp::supportedAlgorithms()) {
            list << QVariantMap{{QStringLiteral("value"), QString::number(static_cast<int>(item.second))},
                                {QStringLiteral("label"), item.first}};
        }
        return list;
    }

    void QuickEntryEditor::fillTotpSecret(QQuickItem* input) const
    {
        const auto settings = m_entry ? m_entry->totpSettings() : QSharedPointer<Totp::Settings>();
        if (input && settings) {
            auto key = settings->key;
            input->setProperty(TextProperty, key.remove(QLatin1Char('=')));
        }
    }

    bool QuickEntryEditor::confirmRemoveAttribute()
    {
        // Closed while one of the dialogs below was open (lock, reload, another page): stop there
        SessionCall call(this);
        auto result = QuickMessageBox::question(m_dbWidget,
                                                tr("Confirm Removal"),
                                                tr("Are you sure you want to remove this attribute?"),
                                                MessageBox::Remove | MessageBox::Cancel,
                                                MessageBox::Cancel);
        if (call.abandoned()) {
            return {};
        }
        return result == MessageBox::Remove;
    }

    bool QuickEntryEditor::confirmRemoveTotp()
    {
        // Closed while one of the dialogs below was open (lock, reload, another page): stop there
        SessionCall call(this);
        auto answer = QuickMessageBox::question(m_dbWidget,
                                                tr("Confirm Remove TOTP Settings"),
                                                tr("Are you sure you want to delete TOTP settings for this entry?"),
                                                MessageBox::Delete | MessageBox::Cancel);
        if (call.abandoned()) {
            return {};
        }
        if (answer == MessageBox::Delete) {
            setModified(true);
            return true;
        }
        return false;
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
        if (!input || !m_source || index < 0 || index >= m_fieldKeys.size()) {
            return;
        }
        const auto key = m_fieldKeys.at(index);
        // A protected value only reaches its input through revealField()
        if (!m_source->attributes()->isProtected(key)) {
            input->setProperty(TextProperty, m_source->attributes()->value(key));
        }
    }

    void QuickEntryEditor::revealField(int index, int token, QQuickItem* input)
    {
        if (!input) {
            return;
        }
        if (m_concealedValues.contains(token)) {
            input->setProperty(TextProperty, m_concealedValues.take(token));
        } else if (m_source && index >= 0 && index < m_fieldKeys.size()) {
            input->setProperty(TextProperty, m_source->attributes()->value(m_fieldKeys.at(index)));
        }
    }

    void QuickEntryEditor::concealField(int token, QQuickItem* input)
    {
        if (!input) {
            return;
        }
        m_concealedValues.insert(token, input->property(TextProperty).toString());
        input->setProperty(TextProperty, QString());
    }

    int QuickEntryEditor::passwordQuality(QQuickItem* input) const
    {
        const auto password = input ? input->property(TextProperty).toString() : QString();
        if (password.isEmpty()) {
            return -1;
        }
        return static_cast<int>(PasswordHealth(password).quality());
    }

    // The one-time password settings the form describes, by the rules of TotpSetupDialog::saveSettings().
    // Null without an error for an empty secret (which removes the one-time password on save).
    QSharedPointer<Totp::Settings> QuickEntryEditor::totpSettingsOf(const QVariantMap& totp, QString* error) const
    {
        auto key = inputText(totp.value(QStringLiteral("input")))
                       .toUpper()
                       .remove(QLatin1Char(' '))
                       .remove(QLatin1Char('='))
                       .trimmed()
                       .toLatin1();
        if (!Base32::sanitizeInput(key).startsWith(key)) {
            *error = tr("The one-time password secret must be in Base32 format (for example JBSWY3DPEHPK3PXP).");
            return {};
        }
        if (key.isEmpty()) {
            return {};
        }
        const auto type = totp.value(QStringLiteral("type")).toString();
        QString encShortName;
        uint digits = Totp::DEFAULT_DIGITS;
        uint step = Totp::DEFAULT_STEP;
        auto algorithm = Totp::DEFAULT_ALGORITHM;
        auto format = Totp::DEFAULT_FORMAT;
        if (type == QStringLiteral("steam")) {
            digits = Totp::STEAM_DIGITS;
            encShortName = Totp::STEAM_SHORTNAME;
        } else if (type == QStringLiteral("custom")) {
            algorithm = static_cast<Totp::Algorithm>(totp.value(QStringLiteral("algorithm")).toInt());
            step = qBound(1, totp.value(QStringLiteral("step")).toInt(), 86400);
            digits = qBound(6, totp.value(QStringLiteral("digits")).toInt(), 10);
        }
        const auto existing = m_entry ? m_entry->totpSettings() : QSharedPointer<Totp::Settings>();
        if (existing) {
            format = existing->format;
            if (format == Totp::StorageFormat::LEGACY && type == QStringLiteral("custom")) {
                // Implicitly upgrade to the OTPURL format to allow for custom settings
                format = Totp::DEFAULT_FORMAT;
            }
        }
        return Totp::createSettings(key, digits, step, format, encShortName, algorithm);
    }

    // The code the secret and settings typed in the form produce right now, before anything is saved, so
    // it can be compared with the one the website expects. {code, remaining, step, error}
    QVariantMap QuickEntryEditor::totpPreview(const QVariantMap& totp) const
    {
        QVariantMap result;
        QString error;
        const auto settings = totpSettingsOf(totp, &error);
        if (!settings) {
            result.insert(QStringLiteral("error"), error.isEmpty() ? tr("Enter the secret key first.") : error);
            return result;
        }
        bool valid = false;
        const auto code = Totp::generateTotp(settings, &valid);
        if (!valid) {
            result.insert(QStringLiteral("error"), tr("This secret key does not produce a code."));
            return result;
        }
        const auto step = qMax(1u, settings->step);
        result.insert(QStringLiteral("code"), code);
        result.insert(QStringLiteral("step"), step);
        result.insert(QStringLiteral("remaining"), int(step - (Clock::currentSecondsSinceEpoch() % step)));
        return result;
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
            QString value;
            if (map.value(QStringLiteral("concealed")).toBool()) {
                // Hidden protected field: its input is empty by design. The value is the one set aside when it
                // was hidden, or the entry's own when it was never revealed.
                const int token = map.value(QStringLiteral("token"), -1).toInt();
                const int source = map.value(QStringLiteral("source"), -1).toInt();
                if (m_concealedValues.contains(token)) {
                    value = m_concealedValues.value(token);
                } else if (m_source && source >= 0 && source < m_fieldKeys.size()) {
                    value = m_source->attributes()->value(m_fieldKeys.at(source));
                }
            } else {
                auto input = qobject_cast<QQuickItem*>(map.value(QStringLiteral("input")).value<QObject*>());
                if (!input) {
                    // Never store an empty value because the form lost its input
                    setError(tr("The value of field \"%1\" could not be read. Nothing was saved.").arg(name));
                    return false;
                }
                value = input->property(TextProperty).toString();
            }
            fields.append({name, value, map.value(QStringLiteral("protected")).toBool()});
        }

        // The password is read from its input; without the input there is nothing safe to save
        auto passwordInput = qobject_cast<QQuickItem*>(form.value(QStringLiteral("password")).value<QObject*>());
        if (!passwordInput) {
            setError(tr("The password field could not be read. Nothing was saved."));
            return false;
        }

        const bool expires = form.value(QStringLiteral("expires")).toBool();
        const auto expiryDate = QDate::fromString(form.value(QStringLiteral("expiry")).toString(), DateFormat);
        if (expires && !expiryDate.isValid()) {
            setError(tr("Enter the expiry date as YYYY-MM-DD."));
            return false;
        }

        // One-time password: same rules as TotpSetupDialog::saveSettings(); an empty secret removes it
        const auto totp = form.value(QStringLiteral("totp")).toMap();
        const bool totpChanged = totp.value(QStringLiteral("changed")).toBool();
        QSharedPointer<Totp::Settings> totpSettings;
        if (totpChanged) {
            QString totpError;
            totpSettings = totpSettingsOf(totp, &totpError);
            if (!totpError.isEmpty()) {
                setError(totpError);
                return false;
            }
        }

        auto apply = [&](Entry* entry) {
            entry->setTitle(singleLine(form.value(QStringLiteral("title")).toString()));
            entry->setUsername(singleLine(form.value(QStringLiteral("username")).toString()));
            entry->setUrl(singleLine(form.value(QStringLiteral("url")).toString()));
            entry->setPassword(passwordInput->property(TextProperty).toString());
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
                if (totpChanged && isTotpAttribute(key)) {
                    continue;
                }
                custom.set(key, entry->attributes()->value(key), entry->attributes()->isProtected(key));
            }
            if (totpSettings) {
                // The attributes Entry::setTotp() writes (that call cannot be nested in this update)
                const auto text = Totp::writeSettings(totpSettings,
                                                      entry->resolveMultiplePlaceholders(entry->title()),
                                                      entry->resolveMultiplePlaceholders(entry->username()));
                if (totpSettings->format != Totp::StorageFormat::LEGACY) {
                    custom.set(Totp::ATTRIBUTE_OTP, text, true);
                } else {
                    custom.set(Totp::ATTRIBUTE_SEED, totpSettings->key, true);
                    custom.set(Totp::ATTRIBUTE_SETTINGS, text);
                }
            }
            for (const auto& field : asConst(fields)) {
                custom.set(field.name, field.value, field.protect);
            }
            if (entry->attributes()->areCustomKeysDifferent(&custom)) {
                entry->attributes()->copyCustomKeysFrom(&custom);
            }

            entry->attachments()->copyDataFrom(m_attachments.data());
#ifdef KPXC_FEATURE_SSHAGENT
            // SSH agent settings, written as an attachment after the attachments (EditEntryWidget::updateEntryData)
            if (sshAvailable() && form.contains(QStringLiteral("ssh"))) {
                KeeAgentSettings settings;
                settings.fromEntry(entry); // keeps the values this editor does not show
                applySshSettings(settings, form.value(QStringLiteral("ssh")).toMap());
                settings.toEntry(entry);
            }
#endif

            // Colors
            for (const bool foreground : {true, false}) {
                const auto key = foreground ? QStringLiteral("foregroundColor") : QStringLiteral("backgroundColor");
                if (form.contains(key)) {
                    const QColor color(form.value(key).toString());
                    const auto name = color.isValid() ? color.name() : QString();
                    foreground ? entry->setForegroundColor(name) : entry->setBackgroundColor(name);
                }
            }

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

            // Plugin data removed in the Properties section
            for (const auto& key : asConst(m_removedCustomData)) {
                entry->customData()->remove(key);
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

            if (m_removePasskey && entry->hasPasskey()) {
                entry->removePasskey();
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
        m_removedCustomData.clear();
        m_removePasskey = false;
        setError({});
        setModified(false);
        emit finished(m_entry);
        return true;
    }

    void QuickEntryEditor::cancel()
    {
        // Closed while one of the dialogs below was open (lock, reload, another page): stop there
        SessionCall call(this);
        if (m_modified) {
            auto result = QuickMessageBox::question(m_dbWidget,
                                                    tr("Discard changes?"),
                                                    tr("You have unsaved changes to this entry."),
                                                    MessageBox::Discard | MessageBox::Cancel,
                                                    MessageBox::Cancel);
            if (call.abandoned()) {
                return;
            }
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
