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

#include "QuickDatabaseSecurity.h"
#include "QuickSession.h"

#include <QApplication>
#include <QCoreApplication>
#include <QFileInfo>
#include <QLayout>
#include <QMessageBox>
#include <QPushButton>
#include <QQuickItem>

#include "core/AsyncTask.h"
#include "core/Config.h"
#include "core/Database.h"
#include "core/Global.h"
#include "core/Metadata.h"
#include "core/PasswordHealth.h"
#include "crypto/kdf/Argon2Kdf.h"
#include "format/KeePass2.h"
#include "format/KeePass2Writer.h"
#include "gui-modernui/quick/QuickMessageBox.h"
#include "gui/DatabaseWidget.h"
#include "gui/FileDialog.h"
#include "gui/MainWindow.h"
#include "gui/MessageBox.h"
#include "keys/ChallengeResponseKey.h"
#include "keys/CompositeKey.h"
#include "keys/FileKey.h"
#include "keys/PasswordKey.h"
#include "keys/drivers/YubiKey.h"
#include "quickunlock/QuickUnlockInterface.h"

namespace ModernUI
{
    namespace
    {
        const char* const TextProperty = "text";
        // DatabaseSettingsWidgetEncryption::CD_DECRYPTION_TIME_PREFERENCE_KEY (private there)
        const char* const DecryptionTimePreferenceKey = "KPXC_DECRYPTION_TIME_PREFERENCE";

        // Texts of the standard widgets, so that their translations are used
        QString keyTr(const char* text)
        {
            return QCoreApplication::translate("DatabaseSettingsWidgetDatabaseKey", text);
        }
        QString encryptionTr(const char* text, const char* comment = nullptr, int n = -1)
        {
            return QCoreApplication::translate("DatabaseSettingsWidgetEncryption", text, comment, n);
        }
        QString label(QString text)
        {
            // "Transform rounds:" → "Transform rounds"
            if (text.endsWith(QLatin1Char(':'))) {
                text.chop(1);
            }
            return text.trimmed();
        }

        // getTextualEncryptionTime() of DatabaseSettingsWidgetEncryption
        QString textualEncryptionTime(int millisecs)
        {
            if (millisecs < 1000) {
                return QCoreApplication::translate("QObject", "%1 ms", "milliseconds", millisecs).arg(millisecs);
            }
            return QCoreApplication::translate("QObject", "%1 s", "seconds", millisecs / 1000)
                .arg(millisecs / 1000.0, 0, 'f', 1);
        }

        bool isArgon2(const QUuid& uuid)
        {
            return uuid == KeePass2::KDF_ARGON2D || uuid == KeePass2::KDF_ARGON2ID;
        }
        bool isAesKdf(const QUuid& uuid)
        {
            return uuid == KeePass2::KDF_AES_KDBX3 || uuid == KeePass2::KDF_AES_KDBX4;
        }

        // Limits of the spin boxes in DatabaseSettingsWidgetEncryption.ui
        constexpr int MaxRounds = 1000000000;
        constexpr int MaxMemory = 1048576;
        constexpr int MaxParallelism = 128;

        QString secretOf(const QVariant& value)
        {
            auto item = qobject_cast<QQuickItem*>(value.value<QObject*>());
            return item ? item->property(TextProperty).toString() : QString();
        }

        // QMessageBox with an accept button and Cancel as the default, as the standard pages build them
        bool confirmWarning(QWidget* parent, const QString& title, const QString& text, const QString& acceptText)
        {
            // Parented to the database widget, so DatabaseWidget::lock() closes it with everything else
            QMessageBox warning(parent);
            warning.setIcon(QMessageBox::Warning);
            warning.setWindowTitle(title);
            warning.setText(text);
            auto ok = warning.addButton(acceptText, QMessageBox::ButtonRole::AcceptRole);
            auto cancel = warning.addButton(QMessageBox::Cancel);
            warning.setDefaultButton(cancel);
            warning.layout()->setSizeConstraint(QLayout::SetMinimumSize);
            warning.exec();
            return warning.clickedButton() == ok;
        }
    } // namespace

