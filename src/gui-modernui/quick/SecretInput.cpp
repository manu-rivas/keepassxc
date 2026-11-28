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

#include "SecretInput.h"

#include <QClipboard>
#include <QCursor>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QStyleHints>

#include <cstring>

namespace ModernUI
{
    namespace
    {
        constexpr int InitialCapacity = 64;
        constexpr qreal CursorWidth = 1.5;

        const QChar* chars(const char16_t* data)
        {
            return reinterpret_cast<const QChar*>(data);
        }

        // Pasted or composed text: a single line
        QString singleLine(const QString& text)
        {
            QString line;
            line.reserve(text.size());
            for (const auto c : text) {
                if (c != QLatin1Char('\n') && c != QLatin1Char('\r') && c != QChar::LineSeparator
                    && c != QChar::ParagraphSeparator) {
                    line.append(c);
                }
            }
            return line;
        }
    } // namespace

    SecretInput::SecretInput(QQuickItem* parent)
        : QQuickPaintedItem(parent)
        , m_buffer(InitialCapacity, 0)
    {
        setAntialiasing(true);
        setFlag(ItemAcceptsInputMethod, true);
        setAcceptedMouseButtons(Qt::LeftButton);
        setActiveFocusOnTab(true);
        setCursor(Qt::IBeamCursor);
        connect(&m_blink, &QTimer::timeout, this, [this] {
            m_cursorOn = !m_cursorOn;
            update();
        });
        updateImplicitSize();
    }

    // The buffers wipe themselves when freed (Botan::secure_allocator)
    SecretInput::~SecretInput() = default;

    int SecretInput::length() const
    {
        return m_length;
    }

    bool SecretInput::revealed() const
    {
        return m_revealed;
    }

    void SecretInput::setRevealed(bool revealed)
    {
        if (m_revealed == revealed) {
            return;
        }
        m_revealed = revealed;
        m_scroll = 0;
        keepCursorVisible();
        update();
        emit revealedChanged();
    }

    QString SecretInput::placeholderText() const
    {
        return m_placeholder;
    }

    void SecretInput::setPlaceholderText(const QString& text)
    {
        if (m_placeholder != text) {
            m_placeholder = text;
            update();
            emit appearanceChanged();
        }
    }

    QColor SecretInput::color() const
    {
        return m_color;
    }

    void SecretInput::setColor(const QColor& color)
    {
        if (m_color != color) {
            m_color = color;
            update();
            emit appearanceChanged();
        }
    }

    QColor SecretInput::placeholderColor() const
    {
        return m_placeholderColor;
    }

    void SecretInput::setPlaceholderColor(const QColor& color)
    {
        if (m_placeholderColor != color) {
            m_placeholderColor = color;
            update();
            emit appearanceChanged();
        }
    }

    QColor SecretInput::selectionColor() const
    {
        return m_selectionColor;
    }

    void SecretInput::setSelectionColor(const QColor& color)
    {
        if (m_selectionColor != color) {
            m_selectionColor = color;
            update();
            emit appearanceChanged();
        }
    }

    QFont SecretInput::font() const
    {
        return m_font;
    }

    void SecretInput::setFont(const QFont& font)
    {
        if (m_font != font) {
            m_font = font;
            updateImplicitSize();
            update();
            emit appearanceChanged();
        }
    }

    QFont SecretInput::revealedFont() const
    {
        return m_revealedFont;
    }

    void SecretInput::setRevealedFont(const QFont& font)
    {
        if (m_revealedFont != font) {
            m_revealedFont = font;
            updateImplicitSize();
            update();
            emit appearanceChanged();
        }
    }

    void SecretInput::updateImplicitSize()
    {
        // Height only; the width is given by the layout, not by the text
        setImplicitHeight(qMax(QFontMetricsF(m_font).height(), QFontMetricsF(m_revealedFont).height()) + 4);
        setImplicitWidth(160);
    }

    QString SecretInput::view(int length) const
    {
        return QString::fromRawData(chars(m_buffer.data()), qBound(0, length, m_length));
    }

    QString SecretInput::secret() const
    {
        return QString(chars(m_buffer.data()), m_length);
    }

