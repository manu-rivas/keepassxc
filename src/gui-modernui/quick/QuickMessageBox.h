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

#ifndef KEEPASSXC_MODERNUI_QUICKMESSAGEBOX_H
#define KEEPASSXC_MODERNUI_QUICKMESSAGEBOX_H

#include <QDialog>
#include <QVariantList>

#include "gui/MessageBox.h"

namespace ModernUI
{
    class QuickPanel;

    /**
     * The Modern UI's own questions and warnings, drawn in the Modern style instead of a native message box.
     *
     * Same calls and same answers as the standard MessageBox (a modal dialog; the call returns the button
     * chosen), for the prompts raised by the Modern UI's code. Prompts of the standard code are not touched.
     * The text is shown as plain text: it often names entries, groups or files of the database.
     *
     * Escape answers Cancel, No or Close when the prompt has one of them (or its only button); a prompt
     * without any of those has to be answered, as with the native box.
     */
    namespace QuickMessageBox
    {
        MessageBox::Button question(QWidget* parent,
                                    const QString& title,
                                    const QString& text,
                                    MessageBox::Buttons buttons = MessageBox::Yes | MessageBox::Cancel,
                                    MessageBox::Button defaultButton = MessageBox::Cancel);
        MessageBox::Button warning(QWidget* parent,
                                   const QString& title,
                                   const QString& text,
                                   MessageBox::Buttons buttons = MessageBox::Ok,
                                   MessageBox::Button defaultButton = MessageBox::Ok);
        MessageBox::Button critical(QWidget* parent,
                                    const QString& title,
                                    const QString& text,
                                    MessageBox::Buttons buttons = MessageBox::Ok,
                                    MessageBox::Button defaultButton = MessageBox::Ok);
        MessageBox::Button information(QWidget* parent,
                                       const QString& title,
                                       const QString& text,
                                       MessageBox::Buttons buttons = MessageBox::Ok,
                                       MessageBox::Button defaultButton = MessageBox::Ok);

        // Tests: answer through the standard MessageBox (and its setNextAnswer) instead of opening a dialog
        void setUseStandard(bool standard);
    } // namespace QuickMessageBox

    // The dialog (context property "dialog" of MessageDialog.qml)
    class QuickMessageDialog : public QDialog
    {
        Q_OBJECT
        Q_PROPERTY(QString kind READ kind CONSTANT)
        Q_PROPERTY(QString title READ title CONSTANT)
        Q_PROPERTY(QString text READ text CONSTANT)
        // [{id, text, primary, destructive}], in display order (the default button last)
        Q_PROPERTY(QVariantList buttons READ buttons CONSTANT)

    public:
        QuickMessageDialog(QWidget* parent,
                           const QString& kind,
                           const QString& title,
                           const QString& text,
                           MessageBox::Buttons buttons,
                           MessageBox::Button defaultButton);

        QString kind() const;
        QString title() const;
        QString text() const;
        QVariantList buttons() const;
        MessageBox::Button answer() const;
        bool isReady() const;

        Q_INVOKABLE void choose(int id);
        Q_INVOKABLE void dismiss();
        Q_INVOKABLE void fitHeight(int height);

    protected:
        void closeEvent(QCloseEvent* event) override;
        void keyPressEvent(QKeyEvent* event) override;

    private:
        QString m_kind;
        QString m_title;
        QString m_text;
        QVariantList m_buttons;
        MessageBox::Buttons m_offered;
        MessageBox::Button m_answer = MessageBox::NoButton;
        MessageBox::Button m_escape = MessageBox::NoButton;
        QuickPanel* m_panel = nullptr;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_QUICKMESSAGEBOX_H
