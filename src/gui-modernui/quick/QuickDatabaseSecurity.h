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

#ifndef KEEPASSXC_MODERNUI_QUICKDATABASESECURITY_H
#define KEEPASSXC_MODERNUI_QUICKDATABASESECURITY_H

#include <QList>
#include <QObject>
#include <QPair>
#include <QPointer>
#include <QVariantList>
#include <QVariantMap>

class DatabaseWidget;
class QQuickItem;

namespace ModernUI
{
    /**
     * Database credentials and encryption settings for the Qt Quick renderer (presentation only).
     *
     * Security-sensitive: this class only replaces the widgets. Saving follows
     * DatabaseSettingsWidgetDatabaseKey::saveSettings() and DatabaseSettingsWidgetEncryption::saveSettings()
     * step by step, with the same key classes (PasswordKey, FileKey, ChallengeResponseKey), the same Database
     * calls (setKey, setCipher, changeKdf), the same quick unlock reset and the same warnings and confirmations.
     * Nothing about the cryptography is decided here.
     *
     * Secrets: the new password and its confirmation only live in their QML text inputs. They are passed as
     * items (QQuickItem*) and read here when needed; they are never QML properties, never returned to QML and
     * never logged. copySecret() fills the confirmation from the password input after the generator was used.
     *
     * components: [{id: "password" | "keyFile" | "challengeResponse", added, title, description (rich text),
     *   addText, changeText, removeText, setText}]
     * encryption: initial values {advanced, decryptionTime (ms), kdbx3, formatLocked, cipher, kdf, rounds,
     *   memory (MiB), parallelism}; ciphers: [{value, label}]; kdfs(kdbx3): [{value, label, argon2}]
     * hardwareKeys: [{label}] after detectHardwareKeys(); hardwareKeyState "idle" | "detecting" | "found" |
     *   "none"; hardwareKeyMessage: the text the standard widget shows in its slot list when nothing is found
     *
     * save() takes {password: {state, input, repeat}, keyFile: {state, path}, challengeResponse: {state, slot},
     *   encryption: {advanced, dirty, decryptionTime, kdbx3, cipher, kdf, rounds, memory, parallelism}}.
     * state is the page of the standard KeyComponentWidget: "keep" (set, unchanged), "none" (not set or
     * removed) or "edit" (new value).
     */
    class QuickDatabaseSecurity : public QObject
    {
        Q_OBJECT
        Q_PROPERTY(QVariantList components READ components CONSTANT)
        Q_PROPERTY(QVariantMap encryption READ encryption CONSTANT)
        Q_PROPERTY(QVariantList ciphers READ ciphers CONSTANT)
        Q_PROPERTY(QVariantMap texts READ texts CONSTANT)
        Q_PROPERTY(QVariantList hardwareKeys READ hardwareKeys NOTIFY hardwareKeysChanged)
        Q_PROPERTY(QString hardwareKeyState READ hardwareKeyState NOTIFY hardwareKeysChanged)
        Q_PROPERTY(QString hardwareKeyMessage READ hardwareKeyMessage NOTIFY hardwareKeysChanged)
        Q_PROPERTY(int minDecryptionTime READ minDecryptionTime CONSTANT)
        Q_PROPERTY(int maxDecryptionTime READ maxDecryptionTime CONSTANT)

    public:
        explicit QuickDatabaseSecurity(DatabaseWidget* dbWidget, QObject* parent = nullptr);

        QVariantList components() const;
        QVariantMap encryption() const;
        QVariantList ciphers() const;
        QVariantMap texts() const;
        QVariantList hardwareKeys() const;
        QString hardwareKeyState() const;
        QString hardwareKeyMessage() const;
        int minDecryptionTime() const;
        int maxDecryptionTime() const;

        // Password strength of the input (PasswordHealth::Quality), -1 when empty
        Q_INVOKABLE int passwordQuality(QQuickItem* input) const;
        // Copies the text of one input into another in C++ (password into its confirmation)
        Q_INVOKABLE void copySecret(QQuickItem* from, QQuickItem* to) const;
        // Whether the password and its confirmation are equal (compared here, not in QML)
        Q_INVOKABLE bool secretsMatch(QQuickItem* first, QQuickItem* second) const;

        // Key file pickers with the checks of KeyFileEditWidget; return the path or ""
        Q_INVOKABLE QString browseKeyFile();
        Q_INVOKABLE QString createKeyFile();
        // Asynchronous, as YubiKeyEditWidget::pollYubikey()
        Q_INVOKABLE void detectHardwareKeys();

        // Key derivation functions offered for the format, as loadKdfAlgorithms()
        Q_INVOKABLE QVariantList kdfs(bool kdbx3) const;
        // Parameters shown when the KDF is chosen, as loadKdfParameters(): the database's own when the kind
        // matches, otherwise defaults and a benchmark. Returns {rounds, memory, parallelism, decryptionTime}
        Q_INVOKABLE QVariantMap kdfParameters(const QString& kdf) const;
        // As benchmarkTransformRounds(): rounds for the delay; memory and parallelism are corrected when the
        // KDF refuses them. Returns {rounds, memory, parallelism, decryptionTime}
        Q_INVOKABLE QVariantMap benchmark(const QString& kdf, int memory, int parallelism, int millisecs) const;
        Q_INVOKABLE QString timeText(int millisecs) const;
        Q_INVOKABLE QString memorySuffix(int value) const;
        Q_INVOKABLE QString parallelismSuffix(int value) const;

        // Credentials first, then encryption (DatabaseSettingsDialog::save()). False when the user cancelled
        // or something failed; the reason was shown and tab tells which part ("credentials" | "encryption").
        bool save(const QVariantMap& form, QString* tab);

    signals:
        void hardwareKeysChanged();
        // The new key is set on the database: the page forgets the passwords typed for it
        void credentialsApplied();

    private slots:
        void hardwareKeyResponse(bool found);

    private:
        bool saveCredentials(const QVariantMap& form);
        bool saveEncryption(const QVariantMap& form);

        QPointer<DatabaseWidget> m_dbWidget;
        QVariantMap m_initialEncryption;
        bool m_detecting = false;
        bool m_detected = false;
        QString m_hardwareKeyMessage;
        QVariantList m_hardwareKeys;
        QList<QPair<unsigned int, int>> m_slots;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_QUICKDATABASESECURITY_H
