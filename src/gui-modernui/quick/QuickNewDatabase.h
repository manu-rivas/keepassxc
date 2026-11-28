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

#ifndef KEEPASSXC_MODERNUI_QUICKNEWDATABASE_H
#define KEEPASSXC_MODERNUI_QUICKNEWDATABASE_H

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QVariantMap>

class NewDatabaseWizard;
class QQuickItem;
class QWidget;

namespace ModernUI
{
    class QuickPanel;
    class SecretInput;

    /**
     * "New database" in the Modern UI (context property "wizard" of NewDatabase.qml).
     *
     * Presentation only. The QML page covers the standard NewDatabaseWizard, which keeps doing the work: each
     * step writes its values into the standard page's own widgets and then asks the wizard to go on, so the
     * database, its key derivation and its key are created by upstream code, with its checks and warnings
     * (no password, weak password, minimum quality). Nothing about the cryptography is decided here.
     *
     * Steps (the wizard's pages): 0 name and description, 1 encryption, 2 credentials (password). Key files
     * and hardware keys are the standard page: useStandard() uncovers the wizard at the current page.
     *
     * encryption mirrors the standard encryption page, whose widgets hold the values and apply their own
     * rules (the key derivation functions of a format, the parameters of each one, the benchmark):
     * {advanced, kdbx3, formatLocked, ciphers: [label], cipher, kdfs: [label], kdf, argon2, rounds,
     *  roundsMin, roundsMax, memory (MiB), memoryMin, memoryMax, parallelism, parallelismMin,
     *  parallelismMax, benchmarkText}. The setters below change the standard widget and the mirror follows.
     *
     * Secrets: the password and its confirmation are SecretInput items; their text is not reachable from QML.
     * It is read here and written to the standard password fields only when the last step is confirmed, and
     * those are emptied again if the wizard refuses to finish.
     */
    class QuickNewDatabase : public QObject
    {
        Q_OBJECT
        Q_PROPERTY(int step READ step NOTIFY stepChanged)
        // {name, description, decryptionTime, minDecryptionTime, maxDecryptionTime (ms), kdbx3}
        Q_PROPERTY(QVariantMap initial READ initial CONSTANT)
        Q_PROPERTY(QString message READ message NOTIFY messageChanged)
        Q_PROPERTY(QVariantMap encryption READ encryption NOTIFY encryptionChanged)

    public:
        // Covers the wizard with the Modern page (idempotent). Returns nullptr when the QML scene cannot be
        // loaded; the standard wizard is then used as it is.
        static QuickNewDatabase* install(NewDatabaseWizard* wizard);

        int step() const;
        QVariantMap initial() const;
        QString message() const;
        QVariantMap encryption() const;

        Q_INVOKABLE void setPasswordInputs(QQuickItem* password, QQuickItem* repeat);
        // The standard encryption page: basic (a decryption time) or advanced (the parameters themselves)
        Q_INVOKABLE void setAdvanced(bool advanced);
        Q_INVOKABLE void setFormat(bool kdbx3);
        Q_INVOKABLE void setCipher(int index);
        Q_INVOKABLE void setKdf(int index);
        Q_INVOKABLE void setRounds(int rounds);
        Q_INVOKABLE void setMemory(int mebibytes);
        Q_INVOKABLE void setParallelism(int threads);
        // The standard benchmark: the rounds that take the default delay with the other parameters
        Q_INVOKABLE void benchmark();
        // Confirms the current step with {name, description, decryptionTime}. False when the wizard
        // did not go on (the reason was shown by it, or is in message).
        Q_INVOKABLE bool next(const QVariantMap& form);
        Q_INVOKABLE void back();
        Q_INVOKABLE void cancel();
        // Continues in the standard wizard, at the current page, with the values entered so far
        Q_INVOKABLE void useStandard(const QVariantMap& form);
        // PasswordHealth::Quality of the password typed (0 bad ... 4 excellent), -1 when empty
        Q_INVOKABLE int passwordQuality() const;
        // Compared here, not in QML
        Q_INVOKABLE bool passwordsMatch() const;
        Q_INVOKABLE QString timeText(int millisecs) const;

    signals:
        void stepChanged();
        void messageChanged();
        void encryptionChanged();

    protected:
        bool eventFilter(QObject* watched, QEvent* event) override;

    private:
        explicit QuickNewDatabase(NewDatabaseWizard* wizard);
        // Writes the values of the current step into the standard page
        void apply(const QVariantMap& form);
        void setMessage(const QString& message);
        void setStandardPasswords(const QString& password);
        bool covering() const;

        QPointer<NewDatabaseWizard> m_wizard;
        QuickPanel* m_panel = nullptr;
        QPointer<SecretInput> m_password;
        QPointer<SecretInput> m_repeat;
        QString m_message;
        // The standard widgets cannot take the keyboard while they are covered
        QHash<QWidget*, int> m_focusPolicies;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_QUICKNEWDATABASE_H
