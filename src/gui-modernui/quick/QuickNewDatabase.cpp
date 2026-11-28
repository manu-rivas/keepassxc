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

#include "QuickNewDatabase.h"

#include <QAbstractButton>
#include <QComboBox>
#include <QCoreApplication>
#include <QEvent>
#include <QKeyEvent>
#include <QLineEdit>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QQuickItem>
#include <QQuickWidget>
#include <QSlider>
#include <QSpinBox>
#include <QTabWidget>
#include <QTimer>

#include "QuickMessageBox.h"
#include "QuickPanel.h"
#include "SecretInput.h"
#include "core/Config.h"
#include "core/PasswordHealth.h"
#include "crypto/kdf/Kdf.h"
#include "gui/MessageBox.h"
#include "gui/PasswordWidget.h"
#include "gui/wizard/NewDatabaseWizard.h"

namespace ModernUI
{
    namespace
    {
        const char* const PanelName = "modernQuickNewDatabase";
        constexpr int MinWidth = 600;
        constexpr int MinHeight = 560;
        // The steps of the page; the wizard has one page for each
        constexpr int NameStep = 0;
        constexpr int EncryptionStep = 1;
        constexpr int CredentialsStep = 2;
    } // namespace

    QuickNewDatabase* QuickNewDatabase::install(NewDatabaseWizard* wizard)
    {
        if (!wizard) {
            return nullptr;
        }
        if (auto existing = wizard->findChild<QuickNewDatabase*>()) {
            return existing;
        }
        // The page has exactly the steps of the standard wizard; anything else is left to the wizard
        if (wizard->pageIds().size() != CredentialsStep + 1) {
            return nullptr;
        }
        auto session = new QuickNewDatabase(wizard);
        auto panel = new QuickPanel(QStringLiteral("NewDatabase.qml"), {{QStringLiteral("wizard"), session}}, wizard);
        if (!panel->rootItem()) {
            qWarning("Modern UI: the Qt Quick new database page could not be loaded; using the standard wizard.");
            delete panel;
            delete session;
            return nullptr;
        }
        panel->setObjectName(QString::fromLatin1(PanelName));
        session->m_panel = panel;
        // Destroyed with the panel, after its scene
        session->setParent(panel);
        wizard->installEventFilter(session);
        for (auto widget : wizard->findChildren<QWidget*>()) {
            if (widget != panel && !panel->isAncestorOf(widget) && widget->focusPolicy() != Qt::NoFocus) {
                session->m_focusPolicies.insert(widget, widget->focusPolicy());
                widget->setFocusPolicy(Qt::NoFocus);
            }
        }
        wizard->setMinimumSize(MinWidth, MinHeight);
        wizard->resize(MinWidth, MinHeight);
        panel->setGeometry(wizard->rect());
        panel->raise();
        panel->show();
        panel->quickWidget()->setFocus();
        return session;
    }

    QuickNewDatabase::QuickNewDatabase(NewDatabaseWizard* wizard)
        : QObject(wizard)
        , m_wizard(wizard)
    {
        connect(wizard, &QWizard::currentIdChanged, this, [this] {
            setMessage({});
            emit stepChanged();
            // The standard page was just loaded with the settings of the new database
            emit encryptionChanged();
        });
    }

    bool QuickNewDatabase::covering() const
    {
        return m_panel && !m_panel->isHidden();
    }

    bool QuickNewDatabase::eventFilter(QObject* watched, QEvent* event)
    {
        if (watched == m_wizard && m_panel) {
            if (event->type() == QEvent::Resize) {
                m_panel->setGeometry(m_wizard->rect());
            } else if (event->type() == QEvent::KeyPress && covering()) {
                // A Return the page did not use must not press the wizard's own (covered) default button,
                // which would confirm the step without the values of the page
                const int key = static_cast<QKeyEvent*>(event)->key();
                if (key == Qt::Key_Return || key == Qt::Key_Enter) {
                    return true;
                }
            }
        }
        return QObject::eventFilter(watched, event);
    }

    int QuickNewDatabase::step() const
    {
        return m_wizard ? qMax(0, m_wizard->pageIds().indexOf(m_wizard->currentId())) : 0;
    }

