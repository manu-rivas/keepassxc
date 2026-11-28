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

#include "QuickInputGuard.h"

#include <QGuiApplication>
#include <QQuickItem>

#include "gui/osutils/OSUtils.h"

namespace ModernUI
{
    QuickInputGuard::QuickInputGuard(QObject* parent)
        : QObject(parent)
    {
        connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
            if (state != Qt::ApplicationActive) {
                // Other applications get their keyboard back; the input is remembered
                setActive(false);
            } else if (m_input && m_input->hasActiveFocus()) {
                // Back in the application with the secret input still focused
                setActive(true);
            }
        });
    }

    QuickInputGuard::~QuickInputGuard()
    {
        release();
    }

    void QuickInputGuard::protect(QQuickItem* input, bool focused)
    {
        if (!input) {
            return;
        }
        if (!focused) {
            if (input == m_input) {
                release();
            }
            return;
        }
        if (m_input && m_input != input) {
            disconnect(m_input, nullptr, this, nullptr);
        }
        if (m_input != input) {
            m_input = input;
            connect(input, &QObject::destroyed, this, &QuickInputGuard::release);
            // The guard watches the focus itself: the scene only reports a blur while the input is still
            // marked secret, which is not the case when "protect value" is switched off with the field focused
            connect(input, &QQuickItem::activeFocusChanged, this, [this] {
                if (m_input && !m_input->hasActiveFocus()) {
                    release();
                }
            });
            connect(input, &QQuickItem::visibleChanged, this, [this] {
                if (m_input && !m_input->isVisible()) {
                    release();
                }
            });
        }
        setActive(true);
    }

    void QuickInputGuard::setActive(bool active)
    {
        if (m_active != active) {
            m_active = active;
            osUtils->setUserInputProtection(active);
        }
    }

    bool QuickInputGuard::active() const
    {
        return m_active;
    }

    void QuickInputGuard::release()
    {
        if (m_input) {
            disconnect(m_input, nullptr, this, nullptr);
            m_input.clear();
        }
        setActive(false);
    }
} // namespace ModernUI
