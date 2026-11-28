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

#ifndef KEEPASSXC_MODERNUI_SECRETINPUT_H
#define KEEPASSXC_MODERNUI_SECRETINPUT_H

#include <QColor>
#include <QFont>
#include <QQuickPaintedItem>
#include <QTimer>

#include <botan/secmem.h>

namespace ModernUI
{
    /**
     * Single-line input for a secret typed by the user (the database password on the unlock screen).
     *
     * Unlike a QML TextField, the typed text is not reachable from QML at all: there is no text property,
     * no selected text, no signal carrying it, and nothing is given to input methods or to accessibility
     * (only that the field is a password field, and its length). QML sees the length and gets edited() and
     * accepted(). C++ reads the value with secret().
     *
     * The text lives in one buffer that is wiped when characters are removed, when it grows (the old block
     * is wiped before it is freed) and when the item is destroyed. There is no undo history, and no copy or
     * cut. While not revealed, one dot per character is drawn; the characters are only laid out when revealed.
     * QML type: Modern.SecretInput (registered by QuickDatabaseView).
     */
    class SecretInput : public QQuickPaintedItem
    {
        Q_OBJECT
        Q_PROPERTY(int length READ length NOTIFY lengthChanged)
        Q_PROPERTY(bool revealed READ revealed WRITE setRevealed NOTIFY revealedChanged)
        Q_PROPERTY(QString placeholderText READ placeholderText WRITE setPlaceholderText NOTIFY appearanceChanged)
        Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY appearanceChanged)
        Q_PROPERTY(QColor placeholderColor READ placeholderColor WRITE setPlaceholderColor NOTIFY appearanceChanged)
        Q_PROPERTY(QColor selectionColor READ selectionColor WRITE setSelectionColor NOTIFY appearanceChanged)
        Q_PROPERTY(QFont font READ font WRITE setFont NOTIFY appearanceChanged)
        Q_PROPERTY(QFont revealedFont READ revealedFont WRITE setRevealedFont NOTIFY appearanceChanged)

    public:
        // Same limit as QLineEdit
        static constexpr int MaxLength = 32767;

        explicit SecretInput(QQuickItem* parent = nullptr);
        ~SecretInput() override;

        int length() const;
        bool revealed() const;
        void setRevealed(bool revealed);
        QString placeholderText() const;
        void setPlaceholderText(const QString& text);
        QColor color() const;
        void setColor(const QColor& color);
        QColor placeholderColor() const;
        void setPlaceholderColor(const QColor& color);
        QColor selectionColor() const;
        void setSelectionColor(const QColor& color);
        QFont font() const;
        void setFont(const QFont& font);
        QFont revealedFont() const;
        void setRevealedFont(const QFont& font);

        // C++ only (not invokable): the value, and replacing it without emitting edited()
        QString secret() const;
        void setSecret(const QString& text);

        Q_INVOKABLE void clear();
        Q_INVOKABLE void selectAll();

        void paint(QPainter* painter) override;
        QVariant inputMethodQuery(Qt::InputMethodQuery query) const override;

    signals:
        void lengthChanged();
        void revealedChanged();
        void appearanceChanged();
        // The user changed the text (typing, deleting, pasting)
        void edited();
        // Return or Enter
        void accepted();

    protected:
        void keyPressEvent(QKeyEvent* event) override;
        void inputMethodEvent(QInputMethodEvent* event) override;
        void mousePressEvent(QMouseEvent* event) override;
        void mouseMoveEvent(QMouseEvent* event) override;
        void mouseReleaseEvent(QMouseEvent* event) override;
        void mouseDoubleClickEvent(QMouseEvent* event) override;
        void focusInEvent(QFocusEvent* event) override;
        void focusOutEvent(QFocusEvent* event) override;
        void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;

    private:
        bool hasSelection() const;
        int selectionStart() const;
        int selectionEnd() const;
        // Steps over surrogate pairs
        int previous(int position) const;
        int next(int position) const;
        void moveCursor(int position, bool select);
        // Replaces [start, end) with text; returns false when nothing changed
        bool replace(int start, int end, QStringView text);
        void insert(QStringView text);
        bool removeSelection();
        void changed(bool byUser, int oldLength);
        // A view on the buffer, without copying it
        QString view(int length) const;
        qreal dotPitch() const;
        qreal offsetOf(int position) const;
        int positionAt(qreal x) const;
        void keepCursorVisible();
        void restartBlink();
        void updateImplicitSize();

        // Always zero after m_length; grows by replacing the block (the old one is wiped when freed)
        Botan::secure_vector<char16_t> m_buffer;
        int m_length = 0;
        int m_cursor = 0;
        int m_anchor = 0;
        // Composition in progress (input methods): shown after the cursor, as dots unless revealed
        Botan::secure_vector<char16_t> m_preedit;
        bool m_revealed = false;
        bool m_cursorOn = false;
        bool m_dragging = false;
        qreal m_scroll = 0;
        QString m_placeholder;
        QColor m_color;
        QColor m_placeholderColor;
        QColor m_selectionColor;
        QFont m_font;
        QFont m_revealedFont;
        QTimer m_blink;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_SECRETINPUT_H