    QVariantMap QuickNewDatabase::initial() const
    {
        QVariantMap map{{QStringLiteral("name"), QString()},
                        {QStringLiteral("description"), QString()},
                        {QStringLiteral("decryptionTime"), Kdf::DEFAULT_ENCRYPTION_TIME},
                        {QStringLiteral("minDecryptionTime"), Kdf::MIN_ENCRYPTION_TIME},
                        {QStringLiteral("maxDecryptionTime"), Kdf::MAX_ENCRYPTION_TIME},
                        {QStringLiteral("kdbx3"), false}};
        if (!m_wizard) {
            return map;
        }
        // What the standard pages start with
        if (auto name = m_wizard->findChild<QLineEdit*>(QStringLiteral("databaseName"))) {
            map.insert(QStringLiteral("name"), name->text());
        }
        if (auto slider = m_wizard->findChild<QSlider*>(QStringLiteral("decryptionTimeSlider"))) {
            map.insert(QStringLiteral("decryptionTime"), slider->value() * 100);
            map.insert(QStringLiteral("minDecryptionTime"), slider->minimum() * 100);
            map.insert(QStringLiteral("maxDecryptionTime"), slider->maximum() * 100);
        }
        return map;
    }

    QString QuickNewDatabase::message() const
    {
        return m_message;
    }

    void QuickNewDatabase::setMessage(const QString& message)
    {
        if (message != m_message) {
            m_message = message;
            emit messageChanged();
        }
    }

    void QuickNewDatabase::setPasswordInputs(QQuickItem* password, QQuickItem* repeat)
    {
        m_password = qobject_cast<SecretInput*>(password);
        m_repeat = qobject_cast<SecretInput*>(repeat);
    }

    int QuickNewDatabase::passwordQuality() const
    {
        if (!m_password || m_password->length() == 0) {
            return -1;
        }
        return static_cast<int>(PasswordHealth(m_password->secret()).quality());
    }

    bool QuickNewDatabase::passwordsMatch() const
    {
        return m_password && m_repeat && m_password->secret() == m_repeat->secret();
    }

    QString QuickNewDatabase::timeText(int millisecs) const
    {
        // As the standard page shows it
        return millisecs < 1000 ? tr("%1 ms", "milliseconds", millisecs).arg(millisecs)
                                : tr("%1 s", "seconds", millisecs / 1000).arg(millisecs / 1000.0, 0, 'f', 1);
    }

    void QuickNewDatabase::apply(const QVariantMap& form)
    {
        if (!m_wizard) {
            return;
        }
        switch (step()) {
        case NameStep:
            if (auto name = m_wizard->findChild<QLineEdit*>(QStringLiteral("databaseName"))) {
                name->setText(form.value(QStringLiteral("name")).toString());
            }
            if (auto description = m_wizard->findChild<QLineEdit*>(QStringLiteral("databaseDescription"))) {
                description->setText(form.value(QStringLiteral("description")).toString());
            }
            break;
        case EncryptionStep:
            if (auto slider = m_wizard->findChild<QSlider*>(QStringLiteral("decryptionTimeSlider"))) {
                slider->setValue(form.value(QStringLiteral("decryptionTime")).toInt() / 100);
            }
            break;
        default:
            break;
        }
    }

    namespace
    {
        QStringList itemTexts(const QComboBox* box)
        {
            QStringList texts;
            for (int i = 0; box && i < box->count(); ++i) {
                texts << box->itemText(i);
            }
            return texts;
        }
    } // namespace

    QVariantMap QuickNewDatabase::encryption() const
    {
        QVariantMap map;
        if (!m_wizard) {
            return map;
        }
        const auto tabs = m_wizard->findChild<QTabWidget*>(QStringLiteral("encryptionSettingsTabWidget"));
        const auto format = m_wizard->findChild<QComboBox*>(QStringLiteral("compatibilitySelection"));
        const auto cipher = m_wizard->findChild<QComboBox*>(QStringLiteral("algorithmComboBox"));
        const auto kdf = m_wizard->findChild<QComboBox*>(QStringLiteral("kdfComboBox"));
        const auto rounds = m_wizard->findChild<QSpinBox*>(QStringLiteral("transformRoundsSpinBox"));
        const auto memory = m_wizard->findChild<QSpinBox*>(QStringLiteral("memorySpinBox"));
        const auto parallelism = m_wizard->findChild<QSpinBox*>(QStringLiteral("parallelismSpinBox"));
        const auto benchmarkButton = m_wizard->findChild<QAbstractButton*>(QStringLiteral("transformBenchmarkButton"));
        if (!tabs || !format || !cipher || !kdf || !rounds || !memory || !parallelism) {
            return map;
        }
        // The standard page lists KDBX 4 first, then KDBX 3, and has the basic tab first
        map.insert(QStringLiteral("advanced"), tabs->currentIndex() == 1);
        map.insert(QStringLiteral("kdbx3"), format->currentIndex() == 1);
        map.insert(QStringLiteral("formatLocked"), !format->isEnabled());
        map.insert(QStringLiteral("ciphers"), itemTexts(cipher));
        map.insert(QStringLiteral("cipher"), cipher->currentIndex());
        map.insert(QStringLiteral("kdfs"), itemTexts(kdf));
        map.insert(QStringLiteral("kdf"), kdf->currentIndex());
        // The page hides memory and parallelism for a function that has neither (AES-KDF)
        map.insert(QStringLiteral("argon2"), !memory->isHidden());
        map.insert(QStringLiteral("rounds"), rounds->value());
        map.insert(QStringLiteral("roundsMin"), rounds->minimum());
        map.insert(QStringLiteral("roundsMax"), rounds->maximum());
        map.insert(QStringLiteral("memory"), memory->value());
        map.insert(QStringLiteral("memoryMin"), memory->minimum());
        map.insert(QStringLiteral("memoryMax"), memory->maximum());
        map.insert(QStringLiteral("parallelism"), parallelism->value());
        map.insert(QStringLiteral("parallelismMin"), parallelism->minimum());
        map.insert(QStringLiteral("parallelismMax"), parallelism->maximum());
        map.insert(QStringLiteral("benchmarkText"), benchmarkButton ? benchmarkButton->text() : QString());
        return map;
    }

