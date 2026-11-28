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

#include "QuickUnlockScreen.h"

#include "QuickTopBar.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QPushButton>
#include <QQuickItem>
#include <QQuickWidget>
#include <QStackedWidget>
#include <QTimer>

#include "core/Database.h"
#include "gui-modernui/quick/QuickPanel.h"
#include "gui-modernui/quick/SecretInput.h"
#include "gui/DatabaseOpenWidget.h"
#include "gui/MessageWidget.h"
#include "gui/PasswordWidget.h"
#include "gui/osutils/OSUtils.h"
#include "gui/widgets/ElidedLabel.h"

namespace ModernUI
{
    namespace
    {
        const char* const PanelName = "modernQuickUnlock";

        QString messageType(int type)
        {
            switch (type) {
            case KMessageWidget::Positive:
                return QStringLiteral("positive");
            case KMessageWidget::Warning:
                return QStringLiteral("warning");
            case KMessageWidget::Error:
                return QStringLiteral("error");
            default:
                return QStringLiteral("information");
            }
        }
    } // namespace

    QuickUnlockScreen* QuickUnlockScreen::install(DatabaseOpenWidget* openWidget)
    {
        if (!openWidget) {
            return nullptr;
        }
        if (auto existing = openWidget->findChild<QuickUnlockScreen*>(QString(), Qt::FindDirectChildrenOnly)) {
            return existing;
        }
        auto form = openWidget->findChild<QWidget*>(QStringLiteral("formContainer"));
        if (!form) {
            return nullptr;
        }

        auto screen = new QuickUnlockScreen(openWidget);
        auto panel =
            new QuickPanel(QStringLiteral("UnlockScreen.qml"),
                           {{QStringLiteral("unlock"), screen}, {QStringLiteral("chrome"), QuickChrome::shared()}},
                           openWidget);
        if (!panel->rootItem()) {
            qWarning("Modern UI: the Qt Quick unlock screen could not be loaded; using the standard one.");
            delete panel;
            delete screen;
            return nullptr;
        }
        panel->setObjectName(QString::fromLatin1(PanelName));
        screen->m_panel = panel;
        // The standard form is hidden (it cannot take focus) but keeps working; the message bar may still be
        // shown by upstream code, under the panel, which covers the whole page.
        form->hide();
        panel->setGeometry(openWidget->rect());
        panel->raise();
        panel->show();
        screen->scheduleRefresh();
        return screen;
    }

    QuickUnlockScreen::QuickUnlockScreen(DatabaseOpenWidget* openWidget)
        : QObject(openWidget)
        , m_openWidget(openWidget)
    {
        openWidget->installEventFilter(this);
        // State changes of the hidden form: visibility and enabled changes of its parts, message bar
        for (auto widget : openWidget->findChildren<QWidget*>()) {
            widget->installEventFilter(this);
        }
        if (auto password = child<PasswordWidget>("editPassword")) {
            connect(password, &PasswordWidget::textChanged, this, &QuickUnlockScreen::syncPasswordFromWidget);
        }
        if (auto keyFile = child<PasswordWidget>("keyFileLineEdit")) {
            connect(keyFile, &PasswordWidget::textChanged, this, &QuickUnlockScreen::scheduleRefresh);
        }
        if (auto fileName = child<ElidedLabel>("fileNameLabel")) {
            connect(fileName, &ElidedLabel::rawTextChanged, this, &QuickUnlockScreen::scheduleRefresh);
        }
        if (auto stack = child<QStackedWidget>("centralStack")) {
            connect(stack, &QStackedWidget::currentChanged, this, &QuickUnlockScreen::scheduleRefresh);
        }
        if (auto check = child<QCheckBox>("useHardwareKeyCheckBox")) {
            connect(check, &QCheckBox::toggled, this, &QuickUnlockScreen::scheduleRefresh);
        }
        if (auto combo = child<QComboBox>("hardwareKeyCombo")) {
            connect(combo, &QComboBox::currentIndexChanged, this, &QuickUnlockScreen::scheduleRefresh);
            connect(combo->model(), &QAbstractItemModel::rowsInserted, this, &QuickUnlockScreen::scheduleRefresh);
            connect(combo->model(), &QAbstractItemModel::rowsRemoved, this, &QuickUnlockScreen::scheduleRefresh);
            connect(combo->model(), &QAbstractItemModel::modelReset, this, &QuickUnlockScreen::scheduleRefresh);
        }
    }

