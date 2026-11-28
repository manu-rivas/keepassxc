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

#ifndef KEEPASSXC_MODERNUI_QUICKENTRYEDITOR_H
#define KEEPASSXC_MODERNUI_QUICKENTRYEDITOR_H

#include <QDateTime>
#include <QHash>
#include <QObject>
#include <QPointer>
#include <QScopedPointer>
#include <QSharedPointer>
#include <QStringList>
#include <QVariantList>

#include "QuickIconLibrary.h"

class DatabaseWidget;
class Entry;
class EntryAttachments;
class Group;
class OpenSSHKey;
class QQuickItem;
namespace Totp
{
    struct Settings;
}

namespace ModernUI
{
    /**
     * Editing session of one entry for the Qt Quick editor (bridge property "kpxc.editor").
     *
     * Non-secret values are properties. Secret values (the password, the one-time password secret and protected
     * custom fields) are never properties or return values of this class: fillPassword(), fillTotpSecret() and
     * revealField() write them straight into the QML text input that edits them, and save() reads them back
     * from those inputs in C++.
     *
     * What this does and does not guarantee: while it is being edited, a secret is the text of its input
     * item, as it is in a QLineEdit, so QML code that reads that input's text can see it. The rule for the
     * QML side is that a secret input's text is never read, bound or copied (the tests scan the scene for
     * it). A protected custom field is in its input only while the user has it revealed (concealField()).
     *
     * Saving follows EditEntryWidget::commitEntry()/updateEntryData(): history deletions first, then
     * beginUpdate()/endUpdate() on an existing entry (one history item), or a new Entry with a fresh UUID, the
     * group's icon and setGroup(). Attachments are edited on a copy and committed with copyDataFrom(). Custom
     * attributes managed by other flows (TOTP settings, passkeys) are preserved. Restoring a history item
     * loads its values into the editor (as the standard editor does); nothing changes until Save.
     *
     * The advanced settings follow the standard editor too: SSH agent (KeeAgentSettings, written with toEntry()
     * after the attachments), colors, properties and plugin data, passkey (metadata only: the private key never
     * leaves the entry; removing it calls Entry::removePasskey(), importing uses the existing importer) and the
     * one-time password (TotpSetupDialog rules; the secret is filled into and read from its input in C++ and
     * written as the same attributes Entry::setTotp() writes, inside the single update).
     */
    class QuickEntryEditor : public QObject
    {
        Q_OBJECT
        Q_PROPERTY(bool creating READ creating CONSTANT)
        Q_PROPERTY(QString groupName READ groupName CONSTANT)
        Q_PROPERTY(QStringList knownTags READ knownTags CONSTANT)
        Q_PROPERTY(ModernUI::QuickIconLibrary* icons READ icons CONSTANT)
        Q_PROPERTY(bool browserAvailable READ browserAvailable CONSTANT)
        // Values of the entry, or of the history item being restored (re-read on loaded())
        Q_PROPERTY(QString title READ title NOTIFY loaded)
        Q_PROPERTY(QString username READ username NOTIFY loaded)
        Q_PROPERTY(QString url READ url NOTIFY loaded)
        Q_PROPERTY(QString notes READ notes NOTIFY loaded)
        Q_PROPERTY(QStringList tags READ tags NOTIFY loaded)
        Q_PROPERTY(bool expires READ expires NOTIFY loaded)
        Q_PROPERTY(QString expiry READ expiry NOTIFY loaded)
        // [{name, protected, hasValue}] of the editable custom fields (values are loaded with fillField(), and
        // with revealField() when protected)
        Q_PROPERTY(QVariantList fields READ fields NOTIFY loaded)
        Q_PROPERTY(bool hasTotp READ hasTotp NOTIFY loaded)
        Q_PROPERTY(int iconNumber READ iconNumber NOTIFY loaded)
        Q_PROPERTY(QString iconUuid READ iconUuid NOTIFY loaded)
        Q_PROPERTY(bool autoTypeEnabled READ autoTypeEnabled NOTIFY loaded)
        Q_PROPERTY(bool customSequence READ customSequence NOTIFY loaded)
        Q_PROPERTY(QString sequence READ sequence NOTIFY loaded)
        // [{window, sequence}]
        Q_PROPERTY(QVariantList associations READ associations NOTIFY loaded)
        // [{key, label, checked, enabled}]; disabled options are set by the group
        Q_PROPERTY(QVariantList browserOptions READ browserOptions NOTIFY loaded)
        Q_PROPERTY(bool browserOverridden READ browserOverridden NOTIFY loaded)
        Q_PROPERTY(bool excludeFromReports READ excludeFromReports NOTIFY loaded)
        // [{name, size}] of the attachments being edited
        Q_PROPERTY(QVariantList attachments READ attachments NOTIFY attachmentsChanged)
        Q_PROPERTY(int attachmentCount READ attachmentCount NOTIFY attachmentsChanged)
        // [{index, time, title, username}], newest first, without items marked for deletion
        Q_PROPERTY(QVariantList history READ history NOTIFY historyChanged)
        Q_PROPERTY(QString restoredFrom READ restoredFrom NOTIFY loaded)
        // SSH agent (KPXC_FEATURE_SSHAGENT and enabled in the settings)
        Q_PROPERTY(bool sshAvailable READ sshAvailable CONSTANT)
        Q_PROPERTY(bool sshAgentRunning READ sshAgentRunning NOTIFY loaded)
        // {addAtOpen, removeAtClose, confirm, useLifetime, lifetime, type ("attachment"/"file"), attachment, file}
        Q_PROPERTY(QVariantMap sshSettings READ sshSettings NOTIFY sshSettingsChanged)
        Q_PROPERTY(QString sshDefaultComment READ sshDefaultComment CONSTANT)
        // Colors ("#rrggbb" or empty)
        Q_PROPERTY(QString foregroundColor READ foregroundColor NOTIFY loaded)
        Q_PROPERTY(QString backgroundColor READ backgroundColor NOTIFY loaded)
        // Properties
        Q_PROPERTY(QString uuid READ uuid CONSTANT)
        Q_PROPERTY(QString created READ created NOTIFY loaded)
        Q_PROPERTY(QString lastModified READ lastModified NOTIFY loaded)
        Q_PROPERTY(QString lastAccessed READ lastAccessed NOTIFY loaded)
        // [{key, value}] of the plugin data, without the keys marked for removal
        Q_PROPERTY(QVariantList customData READ customData NOTIFY customDataChanged)
        // Passkey metadata (never the private key)
        Q_PROPERTY(bool passkeysAvailable READ passkeysAvailable CONSTANT)
        Q_PROPERTY(bool hasPasskey READ hasPasskey NOTIFY passkeyChanged)
        Q_PROPERTY(QString passkeyRelyingParty READ passkeyRelyingParty NOTIFY passkeyChanged)
        Q_PROPERTY(QString passkeyUsername READ passkeyUsername NOTIFY passkeyChanged)
        // One-time password settings (the secret is loaded with fillTotpSecret())
        Q_PROPERTY(QString totpType READ totpType NOTIFY loaded)
        Q_PROPERTY(int totpDigits READ totpDigits NOTIFY loaded)
        Q_PROPERTY(int totpStep READ totpStep NOTIFY loaded)
        Q_PROPERTY(int totpAlgorithm READ totpAlgorithm NOTIFY loaded)
        Q_PROPERTY(QString totpWarning READ totpWarning NOTIFY loaded)
        // [{value, label}]
        Q_PROPERTY(QVariantList totpAlgorithms READ totpAlgorithms CONSTANT)
        Q_PROPERTY(bool modified READ modified WRITE setModified NOTIFY modifiedChanged)
        Q_PROPERTY(QString error READ error NOTIFY errorChanged)

