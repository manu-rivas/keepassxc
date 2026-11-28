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

#ifndef KEEPASSXC_MODERNUI_QUICKSESSION_H
#define KEEPASSXC_MODERNUI_QUICKSESSION_H

#include <QPointer>

class QObject;

namespace ModernUI
{
    /**
     * Lifetime of the session objects behind the Qt Quick pages (entry and group editor, reports, database
     * and application settings, appearance).
     *
     * A session is closed from many places, some of them out of its control: the database locks, is
     * reloaded from disk, another page opens. That can happen while one of the session's own methods is
     * waiting in a nested event loop (a confirmation box, a file or color dialog, a key derivation
     * benchmark). QObject::deleteLater() would then destroy the session as soon as that nested loop turns
     * again, and the method would go on with a destroyed object once its dialog returns.
     *
     * retire() marks the session as closed at once and destroys it only when no nested event loop is
     * running, so no method ever continues on freed memory. A method that waited in a nested loop asks
     * SessionCall::abandoned() afterwards and stops when the session was closed meanwhile: nothing is
     * written, saved or applied on behalf of a page that is no longer there.
     */
    namespace Session
    {
        /// Called once for a new session, from the code that opens it
        void adopt(QObject* session);
        void retire(QObject* session);
        bool isRetired(const QObject* session);
    } // namespace Session

    /// Declared before a nested event loop; abandoned() tells afterwards whether the session was closed.
    class SessionCall
    {
    public:
        explicit SessionCall(const QObject* session);
        bool abandoned() const;

    private:
        QPointer<const QObject> m_session;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_QUICKSESSION_H