    template <typename T> T* QuickUnlockScreen::child(const char* name) const
    {
        return m_openWidget ? m_openWidget->findChild<T*>(QString::fromLatin1(name)) : nullptr;
    }

    bool QuickUnlockScreen::eventFilter(QObject* watched, QEvent* event)
    {
        switch (event->type()) {
        case QEvent::Resize:
            if (watched == m_openWidget && m_panel) {
                m_panel->setGeometry(m_openWidget->rect());
            }
            break;
        case QEvent::Show:
            if (watched == m_openWidget) {
                scheduleRefresh();
                emit focusPassword();
            } else {
                scheduleRefresh();
            }
            break;
        case QEvent::FocusIn:
            // Nothing of the standard page under the panel may hold the keyboard (its message bar can take
            // focus when shown): give it back to the Qt Quick page
            if (m_panel && watched != m_openWidget) {
                auto widget = qobject_cast<QWidget*>(watched);
                if (widget && widget != m_panel && !m_panel->isAncestorOf(widget)) {
                    QTimer::singleShot(0, m_panel, [panel = m_panel] { panel->quickWidget()->setFocus(); });
                }
            }
            break;
        case QEvent::Hide:
        case QEvent::ShowToParent:
        case QEvent::HideToParent:
        case QEvent::EnabledChange:
            scheduleRefresh();
            break;
        default:
            break;
        }
        return QObject::eventFilter(watched, event);
    }

    void QuickUnlockScreen::scheduleRefresh()
    {
        if (m_refreshPending) {
            return;
        }
        m_refreshPending = true;
        QTimer::singleShot(0, this, [this] {
            m_refreshPending = false;
            const auto previous = m_state;
            m_state = state();
            if (m_state != previous) {
                emit stateChanged();
            }
        });
    }

    QVariantMap QuickUnlockScreen::state() const
    {
        QVariantMap map;
        if (!m_openWidget) {
            return map;
        }
        auto form = child<QWidget>("formContainer");
        auto shown = [form](QWidget* widget) { return widget && form && widget->isVisibleTo(form); };

        const auto db = m_openWidget->database();
        auto title = QCoreApplication::translate("DatabaseOpenWidget", "Unlock KeePassXC Database");
        if (db && !db->publicName().isEmpty()) {
            title = db->publicName();
        }
        map.insert(QStringLiteral("title"), title);
        map.insert(QStringLiteral("fileName"), m_openWidget->filename());
        map.insert(QStringLiteral("icon"), db ? db->publicIcon() : -1);
        map.insert(QStringLiteral("color"), db ? db->publicColor() : QString());

        auto stack = child<QStackedWidget>("centralStack");
        map.insert(QStringLiteral("quickUnlock"), m_openWidget->isOnQuickUnlockScreen());
        map.insert(QStringLiteral("busy"), m_openWidget->unlockingDatabase() || (stack && !stack->isEnabled()));

        auto quickButton = child<QPushButton>("quickUnlockButton");
        auto resetButton = child<QPushButton>("resetQuickUnlockButton");
        map.insert(QStringLiteral("quickUnlockText"), quickButton ? quickButton->text() : QString());
        map.insert(QStringLiteral("resetQuickUnlockText"), resetButton ? resetButton->text() : QString());

        auto keyFile = child<PasswordWidget>("keyFileLineEdit");
        map.insert(QStringLiteral("hasKeyFile"), keyFile && !keyFile->text().isEmpty());

        auto component = child<QWidget>("hardwareKeyComponent");
        auto check = child<QCheckBox>("useHardwareKeyCheckBox");
        auto combo = child<QComboBox>("hardwareKeyCombo");
        auto progress = child<QWidget>("hardwareKeyProgress");
        auto noKeys = child<QLabel>("noHardwareKeysFoundLabel");
        QStringList keys;
        for (int i = 0; combo && i < combo->count(); ++i) {
            keys << combo->itemText(i);
        }
        map.insert(QStringLiteral("hardwareKeyAvailable"), shown(component) && check);
        map.insert(QStringLiteral("hardwareKeys"), keys);
        map.insert(QStringLiteral("hardwareKeyIndex"), combo ? combo->currentIndex() : -1);
        map.insert(QStringLiteral("useHardwareKey"), check && check->isChecked());
        map.insert(QStringLiteral("hardwareKeyLabel"), check ? check->text() : QString());
        map.insert(QStringLiteral("hardwareKeyBusy"), shown(progress));
        map.insert(QStringLiteral("hardwareKeyMessage"), shown(noKeys) ? noKeys->text() : QString());

        auto message = child<MessageWidget>("messageWidget");
        if (message && message->isVisibleTo(m_openWidget) && !message->text().isEmpty()) {
            map.insert(QStringLiteral("message"),
                       QVariantMap{{QStringLiteral("text"), message->text()},
                                   {QStringLiteral("type"), messageType(message->messageType())}});
        }
        return map;
    }