    public:
        QuickEntryEditor(DatabaseWidget* dbWidget,
                         Entry* entry,
                         Group* parentGroup,
                         int imageKey = 0,
                         QObject* parent = nullptr);
        ~QuickEntryEditor() override;

        bool creating() const;
        Entry* entry() const;
        QString groupName() const;
        QStringList knownTags() const;
        QuickIconLibrary* icons() const;
        bool browserAvailable() const;
        QString title() const;
        QString username() const;
        QString url() const;
        QString notes() const;
        QStringList tags() const;
        bool expires() const;
        QString expiry() const;
        QVariantList fields() const;
        bool hasTotp() const;
        int iconNumber() const;
        QString iconUuid() const;
        bool autoTypeEnabled() const;
        bool customSequence() const;
        QString sequence() const;
        QVariantList associations() const;
        QVariantList browserOptions() const;
        bool browserOverridden() const;
        bool excludeFromReports() const;
        QVariantList attachments() const;
        int attachmentCount() const;
        QVariantList history() const;
        QString restoredFrom() const;
        bool sshAvailable() const;
        bool sshAgentRunning() const;
        QVariantMap sshSettings() const;
        QString sshDefaultComment() const;
        QString foregroundColor() const;
        QString backgroundColor() const;
        QString uuid() const;
        QString created() const;
        QString lastModified() const;
        QString lastAccessed() const;
        QVariantList customData() const;
        bool passkeysAvailable() const;
        bool hasPasskey() const;
        QString passkeyRelyingParty() const;
        QString passkeyUsername() const;
        QString totpType() const;
        int totpDigits() const;
        int totpStep() const;
        int totpAlgorithm() const;
        QString totpWarning() const;
        QVariantList totpAlgorithms() const;
        bool modified() const;
        void setModified(bool modified);
        QString error() const;

