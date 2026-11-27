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

#include "QuickPasswordGenerator.h"

#include <QDir>
#include <QQuickItem>

#include "core/Config.h"
#include "core/PassphraseGenerator.h"
#include "core/PasswordGenerator.h"
#include "core/PasswordHealth.h"
#include "core/Resources.h"
#include "gui/Clipboard.h"

namespace ModernUI
{
    namespace
    {
        const char* const TextProperty = "text";

        bool flag(const QVariantMap& settings, const char* key)
        {
            return settings.value(QLatin1String(key)).toBool();
        }

        // As PasswordGeneratorWidget::charClasses()
        PasswordGenerator::CharClasses charClasses(const QVariantMap& s)
        {
            PasswordGenerator::CharClasses classes;
            if (flag(s, "lower")) {
                classes |= PasswordGenerator::LowerLetters;
            }
            if (flag(s, "upper")) {
                classes |= PasswordGenerator::UpperLetters;
            }
            if (flag(s, "numbers")) {
                classes |= PasswordGenerator::Numbers;
            }
            if (flag(s, "eascii")) {
                classes |= PasswordGenerator::EASCII;
            }
            if (!flag(s, "advanced")) {
                if (flag(s, "special")) {
                    classes |= PasswordGenerator::SpecialCharacters;
                }
            } else {
                if (flag(s, "braces")) {
                    classes |= PasswordGenerator::Braces;
                }
                if (flag(s, "punctuation")) {
                    classes |= PasswordGenerator::Punctuation;
                }
                if (flag(s, "quotes")) {
                    classes |= PasswordGenerator::Quotes;
                }
                if (flag(s, "dashes")) {
                    classes |= PasswordGenerator::Dashes;
                }
                if (flag(s, "math")) {
                    classes |= PasswordGenerator::Math;
                }
                if (flag(s, "special")) {
                    classes |= PasswordGenerator::Logograms;
                }
            }
            return classes;
        }

        // As PasswordGeneratorWidget::generatorFlags()
        PasswordGenerator::GeneratorFlags generatorFlags(const QVariantMap& s)
        {
            PasswordGenerator::GeneratorFlags flags;
            if (flag(s, "advanced")) {
                if (flag(s, "excludeAlike")) {
                    flags |= PasswordGenerator::ExcludeLookAlike;
                }
                if (flag(s, "ensureEvery")) {
                    flags |= PasswordGenerator::CharFromEveryGroup;
                }
            }
            return flags;
        }

        QString wordListPath(const QString& value)
        {
            // System lists are stored by file name, user lists by absolute path (as the standard generator)
            return QDir::isAbsolutePath(value) ? value : resources()->wordlistPath(value);
        }
    } // namespace

    QuickPasswordGenerator::QuickPasswordGenerator(QObject* parent)
        : QObject(parent)
    {
    }

    QVariantList QuickPasswordGenerator::wordLists() const
    {
        // As the PasswordGeneratorWidget constructor
        QVariantList list;
        QDir path(resources()->wordlistPath(""));
        for (const auto& fileName : path.entryList(QDir::Files)) {
            list << QVariantMap{{QStringLiteral("value"), fileName}, {QStringLiteral("label"), fileName}};
        }
        path = QDir(resources()->userWordlistPath(""));
        for (const auto& fileName : path.entryList(QDir::Files)) {
            list << QVariantMap{{QStringLiteral("value"), path.absolutePath() + QDir::separator() + fileName},
                                {QStringLiteral("label"), fileName}};
        }
        return list;
    }

    QVariantMap QuickPasswordGenerator::settings() const
    {
        const bool advanced = config()->get(Config::PasswordGenerator_AdvancedMode).toBool();
        return {
            {QStringLiteral("type"), config()->get(Config::PasswordGenerator_Type).toInt()},
            {QStringLiteral("length"), config()->get(Config::PasswordGenerator_Length).toInt()},
            {QStringLiteral("lower"), config()->get(Config::PasswordGenerator_LowerCase).toBool()},
            {QStringLiteral("upper"), config()->get(Config::PasswordGenerator_UpperCase).toBool()},
            {QStringLiteral("numbers"), config()->get(Config::PasswordGenerator_Numbers).toBool()},
            {QStringLiteral("special"),
             config()
                 ->get(advanced ? Config::PasswordGenerator_Logograms : Config::PasswordGenerator_SpecialChars)
                 .toBool()},
            {QStringLiteral("eascii"), config()->get(Config::PasswordGenerator_EASCII).toBool()},
            {QStringLiteral("advanced"), advanced},
            {QStringLiteral("braces"), config()->get(Config::PasswordGenerator_Braces).toBool()},
            {QStringLiteral("punctuation"), config()->get(Config::PasswordGenerator_Punctuation).toBool()},
            {QStringLiteral("quotes"), config()->get(Config::PasswordGenerator_Quotes).toBool()},
            {QStringLiteral("dashes"), config()->get(Config::PasswordGenerator_Dashes).toBool()},
            {QStringLiteral("math"), config()->get(Config::PasswordGenerator_Math).toBool()},
            {QStringLiteral("additional"), config()->get(Config::PasswordGenerator_AdditionalChars).toString()},
            {QStringLiteral("excluded"), config()->get(Config::PasswordGenerator_ExcludedChars).toString()},
            {QStringLiteral("excludeAlike"), config()->get(Config::PasswordGenerator_ExcludeAlike).toBool()},
            {QStringLiteral("ensureEvery"), config()->get(Config::PasswordGenerator_EnsureEvery).toBool()},
            {QStringLiteral("wordCount"), config()->get(Config::PasswordGenerator_WordCount).toInt()},
            {QStringLiteral("separator"), config()->get(Config::PasswordGenerator_WordSeparator).toString()},
            {QStringLiteral("wordList"), config()->get(Config::PasswordGenerator_WordList).toString()},
            {QStringLiteral("wordCase"), config()->get(Config::PasswordGenerator_WordCase).toInt()},
        };
    }