    void SecretInput::setSecret(const QString& text)
    {
        const auto line = text.left(MaxLength);
        if (QStringView(line) == QStringView(chars(m_buffer.data()), m_length)) {
            return;
        }
        const int oldLength = m_length;
        m_preedit.clear();
        replace(0, m_length, line);
        changed(false, oldLength);
    }

    void SecretInput::clear()
    {
        if (m_length == 0 && m_preedit.empty()) {
            return;
        }
        const int oldLength = m_length;
        m_preedit.clear();
        replace(0, m_length, QStringView());
        changed(true, oldLength);
    }

    void SecretInput::selectAll()
    {
        m_anchor = 0;
        m_cursor = m_length;
        keepCursorVisible();
        update();
    }

    bool SecretInput::hasSelection() const
    {
        return m_anchor != m_cursor;
    }

    int SecretInput::selectionStart() const
    {
        return qMin(m_anchor, m_cursor);
    }

    int SecretInput::selectionEnd() const
    {
        return qMax(m_anchor, m_cursor);
    }

    int SecretInput::previous(int position) const
    {
        if (position <= 0) {
            return 0;
        }
        --position;
        if (position > 0 && QChar::isLowSurrogate(m_buffer[position])
            && QChar::isHighSurrogate(m_buffer[position - 1])) {
            --position;
        }
        return position;
    }

    int SecretInput::next(int position) const
    {
        if (position >= m_length) {
            return m_length;
        }
        if (position + 1 < m_length && QChar::isHighSurrogate(m_buffer[position])
            && QChar::isLowSurrogate(m_buffer[position + 1])) {
            return position + 2;
        }
        return position + 1;
    }

    void SecretInput::moveCursor(int position, bool select)
    {
        m_cursor = qBound(0, position, m_length);
        if (!select) {
            m_anchor = m_cursor;
        }
        keepCursorVisible();
        restartBlink();
        update();
        updateInputMethod(Qt::ImCursorRectangle);
    }

    bool SecretInput::replace(int start, int end, QStringView text)
    {
        start = qBound(0, start, m_length);
        end = qBound(start, end, m_length);
        const int removed = end - start;
        const int inserted = qMin(int(text.size()), MaxLength - (m_length - removed));
        if (removed == 0 && inserted <= 0) {
            return false;
        }
        const int added = qMax(0, inserted);
        const int newLength = m_length - removed + added;
        const int tail = m_length - end;

        if (newLength > int(m_buffer.size())) {
            // A new block; the old one is wiped when it is freed
            Botan::secure_vector<char16_t> bigger(qMax(newLength, int(m_buffer.size()) * 2), 0);
            std::memcpy(bigger.data(), m_buffer.data(), sizeof(char16_t) * m_length);
            m_buffer.swap(bigger);
        }
        auto data = m_buffer.data();
        if (tail > 0 && added != removed) {
            std::memmove(data + start + added, data + end, sizeof(char16_t) * tail);
        }
        if (added > 0) {
            std::memcpy(data + start, text.utf16(), sizeof(char16_t) * added);
        }
        if (newLength < m_length) {
            // Nothing of the removed text stays behind the end
            std::fill(data + newLength, data + m_length, char16_t(0));
        }
        m_length = newLength;
        m_cursor = m_anchor = start + added;
        return true;
    }

    bool SecretInput::removeSelection()
    {
        return hasSelection() && replace(selectionStart(), selectionEnd(), QStringView());
    }

    void SecretInput::insert(QStringView text)
    {
        replace(selectionStart(), selectionEnd(), text);
    }

    void SecretInput::changed(bool byUser, int oldLength)
    {
        keepCursorVisible();
        restartBlink();
        update();
        updateInputMethod(Qt::ImCursorRectangle);
        if (oldLength != m_length) {
            emit lengthChanged();
        }
        if (byUser) {
            emit edited();
        }
    }

    qreal SecretInput::dotPitch() const
    {
        return QFontMetricsF(m_font).ascent() * 0.68;
    }