    QuickDatabaseSecurity::QuickDatabaseSecurity(DatabaseWidget* dbWidget, QObject* parent)
        : QObject(parent)
        , m_dbWidget(dbWidget)
    {
        connect(YubiKey::instance(),
                &YubiKey::detectComplete,
                this,
                &QuickDatabaseSecurity::hardwareKeyResponse,
                Qt::QueuedConnection);

        // Initial values as DatabaseSettingsWidgetEncryption::initialize() for a database that is open
        auto db = m_dbWidget ? m_dbWidget->database() : QSharedPointer<Database>();
        if (!db || !db->kdf()) {
            return;
        }
        auto* customData = db->metadata()->customData();
        const auto timeKey = QString::fromLatin1(DecryptionTimePreferenceKey);
        const bool hasTime = customData->hasKey(timeKey);
        const bool kdbx3 = db->formatVersion() <= KeePass2::FILE_VERSION_3_1;
        const bool formatLocked =
            !kdbx3 && KeePass2Writer::kdbxVersionRequired(db.data(), true, true) >= KeePass2::FILE_VERSION_4;

        QVariantMap values;
        values.insert(QStringLiteral("advanced"), !hasTime);
        values.insert(QStringLiteral("decryptionTime"),
                      hasTime ? qMax(100, customData->value(timeKey).toInt()) : Kdf::DEFAULT_ENCRYPTION_TIME);
        values.insert(QStringLiteral("kdbx3"), kdbx3);
        values.insert(QStringLiteral("formatLocked"), formatLocked);
        values.insert(QStringLiteral("cipher"), db->cipher().toString());

        // loadKdfAlgorithms(): the database's KDF when the format offers it, otherwise the first one
        const auto& kdfList = kdbx3 ? KeePass2::KDBX3_KDFS : KeePass2::KDBX4_KDFS;
        const auto dbKdf = db->kdf()->uuid();
        const auto kdf = kdfList.contains(dbKdf) ? dbKdf : kdfList.first();
        values.insert(QStringLiteral("kdf"), kdf.toString());
        values.insert(QStringLiteral("memory"), int(Argon2Kdf::toMebibytes(ARGON2_DEFAULT_MEMORY)));
        values.insert(QStringLiteral("parallelism"), ARGON2_DEFAULT_PARALLELISM);
        const auto parameters = kdfParameters(kdf.toString());
        for (auto it = parameters.cbegin(); it != parameters.cend(); ++it) {
            if (it.key() != QLatin1String("decryptionTime")) {
                values.insert(it.key(), it.value());
            }
        }
        m_initialEncryption = values;
    }

    QVariantList QuickDatabaseSecurity::components() const
    {
        auto db = m_dbWidget ? m_dbWidget->database() : QSharedPointer<Database>();
        bool password = false;
        bool keyFile = false;
        bool challengeResponse = false;
        // As DatabaseSettingsWidgetDatabaseKey::loadSettings()
        if (db && db->key()) {
            for (const auto& key : db->key()->keys()) {
                password |= key->uuid() == PasswordKey::UUID;
                keyFile |= key->uuid() == FileKey::UUID;
            }
            for (const auto& key : db->key()->challengeResponseKeys()) {
                challengeResponse |= key->uuid() == ChallengeResponseKey::UUID;
            }
        }

        auto component = [](const QString& id, bool added, const char* context) {
            auto t = [context](const char* text) { return QCoreApplication::translate(context, text); };
            QVariantMap map{{QStringLiteral("id"), id}, {QStringLiteral("added"), added}};
            if (id == QLatin1String("password")) {
                map.insert(QStringLiteral("title"), t("Password"));
                map.insert(QStringLiteral("addText"), t("Add Password"));
                map.insert(QStringLiteral("changeText"), t("Change Password"));
                map.insert(QStringLiteral("removeText"), t("Remove Password"));
                map.insert(QStringLiteral("setText"), t("Password set, click to change or remove"));
                map.insert(QStringLiteral("description"),
                           t("<p>A password is the primary method for securing your database.</p>"
                             "<p>Good passwords are long and unique. KeePassXC can generate one for you.</p>"));
            } else if (id == QLatin1String("keyFile")) {
                map.insert(QStringLiteral("title"), t("Key File"));
                map.insert(QStringLiteral("addText"), t("Add Key File"));
                map.insert(QStringLiteral("changeText"), t("Change Key File"));
                map.insert(QStringLiteral("removeText"), t("Remove Key File"));
                map.insert(QStringLiteral("setText"), t("Key File set, click to change or remove"));
                map.insert(QStringLiteral("description"),
                           t("<p>You can add a key file containing random bytes for additional security.</p>"
                             "<p>You must keep it secret and never lose it or you will be locked out.</p>"));
            } else {
                map.insert(QStringLiteral("title"), t("Challenge-Response"));
                map.insert(QStringLiteral("addText"), t("Add Challenge-Response"));
                map.insert(QStringLiteral("changeText"), t("Change Challenge-Response"));
                map.insert(QStringLiteral("removeText"), t("Remove Challenge-Response"));
                map.insert(QStringLiteral("setText"), t("Challenge-Response set, click to change or remove"));
                map.insert(QStringLiteral("description"),
                           t("<p>If you own a <a href=\"https://www.yubico.com/\">YubiKey</a> or "
                             "<a href=\"https://onlykey.io\">OnlyKey</a>, you can use it for additional security.</p>"
                             "<p>The key requires one of its slots to be programmed with "
                             "<a href=\"https://keepassxc.org/docs/#faq-yubikey-howto\">"
                             "Challenge-Response</a>.</p>"));
            }
            return map;
        };
        return {component(QStringLiteral("password"), password, "PasswordEditWidget"),
                component(QStringLiteral("keyFile"), keyFile, "KeyFileEditWidget"),
                component(QStringLiteral("challengeResponse"), challengeResponse, "YubiKeyEditWidget")};
    }

    QVariantMap QuickDatabaseSecurity::encryption() const
    {
        return m_initialEncryption;
    }