        Q_INVOKABLE void fillPassword(QQuickItem* input) const;
        // Loads the value of an unprotected custom field. Protected values are only loaded by revealField().
        Q_INVOKABLE void fillField(int index, QQuickItem* input) const;
        /**
         * Protected custom fields: the value is in its input only while the user has it revealed. A hidden
         * value stays in C++ (the entry itself, or the value set aside by concealField() when it was edited),
         * so the hidden input is empty and has nothing to give to accessibility clients or to other QML.
         * token identifies the row for the lifetime of the editor; index is the row's place in fields, or -1
         * for a field added in this session.
         */
        Q_INVOKABLE void revealField(int index, int token, QQuickItem* input);
        Q_INVOKABLE void concealField(int token, QQuickItem* input);
        Q_INVOKABLE int passwordQuality(QQuickItem* input) const;

        // Attachments (edited on a copy; committed on save)
        Q_INVOKABLE void addAttachments();
        Q_INVOKABLE void saveAttachment(const QString& name);
        Q_INVOKABLE void openAttachment(const QString& name);
        Q_INVOKABLE bool renameAttachment(const QString& name, const QString& newName);
        Q_INVOKABLE void removeAttachment(const QString& name);

        // History (applied on save)
        Q_INVOKABLE void restoreHistory(int index);
        Q_INVOKABLE void deleteHistory(int index);
        Q_INVOKABLE void deleteAllHistory();

        /**
         * SSH agent key of the settings in ssh (the sshSettings keys), read as KeeAgentSettings::toOpenSSHKey()
         * does with the entry's username and the password input. Returns {fingerprint, comment, publicKey,
         * encrypted, error}; only public data. With decrypt, the key is decrypted (in C++) to read its comment.
         */
        Q_INVOKABLE QVariantMap sshKeyInfo(const QVariantMap& ssh,
                                           const QString& username,
                                           QQuickItem* password,
                                           bool decrypt = false);
        Q_INVOKABLE bool addKeyToAgent(const QVariantMap& ssh, const QString& username, QQuickItem* password);
        Q_INVOKABLE bool removeKeyFromAgent(const QVariantMap& ssh, const QString& username, QQuickItem* password);
        Q_INVOKABLE bool clearAgent();
        Q_INVOKABLE QString browsePrivateKey();
        // Generates a key with OpenSSHKeyGen into a new attachment (named as the standard editor does); returns its
        // name, or an empty string. type: "Ed25519", "RSA" or "ECDSA".
        Q_INVOKABLE QString generateSshKey(const QString& type, int bits, const QString& comment);
        Q_INVOKABLE void copyPublicKey(const QString& publicKey);