    // Distance from the start of the text to the given position (without the composition)
    qreal SecretInput::offsetOf(int position) const
    {
        position = qBound(0, position, m_length);
        if (!m_revealed) {
            return position * dotPitch();
        }
        return QFontMetricsF(m_revealedFont).horizontalAdvance(view(position));
    }

    int SecretInput::positionAt(qreal x) const
    {
        x += m_scroll;
        if (!m_revealed) {
            int position = qBound(0, qRound(x / dotPitch()), m_length);
            if (position > 0 && position < m_length && QChar::isLowSurrogate(m_buffer[position])) {
                ++position;
            }
            return position;
        }
        int best = 0;
        qreal bestDistance = qAbs(x);
        for (int position = next(0); position <= m_length; position = next(position)) {
            const qreal distance = qAbs(offsetOf(position) - x);
            if (distance < bestDistance) {
                best = position;
                bestDistance = distance;
            }
            if (position == m_length) {
                break;
            }
        }
        return best;
    }

    void SecretInput::keepCursorVisible()
    {
        const qreal preedit =
            m_preedit.empty()
                ? 0
                : (m_revealed
                       ? QFontMetricsF(m_revealedFont)
                             .horizontalAdvance(QString::fromRawData(chars(m_preedit.data()), int(m_preedit.size())))
                       : m_preedit.size() * dotPitch());
        const qreal cursor = offsetOf(m_cursor) + preedit;
        const qreal total = offsetOf(m_length) + preedit;
        const qreal room = qMax<qreal>(1, width() - CursorWidth - 1);
        if (cursor - m_scroll > room) {
            m_scroll = cursor - room;
        } else if (cursor - m_scroll < 0) {
            m_scroll = cursor;
        }
        m_scroll = qBound<qreal>(0, m_scroll, qMax<qreal>(0, total - room));
    }

    void SecretInput::restartBlink()
    {
        if (!hasActiveFocus()) {
            m_blink.stop();
            m_cursorOn = false;
            return;
        }
        m_cursorOn = true;
        const int flash = QGuiApplication::styleHints()->cursorFlashTime();
        if (flash > 0) {
            m_blink.start(flash / 2);
        } else {
            m_blink.stop();
        }
    }

    void SecretInput::paint(QPainter* painter)
    {
        const QRectF area = boundingRect();
        painter->setClipRect(area);
        const qreal middle = area.center().y();
        const int preeditLength = int(m_preedit.size());

        if (m_length == 0 && preeditLength == 0) {
            painter->setFont(m_font);
            painter->setPen(m_placeholderColor);
            painter->drawText(area, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, m_placeholder);
        }

        const QFontMetricsF metrics(m_revealed ? m_revealedFont : m_font);
        const qreal lineHeight = metrics.height();
        const QRectF line(0, middle - lineHeight / 2, area.width(), lineHeight);

        if (hasSelection()) {
            const qreal left = offsetOf(selectionStart()) - m_scroll;
            const qreal right = offsetOf(selectionEnd()) - m_scroll;
            painter->fillRect(QRectF(left, line.top(), right - left, line.height()), m_selectionColor);
        }

        qreal cursorX = 0;
        if (!m_revealed) {
            // One dot per character: the characters themselves are not laid out
            const qreal pitch = dotPitch();
            const qreal radius = pitch * 0.30;
            painter->setPen(Qt::NoPen);
            painter->setBrush(m_color);
            const int count = m_length + preeditLength;
            const int first = qMax(0, int(m_scroll / pitch) - 1);
            const int last = qMin(count, int((m_scroll + area.width()) / pitch) + 2);
            for (int i = first; i < last; ++i) {
                painter->drawEllipse(QPointF(i * pitch + pitch / 2 - m_scroll, middle), radius, radius);
            }
            cursorX = (m_cursor + preeditLength) * pitch - m_scroll;
        } else {
            painter->setFont(m_revealedFont);
            painter->setPen(m_color);
            const int flags = Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine;
            qreal x = -m_scroll;
            auto draw = [&](const QString& text, bool composing) {
                if (text.isEmpty()) {
                    return;
                }
                const qreal advance = metrics.horizontalAdvance(text);
                painter->drawText(QRectF(x, line.top(), advance + 1, line.height()), flags, text);
                if (composing) {
                    painter->fillRect(QRectF(x, line.bottom() - 1, advance, 1), m_color);
                }
                x += advance;
            };
            // Views on the buffers; no copy of the text is made to draw it
            draw(view(m_cursor), false);
            draw(QString::fromRawData(chars(m_preedit.data()), preeditLength), true);
            cursorX = x;
            draw(QString::fromRawData(chars(m_buffer.data()) + m_cursor, m_length - m_cursor), false);
        }

        if (m_cursorOn && hasActiveFocus() && !hasSelection()) {
            painter->fillRect(QRectF(cursorX, line.top(), CursorWidth, line.height()), m_color);
        }
    }