    QVariantList QuickDatabaseSecurity::ciphers() const
    {
        QVariantList list;
        for (const auto& cipher : asConst(KeePass2::CIPHERS)) {
            list.append(QVariantMap{{QStringLiteral("value"), cipher.toString()},
                                    {QStringLiteral("label"), KeePass2::cipherToString(cipher)}});
        }
        return list;
    }

    QVariantMap QuickDatabaseSecurity::texts() const
    {
        auto standard = [](const char* context, const char* text) {
            return QCoreApplication::translate(context, text);
        };
        QVariantMap map;
        map.insert(QStringLiteral("security"), standard("DatabaseSettingsDialog", "Security"));
        map.insert(QStringLiteral("credentials"), standard("DatabaseSettingsDialog", "Database Credentials"));
        map.insert(QStringLiteral("encryption"), standard("DatabaseSettingsDialog", "Encryption Settings"));
        map.insert(QStringLiteral("additional"), keyTr("Add additional protection…"));
        map.insert(QStringLiteral("cancel"), standard("KeyComponentWidget", "Cancel"));
        map.insert(QStringLiteral("enterPassword"), label(standard("PasswordEditWidget", "Enter password:")));
        map.insert(QStringLiteral("confirmPassword"), label(standard("PasswordEditWidget", "Confirm password:")));
        map.insert(QStringLiteral("passwordField"), standard("PasswordEditWidget", "Password field"));
        map.insert(QStringLiteral("repeatField"), standard("PasswordEditWidget", "Repeat password field"));
        map.insert(QStringLiteral("mismatch"), standard("PasswordEditWidget", "Passwords do not match."));
        map.insert(QStringLiteral("generateKeyFile"), standard("KeyFileEditWidget", "Generate"));
        map.insert(QStringLiteral("generateKeyFileName"), standard("KeyFileEditWidget", "Generate a new key file"));
        map.insert(QStringLiteral("browseKeyFile"), standard("KeyFileEditWidget", "Browse…"));
        map.insert(QStringLiteral("browseKeyFileName"), standard("KeyFileEditWidget", "Browse for key file"));
        map.insert(QStringLiteral("keyFileInstructions"),
                   standard("KeyFileEditWidget",
                            "Generate a new key file or choose an existing one to protect your database."));
        map.insert(
            QStringLiteral("keyFileNote"),
            standard("KeyFileEditWidget",
                     "Note: Do NOT use a file that may change as that will prevent you from unlocking your database."));
        map.insert(QStringLiteral("slotSelection"), standard("YubiKeyEditWidget", "Hardware key slot selection"));
        map.insert(QStringLiteral("refreshHardwareKeys"), standard("YubiKeyEditWidget", "Refresh hardware keys"));
        map.insert(QStringLiteral("detecting"), standard("YubiKeyEditWidget", "Detecting hardware keys…"));
        map.insert(QStringLiteral("format"), label(encryptionTr("Database format:")));
        map.insert(QStringLiteral("formatTip"),
                   encryptionTr("Unless you need to open your database with other programs, always use the latest "
                                "format."));
        map.insert(QStringLiteral("kdbx4"), encryptionTr("KDBX 4 (recommended)"));
        map.insert(QStringLiteral("kdbx3"), encryptionTr("KDBX 3"));
        map.insert(QStringLiteral("formatLocked"),
                   encryptionTr("Format cannot be changed: Your database uses KDBX 4 features"));
        map.insert(QStringLiteral("basic"), encryptionTr("Basic"));
        map.insert(QStringLiteral("advanced"), encryptionTr("Advanced"));
        map.insert(QStringLiteral("decryptionTime"), label(encryptionTr("Decryption Time:")));
        map.insert(QStringLiteral("decryptionTimeName"), encryptionTr("Decryption time in seconds"));
        map.insert(QStringLiteral("decryptionTimeNote"),
                   encryptionTr("Higher values offer more protection, but opening the database will take longer."));
        map.insert(QStringLiteral("cipher"), label(encryptionTr("Encryption Algorithm:")));
        map.insert(QStringLiteral("kdf"), label(encryptionTr("Key Derivation Function:")));
        map.insert(QStringLiteral("rounds"), label(encryptionTr("Transform rounds:")));
        map.insert(QStringLiteral("memory"), label(encryptionTr("Memory Usage:")));
        map.insert(QStringLiteral("parallelism"), label(encryptionTr("Parallelism:")));
        map.insert(QStringLiteral("benchmark"),
                   QCoreApplication::translate("QObject", "Benchmark %1 delay")
                       .arg(textualEncryptionTime(Kdf::DEFAULT_ENCRYPTION_TIME)));
        return map;
    }

    QVariantList QuickDatabaseSecurity::hardwareKeys() const
    {
        return m_hardwareKeys;
    }

    QString QuickDatabaseSecurity::hardwareKeyState() const
    {
        if (m_detecting) {
            return QStringLiteral("detecting");
        }
        if (m_detected) {
            return QStringLiteral("found");
        }
        return m_hardwareKeyMessage.isEmpty() ? QStringLiteral("idle") : QStringLiteral("none");
    }