        // Opens the color dialog; returns the picked color, or current when cancelled
        Q_INVOKABLE QString pickColor(const QString& current);
        // Marks plugin data for removal after confirmation (applied on save)
        Q_INVOKABLE void removeCustomData(const QString& key);

        // Marks the passkey for removal after confirmation (applied on save)
        Q_INVOKABLE void removePasskey();
        // Saves when needed, closes the editor and runs the existing passkey importer on the entry
        Q_INVOKABLE void importPasskey(const QVariantMap& form);

        Q_INVOKABLE void fillTotpSecret(QQuickItem* input) const;
        Q_INVOKABLE bool confirmRemoveTotp();
        // form: the same {input, type, digits, step, algorithm} map save() takes
        Q_INVOKABLE QVariantMap totpPreview(const QVariantMap& totp) const;
        // Asked before removing an additional attribute (EditEntryWidget::removeCurrentAttribute)
        Q_INVOKABLE bool confirmRemoveAttribute();

        /**
         * Validates and commits the form. Keys: title, username, url, notes, tags, expires, expiry
         * ("yyyy-MM-dd"), password (the input item), fields ([{name, protected, input, source, token,
         * concealed}]; a concealed field keeps the value held in C++, its input is not read), iconNumber,
         * iconUuid, autoTypeEnabled, customSequence, sequence, associations ([{window, sequence}]),
         * browser ({option key: bool}), excludeFromReports, ssh (sshSettings keys), foregroundColor,
         * backgroundColor, totp ({changed, input, type ("default"/"steam"/"custom"), digits, step, algorithm}).
         * Returns false and sets error on invalid input.
         */
        Q_INVOKABLE bool save(const QVariantMap& form);
        Q_INVOKABLE void cancel();
        // Saves when needed, then asks for the standard editor (SSH agent, colors, properties)
        Q_INVOKABLE void moreOptions(const QVariantMap& form);

    signals:
        void finished(Entry* savedEntry);
        void moreOptionsRequested(Entry* entry);
        void loaded();
        void attachmentsChanged();
        void historyChanged();
        void sshSettingsChanged();
        void customDataChanged();
        void passkeyChanged();
        void modifiedChanged();
        // Asks the page to save its form now (QuickBridge, before a lock or reload takes the database away)
        void commitRequested();
        void errorChanged();

    private:
        void loadFrom(Entry* source);
        void setError(const QString& error);
        QSharedPointer<Totp::Settings> totpSettingsOf(const QVariantMap& totp, QString* error) const;
        QList<Entry*> visibleHistory() const;
        bool openSshKey(const QVariantMap& ssh,
                        const QString& username,
                        QQuickItem* password,
                        bool decrypt,
                        OpenSSHKey& key);

        QPointer<DatabaseWidget> m_dbWidget;
        QPointer<Entry> m_entry;
        QPointer<Group> m_parent;
        // The entry whose values are shown: m_entry, or a history item being restored
        QPointer<Entry> m_source;
        bool m_create;
        bool m_modified = false;
        QString m_error;
        QStringList m_preservedKeys;
        QStringList m_fieldKeys;
        // Values of protected fields that were edited and hidden again, by row token
        QHash<int, QString> m_concealedValues;
        QScopedPointer<EntryAttachments> m_attachments;
        QList<Entry*> m_deletedHistory;
        QStringList m_removedCustomData;
        bool m_removePasskey = false;
        QuickIconLibrary* m_icons;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_QUICKENTRYEDITOR_H