    void SecretInput::keyPressEvent(QKeyEvent* event)
    {
        const int key = event->key();
        const int oldLength = m_length;
        auto is = [event](QKeySequence::StandardKey standard) { return event->matches(standard); };

        if (key == Qt::Key_Return || key == Qt::Key_Enter) {
            emit accepted();
            event->accept();
            return;
        }
        if (key == Qt::Key_Tab || key == Qt::Key_Backtab || key == Qt::Key_Escape) {
            event->ignore();
            return;
        }

        bool edit = false;
        if (is(QKeySequence::SelectAll)) {
            selectAll();
        } else if (is(QKeySequence::Paste)) {
            const auto text = singleLine(QGuiApplication::clipboard()->text());
            if (!text.isEmpty()) {
                insert(text);
                edit = true;
            }
        } else if (is(QKeySequence::Copy) || is(QKeySequence::Cut) || is(QKeySequence::Undo)
                   || is(QKeySequence::Redo)) {
            // Refused: a secret is not copied out of its field and keeps no history
        } else if (is(QKeySequence::MoveToPreviousChar)) {
            moveCursor(hasSelection() ? selectionStart() : previous(m_cursor), false);
        } else if (is(QKeySequence::MoveToNextChar)) {
            moveCursor(hasSelection() ? selectionEnd() : next(m_cursor), false);
        } else if (is(QKeySequence::SelectPreviousChar)) {
            moveCursor(previous(m_cursor), true);
        } else if (is(QKeySequence::SelectNextChar)) {
            moveCursor(next(m_cursor), true);
        } else if (is(QKeySequence::MoveToStartOfLine) || is(QKeySequence::MoveToStartOfBlock)
                   || is(QKeySequence::MoveToStartOfDocument) || is(QKeySequence::MoveToPreviousWord)
                   || is(QKeySequence::MoveToPreviousLine)) {
            // No word stops: they would tell where the words of the secret are
            moveCursor(0, false);
        } else if (is(QKeySequence::MoveToEndOfLine) || is(QKeySequence::MoveToEndOfBlock)
                   || is(QKeySequence::MoveToEndOfDocument) || is(QKeySequence::MoveToNextWord)
                   || is(QKeySequence::MoveToNextLine)) {
            moveCursor(m_length, false);
        } else if (is(QKeySequence::SelectStartOfLine) || is(QKeySequence::SelectStartOfBlock)
                   || is(QKeySequence::SelectStartOfDocument) || is(QKeySequence::SelectPreviousWord)
                   || is(QKeySequence::SelectPreviousLine)) {
            moveCursor(0, true);
        } else if (is(QKeySequence::SelectEndOfLine) || is(QKeySequence::SelectEndOfBlock)
                   || is(QKeySequence::SelectEndOfDocument) || is(QKeySequence::SelectNextWord)
                   || is(QKeySequence::SelectNextLine)) {
            moveCursor(m_length, true);
        } else if (is(QKeySequence::DeleteStartOfWord) || is(QKeySequence::DeleteCompleteLine)) {
            edit = removeSelection() || replace(0, m_cursor, QStringView());
        } else if (is(QKeySequence::DeleteEndOfWord) || is(QKeySequence::DeleteEndOfLine)) {
            edit = removeSelection() || replace(m_cursor, m_length, QStringView());
        } else if (key == Qt::Key_Backspace) {
            edit = removeSelection() || replace(previous(m_cursor), m_cursor, QStringView());
        } else if (key == Qt::Key_Delete) {
            edit = removeSelection() || replace(m_cursor, next(m_cursor), QStringView());
        } else {
            // Typed text, as QLineEdit accepts it: printable, and not a Ctrl shortcut (Ctrl+Alt is AltGr)
            const auto text = event->text();
            const auto modifiers = event->modifiers() & ~Qt::KeypadModifier;
            const bool shortcut = (modifiers & Qt::ControlModifier) && !(modifiers & Qt::AltModifier);
            if (text.isEmpty() || shortcut || !text.at(0).isPrint()) {
                event->ignore();
                return;
            }
            insert(text);
            edit = true;
        }

        if (edit) {
            changed(true, oldLength);
        }
        event->accept();
    }