    QString QuickDatabaseSecurity::hardwareKeyMessage() const
    {
        return m_hardwareKeyMessage;
    }

    int QuickDatabaseSecurity::minDecryptionTime() const
    {
        return Kdf::MIN_ENCRYPTION_TIME;
    }

    int QuickDatabaseSecurity::maxDecryptionTime() const
    {
        return Kdf::MAX_ENCRYPTION_TIME;
    }

    int QuickDatabaseSecurity::passwordQuality(QQuickItem* input) const
    {
        const auto password = input ? input->property(TextProperty).toString() : QString();
        if (password.isEmpty()) {
            return -1;
        }
        return static_cast<int>(PasswordHealth(password).quality());
    }

    void QuickDatabaseSecurity::copySecret(QQuickItem* from, QQuickItem* to) const
    {
        if (from && to) {
            to->setProperty(TextProperty, from->property(TextProperty));
        }
    }

    bool QuickDatabaseSecurity::secretsMatch(QQuickItem* first, QQuickItem* second) const
    {
        return first && second && first->property(TextProperty).toString() == second->property(TextProperty).toString();
    }

    // KeyFileEditWidget::browseKeyFile()
    QString QuickDatabaseSecurity::browseKeyFile()
    {
        // Closed while one of the dialogs below was open (lock, reload, another page): stop there
        SessionCall call(this);
        auto db = m_dbWidget ? m_dbWidget->database() : QSharedPointer<Database>();
        if (!db) {
            return {};
        }
        const auto filters = QStringLiteral("%1 (*.keyx *.key);;%2 (*)")
                                 .arg(QCoreApplication::translate("KeyFileEditWidget", "Key files"),
                                      QCoreApplication::translate("KeyFileEditWidget", "All files"));
        const auto fileName = fileDialog()->getOpenFileName(
            m_dbWidget, QCoreApplication::translate("KeyFileEditWidget", "Select a key file"), QString(), filters);
        if (call.abandoned()) {
            return {};
        }
        if (fileName.isEmpty()) {
            return {};
        }
        if (QFileInfo(fileName).canonicalFilePath() == db->canonicalFilePath()) {
            QuickMessageBox::critical(
                m_dbWidget,
                QCoreApplication::translate("KeyFileEditWidget", "Invalid Key File"),
                QCoreApplication::translate("KeyFileEditWidget",
                                            "You cannot use the current database as its own keyfile. "
                                            "Please choose a different file or generate a new key "
                                            "file."));
            if (call.abandoned()) {
                return {};
            }
            return {};
        } else if (fileName.endsWith(".kdbx", Qt::CaseInsensitive)) {
            auto response = QuickMessageBox::warning(
                m_dbWidget,
                QCoreApplication::translate("KeyFileEditWidget", "Suspicious Key File"),
                QCoreApplication::translate("KeyFileEditWidget",
                                            "The chosen key file looks like a password database file. A key file "
                                            "must be a static file that never changes or you will lose access to "
                                            "your database forever.\nAre you sure you want to continue with this "
                                            "file?"),
                MessageBox::Continue | MessageBox::Cancel,
                MessageBox::Cancel);
            if (call.abandoned()) {
                return {};
            }
            if (response != MessageBox::Continue) {
                return {};
            }
        }
        return fileName;
    }

    // KeyFileEditWidget::createKeyFile()
    QString QuickDatabaseSecurity::createKeyFile()
    {
        // Closed while one of the dialogs below was open (lock, reload, another page): stop there
        SessionCall call(this);
        const auto filters = QStringLiteral("%1 (*.keyx *.key);;%2 (*)")
                                 .arg(QCoreApplication::translate("KeyFileEditWidget", "Key files"),
                                      QCoreApplication::translate("KeyFileEditWidget", "All files"));
        const auto fileName = fileDialog()->getSaveFileName(
            m_dbWidget, QCoreApplication::translate("KeyFileEditWidget", "Create Key File…"), QString(), filters);
        if (call.abandoned()) {
            return {};
        }
        if (fileName.isEmpty()) {
            return {};
        }
        QString errorMsg;
        if (!FileKey::create(fileName, &errorMsg)) {
            QuickMessageBox::critical(
                m_dbWidget,
                QCoreApplication::translate("KeyFileEditWidget", "Error creating key file"),
                QCoreApplication::translate("KeyFileEditWidget", "Unable to create key file: %1").arg(errorMsg),
                MessageBox::Ok);
            if (call.abandoned()) {
                return {};
            }
            return {};
        }
        return fileName;
    }

    // YubiKeyEditWidget::pollYubikey()
    void QuickDatabaseSecurity::detectHardwareKeys()
    {
        if (m_detecting) {
            return;
        }
        m_detecting = true;
        m_detected = false;
        m_hardwareKeys.clear();
        m_slots.clear();
        m_hardwareKeyMessage.clear();
        emit hardwareKeysChanged();
        YubiKey::instance()->findValidKeysAsync();
    }

