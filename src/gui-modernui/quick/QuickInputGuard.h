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

#ifndef KEEPASSXC_MODERNUI_QUICKINPUTGUARD_H
#define KEEPASSXC_MODERNUI_QUICKINPUTGUARD_H

#include <QObject>
#include <QPointer>

class QQuickItem;

namespace ModernUI
{
    /**
     * Keyboard protection for the secret inputs of the Qt Quick scenes (context property "inputGuard").
     *
     * The Classic PasswordWidget turns on the platform's user input protection while it has focus (macOS
     * Secure Event Input, so other processes cannot observe the keystrokes). Qt Quick inputs are not
     * PasswordWidgets, so the secret inputs (PlainInput with secret set, protected field values) report their
     * focus here and get the same OSUtils::setUserInputProtection() call.
     *
     * Protection ends when the input loses focus, is hidden or destroyed, and while the application is not
     * active (it comes back with the application if the input still has focus). It is never left on without
     * a focused secret input.
     */
    class QuickInputGuard : public QObject
    {
        Q_OBJECT

    public:
        explicit QuickInputGuard(QObject* parent = nullptr);
        ~QuickInputGuard() override;

        Q_INVOKABLE void protect(QQuickItem* input, bool focused);
        // Whether protection is currently requested (for tests)
        bool active() const;

    private:
        void release();
        void setActive(bool active);

        QPointer<QQuickItem> m_input;
        bool m_active = false;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_QUICKINPUTGUARD_H