    void QuickNewDatabase::setAdvanced(bool advanced)
    {
        auto tabs =
            m_wizard ? m_wizard->findChild<QTabWidget*>(QStringLiteral("encryptionSettingsTabWidget")) : nullptr;
        if (tabs && covering() && step() == EncryptionStep && tabs->count() == 2) {
            tabs->setCurrentIndex(advanced ? 1 : 0);
            emit encryptionChanged();
        }
    }

    void QuickNewDatabase::setFormat(bool kdbx3)
    {
        auto format = m_wizard ? m_wizard->findChild<QComboBox*>(QStringLiteral("compatibilitySelection")) : nullptr;
        const int index = kdbx3 ? 1 : 0;
        if (format && covering() && step() == EncryptionStep && format->isEnabled() && index < format->count()) {
            // The page loads the key derivation functions of the format
            format->setCurrentIndex(index);
            emit encryptionChanged();
        }
    }

    void QuickNewDatabase::setCipher(int index)
    {
        auto cipher = m_wizard ? m_wizard->findChild<QComboBox*>(QStringLiteral("algorithmComboBox")) : nullptr;
        if (cipher && covering() && step() == EncryptionStep && index >= 0 && index < cipher->count()) {
            cipher->setCurrentIndex(index);
            emit encryptionChanged();
        }
    }

    void QuickNewDatabase::setKdf(int index)
    {
        auto kdf = m_wizard ? m_wizard->findChild<QComboBox*>(QStringLiteral("kdfComboBox")) : nullptr;
        if (kdf && covering() && step() == EncryptionStep && index >= 0 && index < kdf->count()) {
            // The page loads the parameters of the function (and benchmarks it when it is another kind)
            kdf->setCurrentIndex(index);
            emit encryptionChanged();
        }
    }

    namespace
    {
        // The spin box keeps the value inside its own range
        bool setSpinBox(QWizard* wizard, const char* name, int value)
        {
            auto box = wizard ? wizard->findChild<QSpinBox*>(QLatin1String(name)) : nullptr;
            if (!box) {
                return false;
            }
            box->setValue(value);
            return true;
        }
    } // namespace

    void QuickNewDatabase::setRounds(int rounds)
    {
        if (covering() && step() == EncryptionStep && setSpinBox(m_wizard, "transformRoundsSpinBox", rounds)) {
            emit encryptionChanged();
        }
    }

    void QuickNewDatabase::setMemory(int mebibytes)
    {
        if (covering() && step() == EncryptionStep && setSpinBox(m_wizard, "memorySpinBox", mebibytes)) {
            emit encryptionChanged();
        }
    }

    void QuickNewDatabase::setParallelism(int threads)
    {
        if (covering() && step() == EncryptionStep && setSpinBox(m_wizard, "parallelismSpinBox", threads)) {
            emit encryptionChanged();
        }
    }

    void QuickNewDatabase::benchmark()
    {
        auto button =
            m_wizard ? m_wizard->findChild<QAbstractButton*>(QStringLiteral("transformBenchmarkButton")) : nullptr;
        if (button && covering() && step() == EncryptionStep && button->isEnabled()) {
            button->click();
            emit encryptionChanged();
        }
    }

    void QuickNewDatabase::setStandardPasswords(const QString& password)
    {
        if (!m_wizard) {
            return;
        }
        for (const auto name : {"enterPasswordEdit", "repeatPasswordEdit"}) {
            if (auto edit = m_wizard->findChild<PasswordWidget*>(QLatin1String(name))) {
                edit->setText(password);
            }
        }
    }