    // YubiKeyEditWidget::hardwareKeyResponse()
    void QuickDatabaseSecurity::hardwareKeyResponse(bool found)
    {
        if (!m_detecting) {
            // Started by another widget
            return;
        }
        m_detecting = false;
        m_hardwareKeys.clear();
        m_slots.clear();
        if (!found) {
            m_hardwareKeyMessage = YubiKey::instance()->connectedKeys() > 0
                                       ? QCoreApplication::translate("YubiKeyEditWidget",
                                                                     "Hardware keys found, but no slots are configured")
                                       : QCoreApplication::translate("YubiKeyEditWidget", "No hardware keys detected");
            m_detected = false;
            emit hardwareKeysChanged();
            return;
        }
        const auto foundKeys = YubiKey::instance()->foundKeys();
        for (auto i = foundKeys.cbegin(); i != foundKeys.cend(); ++i) {
            m_hardwareKeys.append(QVariantMap{{QStringLiteral("label"), i.value()}});
            m_slots.append(i.key());
        }
        m_hardwareKeyMessage.clear();
        m_detected = true;
        emit hardwareKeysChanged();
    }

    // loadKdfAlgorithms()
    QVariantList QuickDatabaseSecurity::kdfs(bool kdbx3) const
    {
        QVariantList list;
        for (const auto& kdf : kdbx3 ? KeePass2::KDBX3_KDFS : KeePass2::KDBX4_KDFS) {
            list.append(QVariantMap{{QStringLiteral("value"), kdf.toString()},
                                    {QStringLiteral("label"), KeePass2::kdfToString(kdf)},
                                    {QStringLiteral("argon2"), isArgon2(kdf)}});
        }
        return list;
    }

    // loadKdfParameters()
    QVariantMap QuickDatabaseSecurity::kdfParameters(const QString& kdfText) const
    {
        auto db = m_dbWidget ? m_dbWidget->database() : QSharedPointer<Database>();
        auto kdf = db ? db->kdf() : QSharedPointer<Kdf>();
        if (!kdf) {
            return {};
        }
        const auto choice = QUuid(kdfText);
        const bool dbIsArgon2 = isArgon2(kdf->uuid());
        const bool kdfIsArgon2 = isArgon2(choice);
        if (dbIsArgon2 && kdfIsArgon2) {
            auto argon2Kdf = kdf.staticCast<Argon2Kdf>();
            return {{QStringLiteral("rounds"), argon2Kdf->rounds()},
                    {QStringLiteral("memory"), int(Argon2Kdf::toMebibytes(argon2Kdf->memory()))},
                    {QStringLiteral("parallelism"), int(argon2Kdf->parallelism())}};
        }
        if (!dbIsArgon2 && !kdfIsArgon2) {
            return {{QStringLiteral("rounds"), kdf->rounds()}};
        }
        // Reasonable defaults, then a benchmark
        return benchmark(kdfText,
                         int(Argon2Kdf::toMebibytes(ARGON2_DEFAULT_MEMORY)),
                         ARGON2_DEFAULT_PARALLELISM,
                         Kdf::DEFAULT_ENCRYPTION_TIME);
    }

    // benchmarkTransformRounds()
    QVariantMap
    QuickDatabaseSecurity::benchmark(const QString& kdfText, int memory, int parallelism, int millisecs) const
    {
        // Closed while one of the dialogs below was open (lock, reload, another page): stop there
        SessionCall call(this);
        const auto uuid = QUuid(kdfText);
        if (!KeePass2::KDBX4_KDFS.contains(uuid) && !KeePass2::KDBX3_KDFS.contains(uuid)) {
            return {};
        }
        auto kdf = KeePass2::uuidToKdf(uuid);
        if (!kdf) {
            return {};
        }
        millisecs = qBound(Kdf::MIN_ENCRYPTION_TIME, millisecs, Kdf::MAX_ENCRYPTION_TIME);
        memory = qBound(1, memory, MaxMemory);
        parallelism = qBound(1, parallelism, MaxParallelism);

        QApplication::setOverrideCursor(Qt::BusyCursor);
        if (isArgon2(kdf->uuid())) {
            auto argon2Kdf = kdf.staticCast<Argon2Kdf>();
            // Set a small static number of rounds for the benchmark
            argon2Kdf->setRounds(4);
            if (!argon2Kdf->setMemory(Argon2Kdf::toKibibytes(memory))) {
                memory = int(Argon2Kdf::toMebibytes(argon2Kdf->memory()));
            }
            if (!argon2Kdf->setParallelism(static_cast<quint32>(parallelism))) {
                parallelism = int(argon2Kdf->parallelism());
            }
        }
        int rounds = AsyncTask::runAndWaitForFuture([&kdf, millisecs]() { return kdf->benchmark(millisecs); });
        if (call.abandoned()) {
            return {};
        }
        QApplication::restoreOverrideCursor();

        return {{QStringLiteral("rounds"), qBound(1, rounds, MaxRounds)},
                {QStringLiteral("memory"), memory},
                {QStringLiteral("parallelism"), parallelism},
                {QStringLiteral("decryptionTime"), (millisecs / 100) * 100}};
    }

    QString QuickDatabaseSecurity::timeText(int millisecs) const
    {
        return textualEncryptionTime(millisecs);
    }

