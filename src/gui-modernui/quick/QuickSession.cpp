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

#include "QuickSession.h"

#include <QObject>
#include <QThread>
#include <QTimer>
#include <QVariant>

namespace ModernUI
{
    namespace
    {
        const char* const RetiredProperty = "_kpxcModernSessionRetired";
        // How often a retired session checks whether the nested event loops are gone
        constexpr int RetryMs = 50;

        // Nesting of event loops when the session was opened: 1 with the application's loop running, 0 where
        // there is none (tests)
        const char* const LevelProperty = "_kpxcModernSessionLevel";

        void destroyWhenIdle(const QPointer<QObject>& session)
        {
            if (!session) {
                return;
            }
            // Deeper than when the session was opened means a dialog or another wait that some method
            // further up the stack has not returned from: that method may belong to this session.
            const auto opened = session->property(LevelProperty);
            // Never above 1 (the application's loop): a session opened from a context menu is opened
            // inside that menu's own loop, which is gone long before the session has dialogs of its own.
            const int idleLevel = opened.isValid() ? qMin(1, opened.toInt()) : 1;
            if (QThread::currentThread()->loopLevel() <= idleLevel) {
                session->deleteLater();
                return;
            }
            QTimer::singleShot(RetryMs, session.data(), [session] { destroyWhenIdle(session); });
        }
    } // namespace

    void Session::adopt(QObject* session)
    {
        if (session) {
            session->setProperty(LevelProperty, QThread::currentThread()->loopLevel());
        }
    }

    void Session::retire(QObject* session)
    {
        if (!session || session->property(RetiredProperty).toBool()) {
            return;
        }
        session->setProperty(RetiredProperty, true);
        const QPointer<QObject> guarded(session);
        // Never synchronously: the caller is often a slot of the session itself (its own "finished")
        QTimer::singleShot(0, session, [guarded] { destroyWhenIdle(guarded); });
    }

    bool Session::isRetired(const QObject* session)
    {
        if (!session) {
            return true;
        }
        // A part of a session (the icon library of an editor, the security page of the database
        // settings) is closed with the session that owns it
        for (auto object = session; object; object = object->parent()) {
            if (object->property(RetiredProperty).toBool()) {
                return true;
            }
        }
        return false;
    }

    SessionCall::SessionCall(const QObject* session)
        : m_session(session)
    {
    }

    bool SessionCall::abandoned() const
    {
        return Session::isRetired(m_session.data());
    }
} // namespace ModernUI
