// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer.

#include "QuickDisplayText.h"

#include "core/Database.h"
#include "core/Entry.h"
#include "core/EntryAttributes.h"
#include "core/EntryPlaceholders.h"
#include "core/Group.h"

namespace ModernUI
{
    namespace
    {
        using Type = EntryPlaceholders::PlaceholderType;

        QString resolveText(const Entry* entry, const QString& str, int depth, bool& masked);

        QString secret(bool& masked)
        {
            masked = true;
            return DisplayText::mask();
        }

        // {REF:<WantedField>@<SearchIn>:<SearchText>}, as Entry::resolveReferencePlaceholderRecursive()
        QString resolveReference(const Entry* entry, const QString& placeholder, int depth, bool& masked)
        {
            const auto match = EntryPlaceholders::matchReference(placeholder);
            if (!match.hasMatch() || !entry->group() || !entry->database()) {
                return placeholder;
            }
            const auto wanted = match.captured(EntryAttributes::WantedFieldGroupName).toLower();
            if (wanted == QLatin1String("p")) {
                return secret(masked);
            }
            // The search text is a lookup key, it is not shown
            const auto searchText = entry->resolvePlaceholder(match.captured(EntryAttributes::SearchTextGroupName));
            const Entry* target = entry->resolveReference(
                QStringLiteral("{REF:T@%1:%2}").arg(match.captured(EntryAttributes::SearchInGroupName), searchText));
            if (!target) {
                return {};
            }
            QString raw;
            if (wanted == QLatin1String("t")) {
                raw = target->title();
            } else if (wanted == QLatin1String("u")) {
                raw = target->username();
            } else if (wanted == QLatin1String("a")) {
                raw = target->url();
            } else if (wanted == QLatin1String("n")) {
                raw = target->notes();
            } else if (wanted == QLatin1String("i")) {
                return target->uuidToHex();
            }
            return resolveText(target, raw, depth, masked);
        }

        // Mirrors Entry::resolvePlaceholderRecursive(), minus the secrets
        QString resolveOne(const Entry* entry, const QString& placeholder, int depth, bool& masked)
        {
            if (--depth < 0) {
                return placeholder;
            }
            const auto type = EntryPlaceholders::placeholderType(placeholder);
            switch (type) {
            case Type::NotPlaceholder:
                return resolveText(entry, placeholder, depth, masked);
            case Type::Unknown:
                return QLatin1Char('{') + resolveText(entry, placeholder.mid(1, placeholder.length() - 2), depth, masked)
                       + QLatin1Char('}');
            case Type::Title:
                return resolveText(entry, entry->title(), depth, masked);
            case Type::UserName:
                return resolveText(entry, entry->username(), depth, masked);
            case Type::Notes:
                return resolveText(entry, entry->notes(), depth, masked);
            case Type::Url:
                return resolveText(entry, entry->url(), depth, masked);
            case Type::Password:
            case Type::Totp:
            case Type::UrlPassword:
            case Type::UrlUserInfo:
                return secret(masked);
            case Type::UrlWithoutScheme:
            case Type::UrlScheme:
            case Type::UrlHost:
            case Type::UrlPort:
            case Type::UrlPath:
            case Type::UrlQuery:
            case Type::UrlFragment:
            case Type::UrlUserName:
                return EntryPlaceholders::resolveUrlPlaceholder(resolveText(entry, entry->url(), depth, masked), type);
            case Type::CustomAttribute: {
                const QString key = placeholder.mid(3, placeholder.length() - 4); // {S:attr}
                if (!entry->attributes()->hasKey(key)) {
                    return {};
                }
                if (entry->attributes()->isProtected(key)) {
                    return secret(masked);
                }
                return resolveText(entry, entry->attributes()->value(key), depth, masked);
            }
            case Type::Reference:
                return resolveReference(entry, placeholder, depth, masked);
            case Type::Conversion:
            case Type::Regex: {
                // These transform their argument (base64, upper case, regex replace). When the argument
                // carries a secret the whole result is one
                bool inner = false;
                resolveText(entry, placeholder.mid(1, placeholder.length() - 2), depth, inner);
                if (inner) {
                    return secret(masked);
                }
                const auto converted = type == Type::Conversion ? entry->resolveConversionPlaceholder(placeholder)
                                                                : entry->resolveRegexPlaceholder(placeholder);
                return resolveText(entry, converted, depth, masked);
            }
            case Type::DbDir:
                return entry->database() ? entry->resolvePlaceholder(placeholder) : QString();
            default:
                // {UUID} and the date and time placeholders carry nothing of the entry's secrets
                return entry->resolvePlaceholder(placeholder);
            }
        }

        // Mirrors Entry::resolveMultiplePlaceholdersRecursive()
        QString resolveText(const Entry* entry, const QString& str, int depth, bool& masked)
        {
            if (--depth < 0) {
                return str;
            }
            if (str.startsWith(QLatin1String("\\{")) && str.endsWith(QLatin1String("\\}"))) {
                auto ret = str;
                ret.replace(0, 2, QStringLiteral("{"));
                ret.replace(ret.size() - 2, 2, QStringLiteral("}"));
                return ret;
            }
            QString result;
            auto matches = EntryPlaceholders::placeholderMatches(str);
            int capEnd = 0;
            while (matches.hasNext()) {
                const auto match = matches.next();
                result += QStringView{str}.mid(capEnd, match.capturedStart() - capEnd);
                result += resolveOne(entry, match.captured(), depth, masked);
                capEnd = match.capturedEnd();
            }
            result += QStringView{str}.mid(capEnd);
            return result;
        }
    } // namespace

    QString DisplayText::mask()
    {
        return QStringLiteral("******");
    }

    QString DisplayText::resolve(const Entry* entry, const QString& text)
    {
        if (!entry) {
            return {};
        }
        bool masked = false;
        return resolveText(entry, text, EntryPlaceholders::ResolveMaximumDepth, masked);
    }
} // namespace ModernUI