    bool QuickUnlockScreen::capsLockOn() const
    {
        return osUtils->isCapslockEnabled();
    }

    void QuickUnlockScreen::setPasswordInput(QQuickItem* input)
    {
        m_passwordInput = qobject_cast<SecretInput*>(input);
        syncPasswordFromWidget();
    }

    void QuickUnlockScreen::passwordEdited()
    {
        auto password = child<PasswordWidget>("editPassword");
        if (!password || !m_passwordInput) {
            return;
        }
        m_writingPassword = true;
        password->setText(m_passwordInput->secret());
        m_writingPassword = false;
    }

    // The standard field changed on its own (cleared after unlocking, on load, by the hide timer): follow it
    void QuickUnlockScreen::syncPasswordFromWidget()
    {
        auto password = child<PasswordWidget>("editPassword");
        if (m_writingPassword || !password || !m_passwordInput) {
            return;
        }
        const auto text = password->text();
        // Does nothing when it already holds this text
        m_passwordInput->setSecret(text);
        if (text.isEmpty()) {
            emit focusPassword();
        }
    }

    void QuickUnlockScreen::unlock()
    {
        auto buttons = child<QDialogButtonBox>("buttonBox");
        auto ok = buttons ? buttons->button(QDialogButtonBox::Ok) : nullptr;
        if (!ok || !ok->isEnabled() || m_openWidget->unlockingDatabase()) {
            return;
        }
        passwordEdited();
        ok->click();
        scheduleRefresh();
    }

    void QuickUnlockScreen::browseKeyFile()
    {
        if (auto button = child<QPushButton>("buttonBrowseFile")) {
            button->click();
        }
    }

    void QuickUnlockScreen::clearKeyFile()
    {
        if (auto keyFile = child<PasswordWidget>("keyFileLineEdit")) {
            keyFile->clear();
        }
    }

    void QuickUnlockScreen::setUseHardwareKey(bool use)
    {
        auto check = child<QCheckBox>("useHardwareKeyCheckBox");
        if (check && check->isEnabled()) {
            check->setChecked(use);
        }
    }

    void QuickUnlockScreen::setHardwareKeyIndex(int index)
    {
        auto combo = child<QComboBox>("hardwareKeyCombo");
        if (combo && index >= 0 && index < combo->count()) {
            combo->setCurrentIndex(index);
        }
    }

    void QuickUnlockScreen::refreshHardwareKeys()
    {
        auto button = child<QPushButton>("refreshHardwareKeys");
        if (button && button->isEnabled()) {
            button->click();
        }
    }

    void QuickUnlockScreen::quickUnlock()
    {
        if (m_openWidget) {
            m_openWidget->triggerQuickUnlock();
        }
    }

    void QuickUnlockScreen::resetQuickUnlock()
    {
        // Same as the standard "Reset" button
        if (m_openWidget) {
            m_openWidget->resetQuickUnlock();
        }
    }

    void QuickUnlockScreen::escape()
    {
        if (!m_openWidget) {
            return;
        }
        // On the quick unlock page Escape is the shortcut of the hidden "Reset" button
        if (m_openWidget->isOnQuickUnlockScreen()) {
            resetQuickUnlock();
            return;
        }
        QKeyEvent press(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
        QCoreApplication::sendEvent(m_openWidget, &press);
    }

    void QuickUnlockScreen::closeMessage()
    {
        if (auto message = child<MessageWidget>("messageWidget")) {
            message->hideMessage();
        }
    }
} // namespace ModernUI
