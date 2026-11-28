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

#ifndef KEEPASSXC_MODERNUI_QUICKUNLOCKSCREEN_H
#define KEEPASSXC_MODERNUI_QUICKUNLOCKSCREEN_H

#include <QObject>
#include <QPointer>
#include <QVariantList>
#include <QVariantMap>

class DatabaseOpenWidget;
class QQuickItem;

namespace ModernUI
{
    class QuickPanel;
    class SecretInput;

    /**
     * Unlock screen of the Modern UI (context property "unlock" of UnlockScreen.qml).
     *
     * Security-sensitive, presentation only. The QML page is drawn over the standard DatabaseOpenWidget, whose
     * form is hidden but stays the only place where unlocking happens: the password typed in QML is copied
     * into the hidden password field, and Unlock, key file, hardware key, quick unlock and Escape press the
     * standard widget's own buttons or keys. Building the composite key, opening the database, quick unlock,
     * YubiKey polling, the "empty password" and version prompts, remembered key files and the form clearing
     * on hide are all upstream code, unchanged.
     *
     * Secrets: the password is typed into a SecretInput (a C++ item whose text QML cannot read, kept in one
     * buffer that is wiped) and lives in the hidden standard field exactly as long as it does in the Classic
     * UI (cleared on success, on lock and by the hide timer; the input follows). It is never a QML property,
     * never returned to QML and never logged. The key file
     * path is masked in the standard UI and is not exposed either (only whether one is set).
     *
     * state: {title, fileName, icon (database icon number or -1), color, quickUnlock, quickUnlockText,
     *   resetQuickUnlockText, busy, hasKeyFile,
     *   hardwareKeyAvailable, hardwareKeys: [label], hardwareKeyIndex, useHardwareKey, hardwareKeyBusy,
     *   hardwareKeyLabel, hardwareKeyMessage, message: {text, type ("positive" | "information" | "warning" | "error")}}
     */
    class QuickUnlockScreen : public QObject
    {
        Q_OBJECT
        Q_PROPERTY(QVariantMap state READ state NOTIFY stateChanged)

    public:
        // Draws the Modern unlock page over the standard one (idempotent). Returns nullptr when the QML scene
        // cannot be loaded; the standard page then stays.
        static QuickUnlockScreen* install(DatabaseOpenWidget* openWidget);

        QVariantMap state() const;

        // The password input (a SecretInput), registered once; its text is mirrored into the hidden standard field
        Q_INVOKABLE void setPasswordInput(QQuickItem* input);
        Q_INVOKABLE void passwordEdited();
        Q_INVOKABLE void unlock();
        Q_INVOKABLE void browseKeyFile();
        Q_INVOKABLE void clearKeyFile();
        Q_INVOKABLE void setUseHardwareKey(bool use);
        Q_INVOKABLE void setHardwareKeyIndex(int index);
        Q_INVOKABLE void refreshHardwareKeys();
        Q_INVOKABLE void quickUnlock();
        Q_INVOKABLE void resetQuickUnlock();
        // Escape: the standard "press Escape again to close" behavior
        Q_INVOKABLE void escape();
        Q_INVOKABLE void closeMessage();
        // Caps Lock state, for the warning PasswordWidget shows in the Classic page
        Q_INVOKABLE bool capsLockOn() const;

    signals:
        void stateChanged();
        // The standard page asked for focus on the password (load, failed unlock)
        void focusPassword();

    protected:
        bool eventFilter(QObject* watched, QEvent* event) override;

    private:
        explicit QuickUnlockScreen(DatabaseOpenWidget* openWidget);
        void scheduleRefresh();
        void syncPasswordFromWidget();
        template <typename T> T* child(const char* name) const;

        QPointer<DatabaseOpenWidget> m_openWidget;
        QPointer<SecretInput> m_passwordInput;
        QuickPanel* m_panel = nullptr;
        QVariantMap m_state;
        bool m_refreshPending = false;
        bool m_writingPassword = false;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_QUICKUNLOCKSCREEN_H