    void QuickPasswordGenerator::saveSettings(const QVariantMap& s) const
    {
        // As PasswordGeneratorWidget::saveSettings()
        config()->set(Config::PasswordGenerator_LowerCase, flag(s, "lower"));
        config()->set(Config::PasswordGenerator_UpperCase, flag(s, "upper"));
        config()->set(Config::PasswordGenerator_Numbers, flag(s, "numbers"));
        config()->set(Config::PasswordGenerator_EASCII, flag(s, "eascii"));
        config()->set(Config::PasswordGenerator_AdvancedMode, flag(s, "advanced"));
        config()->set(flag(s, "advanced") ? Config::PasswordGenerator_Logograms
                                          : Config::PasswordGenerator_SpecialChars,
                      flag(s, "special"));
        config()->set(Config::PasswordGenerator_Braces, flag(s, "braces"));
        config()->set(Config::PasswordGenerator_Punctuation, flag(s, "punctuation"));
        config()->set(Config::PasswordGenerator_Quotes, flag(s, "quotes"));
        config()->set(Config::PasswordGenerator_Dashes, flag(s, "dashes"));
        config()->set(Config::PasswordGenerator_Math, flag(s, "math"));
        config()->set(Config::PasswordGenerator_AdditionalChars, s.value(QStringLiteral("additional")).toString());
        config()->set(Config::PasswordGenerator_ExcludedChars, s.value(QStringLiteral("excluded")).toString());
        config()->set(Config::PasswordGenerator_ExcludeAlike, flag(s, "excludeAlike"));
        config()->set(Config::PasswordGenerator_EnsureEvery, flag(s, "ensureEvery"));
        config()->set(Config::PasswordGenerator_Length, s.value(QStringLiteral("length")).toInt());
        config()->set(Config::PasswordGenerator_WordCount, s.value(QStringLiteral("wordCount")).toInt());
        config()->set(Config::PasswordGenerator_WordSeparator, s.value(QStringLiteral("separator")).toString());
        config()->set(Config::PasswordGenerator_WordList, s.value(QStringLiteral("wordList")).toString());
        config()->set(Config::PasswordGenerator_WordCase, s.value(QStringLiteral("wordCase")).toInt());
        config()->set(Config::PasswordGenerator_Type, s.value(QStringLiteral("type")).toInt());
    }

    QVariantMap QuickPasswordGenerator::generate(const QVariantMap& s, QQuickItem* output) const
    {
        // As PasswordGeneratorWidget::updateGenerator(), regeneratePassword() and updatePasswordStrength()
        QVariantMap result;
        QString password;
        PasswordHealth health(0);
        bool valid = true;
        if (s.value(QStringLiteral("type")).toInt() == 0) {
            PasswordGenerator generator;
            generator.setLength(s.value(QStringLiteral("length")).toInt());
            generator.setCharClasses(charClasses(s));
            if (flag(s, "advanced")) {
                generator.setCustomCharacterSet(s.value(QStringLiteral("additional")).toString());
                generator.setExcludedCharacterSet(s.value(QStringLiteral("excluded")).toString());
            }
            generator.setFlags(generatorFlags(s));
            valid = generator.isValid();
            if (valid) {
                password = generator.generatePassword();
                health = PasswordHealth(password);
            }
        } else {
            PassphraseGenerator generator;
            generator.setWordCase(
                static_cast<PassphraseGenerator::PassphraseWordCase>(s.value(QStringLiteral("wordCase")).toInt()));
            generator.setWordCount(s.value(QStringLiteral("wordCount")).toInt());
            generator.setWordList(wordListPath(s.value(QStringLiteral("wordList")).toString()));
            generator.setWordSeparator(s.value(QStringLiteral("separator")).toString());
            result.insert(QStringLiteral("wordListValid"), generator.isWordListValid());
            password = generator.generatePassphrase();
            health.init(generator.estimateEntropy());
            valid = !password.isEmpty();
        }
        if (output) {
            output->setProperty(TextProperty, password);
        }
        result.insert(QStringLiteral("valid"), valid);
        result.insert(QStringLiteral("entropy"), health.entropy());
        result.insert(QStringLiteral("quality"), valid ? static_cast<int>(health.quality()) : -1);
        result.insert(QStringLiteral("length"), password.length());
        return result;
    }

    bool QuickPasswordGenerator::use(const QVariantMap& settings, QQuickItem* output, QQuickItem* target) const
    {
        if (!output || !target) {
            return false;
        }
        const auto password = output->property(TextProperty).toString();
        if (password.isEmpty()) {
            return false;
        }
        saveSettings(settings);
        target->setProperty(TextProperty, password);
        return true;
    }

    void QuickPasswordGenerator::copy(QQuickItem* output) const
    {
        if (output && !output->property(TextProperty).toString().isEmpty()) {
            clipboard()->setText(output->property(TextProperty).toString());
        }
    }
} // namespace ModernUI