    void SecretInput::inputMethodEvent(QInputMethodEvent* event)
    {
        const int oldLength = m_length;
        bool edit = false;
        const auto commit = singleLine(event->commitString());
        const auto preedit = event->preeditString();
        if (!commit.isEmpty() || !preedit.isEmpty()) {
            edit = removeSelection();
        }
        if (!commit.isEmpty()) {
            insert(commit);
            edit = true;
        }
        m_preedit.assign(preedit.utf16(), preedit.utf16() + preedit.size());
        changed(edit, oldLength);
        event->accept();
    }

    QVariant SecretInput::inputMethodQuery(Qt::InputMethodQuery query) const
    {
        switch (query) {
        case Qt::ImEnabled:
            return true;
        case Qt::ImHints:
            // Always a hidden field for input methods, also while revealed on screen: no prediction, no
            // learning, no dictionary
            return int(Qt::ImhHiddenText | Qt::ImhSensitiveData | Qt::ImhNoPredictiveText | Qt::ImhNoAutoUppercase);
        case Qt::ImCursorRectangle: {
            const qreal height = QFontMetricsF(m_font).height();
            const qreal x = (m_revealed ? offsetOf(m_cursor) : m_cursor * dotPitch()) - m_scroll;
            return QRectF(x, (this->height() - height) / 2, CursorWidth, height);
        }
        case Qt::ImFont:
            return m_font;
        case Qt::ImMaximumTextLength:
            return MaxLength;
        // The text is never given to an input method
        case Qt::ImCursorPosition:
        case Qt::ImAnchorPosition:
            return 0;
        case Qt::ImSurroundingText:
        case Qt::ImCurrentSelection:
        case Qt::ImTextBeforeCursor:
        case Qt::ImTextAfterCursor:
            return QString();
        default:
            return QQuickPaintedItem::inputMethodQuery(query);
        }
    }

    void SecretInput::mousePressEvent(QMouseEvent* event)
    {
        forceActiveFocus(Qt::MouseFocusReason);
        m_dragging = true;
        moveCursor(positionAt(event->position().x()), event->modifiers().testFlag(Qt::ShiftModifier));
        event->accept();
    }

    void SecretInput::mouseMoveEvent(QMouseEvent* event)
    {
        if (m_dragging) {
            moveCursor(positionAt(event->position().x()), true);
        }
        event->accept();
    }

    void SecretInput::mouseReleaseEvent(QMouseEvent* event)
    {
        m_dragging = false;
        event->accept();
    }

    void SecretInput::mouseDoubleClickEvent(QMouseEvent* event)
    {
        m_dragging = false;
        selectAll();
        event->accept();
    }

    void SecretInput::focusInEvent(QFocusEvent* event)
    {
        QQuickPaintedItem::focusInEvent(event);
        if (event->reason() == Qt::TabFocusReason || event->reason() == Qt::BacktabFocusReason) {
            selectAll();
        }
        restartBlink();
        update();
    }

    void SecretInput::focusOutEvent(QFocusEvent* event)
    {
        QQuickPaintedItem::focusOutEvent(event);
        m_dragging = false;
        m_preedit.clear();
        m_anchor = m_cursor;
        restartBlink();
        update();
    }

    void SecretInput::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry)
    {
        QQuickPaintedItem::geometryChange(newGeometry, oldGeometry);
        keepCursorVisible();
        update();
    }
} // namespace ModernUI