    QString QuickDatabaseSecurity::memorySuffix(int value) const
    {
        return encryptionTr(" MiB", "Abbreviation for Mebibytes (KDF settings)", value);
    }

    QString QuickDatabaseSecurity::parallelismSuffix(int value) const
    {
        return encryptionTr(" thread(s)", "Threads for parallel execution (KDF settings)", value);
    }

    bool QuickDatabaseSecurity::save(const QVariantMap& form, QString* tab)
    {
        if (!m_dbWidget || m_dbWidget->isLocked() || !m_dbWidget->database()) {
            return false;
        }
        if (!saveCredentials(form)) {
            if (tab) {
                *tab = QStringLiteral("credentials");
            }
            return false;
        }
        if (Session::isRetired(this) || !m_dbWidget || m_dbWidget->isLocked()) {
            return false;
        }
        if (!saveEncryption(form.value(QStringLiteral("encryption")).toMap())) {
            if (tab) {
                *tab = QStringLiteral("encryption");
            }
            return false;
        }
        return true;
    }

    // DatabaseSettingsWidgetDatabaseKey::saveSettings(), step by step
    bool QuickDatabaseSecurity::saveCredentials(const QVariantMap& form)
    {
        // Closed while one of the dialogs below was open (lock, reload, another page): stop there
        SessionCall call(this);
        auto db = m_dbWidget->database();
        const auto passwordForm = form.value(QStringLiteral("password")).toMap();
        const auto keyFileForm = form.value(QStringLiteral("keyFile")).toMap();
        const auto challengeForm = form.value(QStringLiteral("challengeResponse")).toMap();
        const auto passwordState = passwordForm.value(QStringLiteral("state")).toString();
        const auto keyFileState = keyFileForm.value(QStringLiteral("state")).toString();
        const auto challengeState = challengeForm.value(QStringLiteral("state")).toString();
        const auto edit = QStringLiteral("edit");
        const auto keep = QStringLiteral("keep");

        QSharedPointer<Key> oldPasswordKey;
        QSharedPointer<Key> oldFileKey;
        QSharedPointer<ChallengeResponseKey> oldChallengeResponse;
        if (db->key()) {
            for (const auto& key : db->key()->keys()) {
                if (key->uuid() == PasswordKey::UUID) {
                    oldPasswordKey = key;
                } else if (key->uuid() == FileKey::UUID) {
                    oldFileKey = key;
                }
            }
            for (const auto& key : db->key()->challengeResponseKeys()) {
                if (key->uuid() == ChallengeResponseKey::UUID) {
                    oldChallengeResponse = key;
                }
            }
        }

        // The standard page is dirty when a component is edited or a remove button was clicked: here, when a
        // component that was set is no longer kept
        bool dirty = passwordState == edit || keyFileState == edit || challengeState == edit;
        dirty |= oldPasswordKey && passwordState != keep;
        dirty |= oldFileKey && keyFileState != keep;
        dirty |= oldChallengeResponse && challengeState != keep;

        if (db->key() && !db->key()->isEmpty() && !dirty) {
            // Key unchanged
            return true;
        }

        auto failed = [this, &call](const QString& error) {
            QuickMessageBox::critical(
                m_dbWidget, keyTr("Failed to change database credentials"), error, MessageBox::Ok);
            if (call.abandoned()) {
                return false;
            }
            return false;
        };

        auto newKey = QSharedPointer<CompositeKey>::create();

        // Password
        const auto password = secretOf(passwordForm.value(QStringLiteral("input")));
        if (passwordState != keep && (passwordState != edit || password.isEmpty())) {
            // Show warning if database password has not been set
            if (!confirmWarning(m_dbWidget,
                                keyTr("No password set"),
                                keyTr("WARNING! You have not set a password. Using a database without "
                                      "a password is strongly discouraged!\n\n"
                                      "Are you sure you want to continue without a password?"),
                                keyTr("Continue without password"))
                || call.abandoned()) {
                return false;
            }
        } else if (passwordState == edit) {
            // PasswordEditWidget::validate() and addToCompositeKey()
            if (password != secretOf(passwordForm.value(QStringLiteral("repeat")))) {
                return failed(QCoreApplication::translate("PasswordEditWidget", "Passwords do not match."));
            }
            newKey->addKey(QSharedPointer<PasswordKey>::create(password));
        } else if (oldPasswordKey) {
            newKey->addKey(oldPasswordKey);
        }

        if (passwordState == edit && !password.isEmpty()) {
            // Prevent setting password with a quality less than the minimum required
            const auto quality = PasswordHealth(password).quality();
            auto minQuality = qBound(0, config()->get(Config::Security_DatabasePasswordMinimumQuality).toInt(), 4);
            if (quality < static_cast<PasswordHealth::Quality>(minQuality)) {
                QuickMessageBox::critical(m_dbWidget,
                                          keyTr("Weak password"),
                                          keyTr("The provided password does not meet the minimum quality requirement."),
                                          MessageBox::Ok,
                                          MessageBox::Ok);
                if (call.abandoned()) {
                    return {};
                }
                return false;
            }
            // Show warning if database password is weak or poor
            if (quality < PasswordHealth::Quality::Good) {
                auto dialogResult =
                    QuickMessageBox::warning(m_dbWidget,
                                             keyTr("Weak password"),
                                             keyTr("This is a weak password! For better protection of your secrets, "
                                                   "you should choose a stronger password."),
                                             MessageBox::ContinueWithWeakPass | MessageBox::Cancel,
                                             MessageBox::Cancel);
                if (call.abandoned()) {
                    return {};
                }
                if (dialogResult == MessageBox::Cancel) {
                    return false;
                }
            }
        }

        // Key file: KeyFileEditWidget::validate() and addToCompositeKey()
        if (keyFileState == edit) {
            const auto fileKeyName = keyFileForm.value(QStringLiteral("path")).toString();
            QString fileKeyError;
            auto fileKey = QSharedPointer<FileKey>::create();
            if (!fileKey->load(fileKeyName, &fileKeyError)) {
                return failed(
                    QCoreApplication::translate("KeyFileEditWidget", "Error loading the key file '%1'\nMessage: %2")
                        .arg(fileKeyName, fileKeyError));
            }
            if (fileKey->type() != FileKey::KeePass2XMLv2 && fileKey->type() != FileKey::Hashed) {
                QMessageBox::warning(m_dbWidget,
                                     QCoreApplication::translate("KeyFileEditWidget", "Old key file format"),
                                     QCoreApplication::translate("KeyFileEditWidget",
                                                                 "You selected a key file in an old format which "
                                                                 "KeePassXC<br>may stop supporting in the future."
                                                                 "<br><br>Please consider generating a new key file "
                                                                 "instead."),
                                     QMessageBox::Ok);
                if (call.abandoned()) {
                    return {};
                }
            }
            newKey->addKey(fileKey);
        } else if (keyFileState == keep && oldFileKey) {
            newKey->addKey(oldFileKey);
        }

        // Challenge-response: YubiKeyEditWidget::validate() and addToCompositeKey()
        if (challengeState == edit) {
            const int index = challengeForm.value(QStringLiteral("slot"), -1).toInt();
            if (!m_detected || index < 0 || index >= m_slots.size()) {
                return failed(QCoreApplication::translate("YubiKeyEditWidget", "Could not find any hardware keys!"));
            }
            const auto slot = m_slots.at(index);
            bool valid = AsyncTask::runAndWaitForFuture([&slot] { return YubiKey::instance()->testChallenge(slot); });
            if (call.abandoned()) {
                return {};
            }
            if (!valid) {
                return failed(QCoreApplication::translate(
                    "YubiKeyEditWidget", "Selected hardware key slot does not support challenge-response!"));
            }
            newKey->addChallengeResponseKey(QSharedPointer<ChallengeResponseKey>::create(slot));
        } else if (challengeState == keep && oldChallengeResponse) {
            newKey->addChallengeResponseKey(oldChallengeResponse);
        }

        if (newKey->keys().isEmpty() && newKey->challengeResponseKeys().isEmpty()) {
            QuickMessageBox::critical(m_dbWidget,
                                      keyTr("No encryption key added"),
                                      keyTr("You must add at least one encryption key to secure your database!"),
                                      MessageBox::Ok,
                                      MessageBox::Ok);
            if (call.abandoned()) {
                return {};
            }
            return false;
        }

        // The steps above waited in nested event loops: only the open, unlocked database of this page is changed
        if (call.abandoned() || !m_dbWidget || m_dbWidget->isLocked() || m_dbWidget->database() != db) {
            return false;
        }
        db->setKey(newKey, true, false, false);
        getQuickUnlock()->reset(db->publicUuid());
        if (dirty) {
            db->markAsModified();
        }
        // As the Classic page, which reloads itself after a save: a later step may still fail and leave the
        // page open, and the passwords just applied must not stay in its inputs
        emit credentialsApplied();
        return true;
    }