    bool QuickNewDatabase::next(const QVariantMap& form)
    {
        if (!m_wizard || !covering()) {
            return false;
        }
        setMessage({});
        const int current = step();
        if (current < CredentialsStep) {
            apply(form);
            // The standard page saves its settings into the new database (NewDatabaseWizardPage::validatePage)
            m_wizard->next();
            return step() != current;
        }

        if (!m_password || !m_repeat) {
            return false;
        }
        if (!passwordsMatch()) {
            setMessage(tr("Passwords do not match."));
            return false;
        }
        // The standard page builds the key from its own fields, after its own checks. Two of them are asked
        // here first, with the same words and in the Modern dialog (DatabaseSettingsWidgetDatabaseKey::
        // saveSettings): a password below the minimum quality is refused, a weak one is questioned.
        // Creating a database with no password at all is questioned by the standard page itself.
        const auto standardText = [](const char* text) {
            return QCoreApplication::translate("DatabaseSettingsWidgetDatabaseKey", text);
        };
        bool weakAccepted = false;
        if (m_password->length() > 0) {
            const auto quality = PasswordHealth(m_password->secret()).quality();
            const int minimum = qBound(0, config()->get(Config::Security_DatabasePasswordMinimumQuality).toInt(), 4);
            if (quality < static_cast<PasswordHealth::Quality>(minimum)) {
                QuickMessageBox::critical(m_wizard,
                                          standardText("Weak password"),
                                          standardText("The provided password does not meet the minimum quality "
                                                       "requirement."),
                                          MessageBox::Ok,
                                          MessageBox::Ok);
                return false;
            }
            if (quality < PasswordHealth::Quality::Good) {
                const auto answer =
                    QuickMessageBox::warning(m_wizard,
                                             standardText("Weak password"),
                                             standardText("This is a weak password! For better protection of your "
                                                          "secrets, you should choose a stronger password."),
                                             MessageBox::ContinueWithWeakPass | MessageBox::Cancel,
                                             MessageBox::Cancel);
                if (answer != MessageBox::ContinueWithWeakPass) {
                    return false;
                }
                weakAccepted = true;
            }
        }
        if (!m_wizard || !m_password) {
            return false;
        }
        setStandardPasswords(m_password->secret());
        QPointer<QuickNewDatabase> guard(this);
        if (weakAccepted) {
            // The standard page asks the same question about the same password: it was just answered
            MessageBox::setNextAnswer(MessageBox::ContinueWithWeakPass);
        }
        m_wizard->accept();
        // Never left behind for another question
        MessageBox::setNextAnswer(MessageBox::NoButton);
        if (!guard) {
            return true;
        }
        if (m_wizard && m_wizard->isVisible()) {
            // Refused or cancelled: the password goes back to living in the page's inputs only
            setStandardPasswords({});
            return false;
        }
        if (m_password) {
            m_password->clear();
        }
        if (m_repeat) {
            m_repeat->clear();
        }
        return true;
    }

    void QuickNewDatabase::back()
    {
        if (m_wizard && covering() && step() > 0) {
            m_wizard->back();
        }
    }

    void QuickNewDatabase::cancel()
    {
        if (m_password) {
            m_password->clear();
        }
        if (m_repeat) {
            m_repeat->clear();
        }
        if (m_wizard) {
            m_wizard->reject();
        }
    }

    void QuickNewDatabase::useStandard(const QVariantMap& form)
    {
        if (!m_wizard || !covering()) {
            return;
        }
        apply(form);
        if (step() == CredentialsStep && m_password && m_repeat) {
            // What was typed so far goes on in the standard fields, each with its own text
            if (auto edit = m_wizard->findChild<PasswordWidget*>(QStringLiteral("enterPasswordEdit"))) {
                edit->setText(m_password->secret());
            }
            if (auto edit = m_wizard->findChild<PasswordWidget*>(QStringLiteral("repeatPasswordEdit"))) {
                edit->setText(m_repeat->secret());
            }
            m_password->clear();
            m_repeat->clear();
        }
        for (auto it = m_focusPolicies.constBegin(); it != m_focusPolicies.constEnd(); ++it) {
            // Only widgets that still belong to the wizard
            if (m_wizard->findChildren<QWidget*>().contains(it.key())) {
                it.key()->setFocusPolicy(static_cast<Qt::FocusPolicy>(it.value()));
            }
        }
        m_focusPolicies.clear();
        // The plain wizard style: the one set for macOS draws a large picture behind the page
        m_wizard->setWizardStyle(QWizard::ModernStyle);
        m_panel->hide();
        if (auto page = m_wizard->currentPage()) {
            page->setFocus();
        }
    }
} // namespace ModernUI
