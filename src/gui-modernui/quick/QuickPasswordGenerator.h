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

#ifndef KEEPASSXC_MODERNUI_QUICKPASSWORDGENERATOR_H
#define KEEPASSXC_MODERNUI_QUICKPASSWORDGENERATOR_H

#include <QObject>
#include <QVariantList>
#include <QVariantMap>

class QQuickItem;

namespace ModernUI
{
    /**
     * Password generator for the Qt Quick renderer (presentation only).
     *
     * Generation is upstream's PasswordGenerator / PassphraseGenerator configured exactly as
     * PasswordGeneratorWidget::updateGenerator() does, and the settings are the same Config keys
     * (PasswordGenerator_*), loaded and saved as PasswordGeneratorWidget::loadSettings()/saveSettings() do.
     *
     * The generated password is never a property or a return value: generate() writes it into the preview
     * input, and use() copies it from that input into the target input, both in C++.
     *
     * settings keys: type (0 password, 1 passphrase), length, lower, upper, numbers, special, eascii,
     * advanced, braces, punctuation, quotes, dashes, math, additional, excluded, excludeAlike, ensureEvery,
     * wordCount, separator, wordList, wordCase.
     */
    class QuickPasswordGenerator : public QObject
    {
        Q_OBJECT
        // [{value, label}] of the system and user word lists
        Q_PROPERTY(QVariantList wordLists READ wordLists CONSTANT)

    public:
        explicit QuickPasswordGenerator(QObject* parent = nullptr);

        QVariantList wordLists() const;

        // Saved settings (Config)
        Q_INVOKABLE QVariantMap settings() const;
        // Generates into output; returns {valid, entropy, quality (0..4), length, wordListValid}
        Q_INVOKABLE QVariantMap generate(const QVariantMap& settings, QQuickItem* output) const;
        // Saves the settings and copies the generated password from output into target
        Q_INVOKABLE bool use(const QVariantMap& settings, QQuickItem* output, QQuickItem* target) const;
        Q_INVOKABLE void copy(QQuickItem* output) const;
        // Saves the settings only (e.g. when the popup is closed)
        Q_INVOKABLE void saveSettings(const QVariantMap& settings) const;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_QUICKPASSWORDGENERATOR_H