    // DatabaseSettingsWidgetEncryption::saveSettings(), step by step
    bool QuickDatabaseSecurity::saveEncryption(const QVariantMap& form)
    {
        // Closed while one of the dialogs below was open (lock, reload, another page): stop there
        SessionCall call(this);
        auto db = m_dbWidget->database();
        const auto& initial = m_initialEncryption;
        if (form.isEmpty() || initial.isEmpty()) {
            // The page did not send encryption settings: nothing changes
            return true;
        }
        const bool advanced = form.value(QStringLiteral("advanced")).toBool();
        const auto kdfChoice = QUuid(form.value(QStringLiteral("kdf")).toString());

        // The standard page marks itself dirty on any change; here the values are also compared, and switching
        // between basic and advanced mode recalculates everything
        bool dirty = form.value(QStringLiteral("dirty")).toBool();
        dirty |= advanced != initial.value(QStringLiteral("advanced")).toBool();
        if (advanced) {
            dirty |= form.value(QStringLiteral("kdbx3")).toBool() != initial.value(QStringLiteral("kdbx3")).toBool();
            dirty |= QUuid(form.value(QStringLiteral("cipher")).toString())
                     != QUuid(initial.value(QStringLiteral("cipher")).toString());
            dirty |= kdfChoice != QUuid(initial.value(QStringLiteral("kdf")).toString());
            dirty |= form.value(QStringLiteral("rounds")).toInt() != initial.value(QStringLiteral("rounds")).toInt();
            if (isArgon2(kdfChoice)) {
                dirty |=
                    form.value(QStringLiteral("memory")).toInt() != initial.value(QStringLiteral("memory")).toInt();
                dirty |= form.value(QStringLiteral("parallelism")).toInt()
                         != initial.value(QStringLiteral("parallelism")).toInt();
            }
        } else {
            dirty |= form.value(QStringLiteral("decryptionTime")).toInt()
                     != initial.value(QStringLiteral("decryptionTime")).toInt();
        }

        if (db->key() && !db->key()->keys().isEmpty() && !dirty) {
            // Nothing has changed, don't re-transform
            return true;
        }

        const auto timeKey = QString::fromLatin1(DecryptionTimePreferenceKey);

        if (!advanced) {
            // Basic mode maintains current database KDF
            auto kdf = db->kdf();
            if (!kdf) {
                return false;
            }
            QApplication::setOverrideCursor(Qt::BusyCursor);
            // The slider works in steps of 100 ms
            const int time = (qBound(Kdf::MIN_ENCRYPTION_TIME,
                                     form.value(QStringLiteral("decryptionTime")).toInt(),
                                     Kdf::MAX_ENCRYPTION_TIME)
                              / 100)
                             * 100;
            int rounds = AsyncTask::runAndWaitForFuture([&kdf, time]() { return kdf->benchmark(time); });
            if (call.abandoned()) {
                return {};
            }
            kdf->setRounds(rounds);
            bool ok = db->changeKdf(kdf);
            QApplication::restoreOverrideCursor();
            db->metadata()->customData()->set(timeKey, QString("%1").arg(time));
            return ok;
        }

        // Advanced mode sets KDF; only the choices the standard page offers are accepted
        const auto cipher = QUuid(form.value(QStringLiteral("cipher")).toString());
        const bool kdbx3 = form.value(QStringLiteral("kdbx3")).toBool();
        if (!KeePass2::CIPHERS.contains(cipher)
            || !(kdbx3 ? KeePass2::KDBX3_KDFS : KeePass2::KDBX4_KDFS).contains(kdfChoice)) {
            return false;
        }
        const int rounds = qBound(1, form.value(QStringLiteral("rounds")).toInt(), MaxRounds);

        // first perform safety check for KDF rounds
        if (isArgon2(kdfChoice) && rounds > 10000) {
            if (!confirmWarning(
                    m_dbWidget,
                    encryptionTr("Number of rounds too high", "Key transformation rounds"),
                    encryptionTr("You are using a very high number of key transform rounds with Argon2.\n\n"
                                 "If you keep this number, your database may take hours, days, or even longer to "
                                 "open."),
                    encryptionTr("Understood, keep number"))
                || call.abandoned()) {
                return false;
            }
        } else if (isAesKdf(kdfChoice) && rounds < 100000) {
            if (!confirmWarning(
                    m_dbWidget,
                    encryptionTr("Number of rounds too low", "Key transformation rounds"),
                    encryptionTr("You are using a very low number of key transform rounds with AES-KDF.\n\n"
                                 "If you keep this number, your database will not be protected from brute force "
                                 "attacks."),
                    encryptionTr("Understood, keep number"))
                || call.abandoned()) {
                return false;
            }
        }

        // The steps above waited in nested event loops: only the open, unlocked database of this page is changed
        if (call.abandoned() || !m_dbWidget || m_dbWidget->isLocked() || m_dbWidget->database() != db) {
            return false;
        }
        db->setCipher(cipher);

        // remove a stored decryption time from custom data when advanced settings are used
        // we don't know it until we actually run the KDF
        db->metadata()->customData()->remove(timeKey);

        // Save kdf parameters
        auto kdf = KeePass2::uuidToKdf(kdfChoice);
        kdf->setRounds(rounds);
        if (isArgon2(kdf->uuid())) {
            auto argon2Kdf = kdf.staticCast<Argon2Kdf>();
            argon2Kdf->setMemory(
                Argon2Kdf::toKibibytes(qBound(1, form.value(QStringLiteral("memory")).toInt(), MaxMemory)));
            argon2Kdf->setParallelism(
                static_cast<quint32>(qBound(1, form.value(QStringLiteral("parallelism")).toInt(), MaxParallelism)));
        }

        QApplication::setOverrideCursor(Qt::WaitCursor);
        bool ok = db->changeKdf(kdf);
        QApplication::restoreOverrideCursor();

        if (!ok) {
            QuickMessageBox::warning(m_dbWidget,
                                     encryptionTr("KDF unchanged"),
                                     encryptionTr("Failed to transform key with new KDF parameters; KDF unchanged."),
                                     MessageBox::Ok);
            if (call.abandoned()) {
                return {};
            }
        }
        return ok;
    }
} // namespace ModernUI
