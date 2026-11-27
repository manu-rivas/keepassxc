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

#include "QuickEntryEditor.h"

#include <QQuickItem>
#include <QRegularExpression>

#include "core/Clock.h"
#include "core/Database.h"
#include "core/Entry.h"
#include "core/EntryAttachments.h"
#include "core/EntryAttributes.h"
#include "core/Global.h"
#include "core/Group.h"
#include "core/Metadata.h"
#include "core/PasswordHealth.h"
#include "core/Totp.h"
#include "gui-modernui/components/Components.h"
#include "gui-modernui/theme/Theme.h"
#include "gui/DatabaseWidget.h"
#include "gui/MessageBox.h"
#include "gui/PasswordGeneratorWidget.h"

namespace ModernUI
{
    namespace
    {
        const char* const TextProperty = "text";
        const QString DateFormat = QStringLiteral("yyyy-MM-dd");

        QString singleLine(QString text)
        {
            static const QRegularExpression newLine(QStringLiteral("(?:\\r?\\n|\\r)"));
            return text.replace(newLine, QStringLiteral(" "));
        }

        // Custom attributes that other flows manage; kept untouched on save
        bool isPreservedKey(const QString& key)
        {
            return key.startsWith(QStringLiteral("KPEX_PASSKEY_")) || key == Totp::ATTRIBUTE_OTP
                   || key == Totp::ATTRIBUTE_SEED || key == Totp::ATTRIBUTE_SETTINGS
                   || key.startsWith(QStringLiteral("TimeOtp-"));
        }

        QString inputText(const QVariant& value)
        {
            auto item = qobject_cast<QQuickItem*>(value.value<QObject*>());
            return item ? item->property(TextProperty).toString() : QString();
        }
    } // namespace

    QuickEntryEditor::QuickEntryEditor(DatabaseWidget* dbWidget, Entry* entry, Group* parentGroup, QObject* parent)
        : QObject(parent)
        , m_dbWidget(dbWidget)
        , m_entry(entry)
        , m_parent(entry ? entry->group() : parentGroup)
        , m_create(!entry)
    {
        if (entry) {
            for (const auto& key : entry->attributes()->customKeys()) {
                (isPreservedKey(key) ? m_preservedKeys : m_fieldKeys) << key;
            }
        }
    }

    bool QuickEntryEditor::creating() const
    {
        return m_create;
    }

    Entry* QuickEntryEditor::entry() const
    {
        return m_entry;
    }

    QString QuickEntryEditor::groupName() const
    {
        return m_parent ? m_parent->name() : QString();
    }

    QString QuickEntryEditor::title() const
    {
        return m_entry ? m_entry->title() : QString();
    }

    QString QuickEntryEditor::username() const
    {
        if (m_entry) {
            return m_entry->username();
        }
        auto db = m_dbWidget ? m_dbWidget->database() : QSharedPointer<Database>();
        return db ? db->metadata()->defaultUserName() : QString();
    }

    QString QuickEntryEditor::url() const
    {
        return m_entry ? m_entry->url() : QString();
    }

    QString QuickEntryEditor::notes() const
    {
        return m_entry ? m_entry->notes() : QString();
    }

    QStringList QuickEntryEditor::tags() const
    {
        return m_entry ? m_entry->tagList() : QStringList();
    }

    QStringList QuickEntryEditor::knownTags() const
    {
        auto db = m_dbWidget ? m_dbWidget->database() : QSharedPointer<Database>();
        return db ? db->tagList() : QStringList();
    }

    bool QuickEntryEditor::expires() const
    {
        return m_entry && m_entry->timeInfo().expires();
    }

    QString QuickEntryEditor::expiry() const
    {
        const auto time = m_entry && m_entry->timeInfo().expires() ? m_entry->timeInfo().expiryTime().toLocalTime()
                                                                   : Clock::currentDateTime().addYears(1);
        return time.toString(DateFormat);
    }

    QVariantList QuickEntryEditor::fields() const
    {
        QVariantList list;
        for (const auto& key : m_fieldKeys) {
            list << QVariantMap{{QStringLiteral("name"), key},
                                {QStringLiteral("protected"), m_entry && m_entry->attributes()->isProtected(key)}};
        }
        return list;
    }

    int QuickEntryEditor::attachmentCount() const
    {
        return m_entry ? m_entry->attachments()->keys().size() : 0;
    }

    bool QuickEntryEditor::hasTotp() const
    {
        return m_entry && m_entry->hasTotp();
    }

    bool QuickEntryEditor::modified() const
    {
        return m_modified;
    }

    void QuickEntryEditor::setModified(bool modified)
    {
        if (m_modified != modified) {
            m_modified = modified;
            emit modifiedChanged();
        }
    }

    QString QuickEntryEditor::error() const
    {
        return m_error;
    }

    void QuickEntryEditor::setError(const QString& error)
    {
        if (m_error != error) {
            m_error = error;
            emit errorChanged();
        }
    }

    void QuickEntryEditor::fillPassword(QQuickItem* input) const
    {
        if (input && m_entry) {
            input->setProperty(TextProperty, m_entry->password());
        }
    }

    void QuickEntryEditor::fillField(int index, QQuickItem* input) const
    {
        if (input && m_entry && index >= 0 && index < m_fieldKeys.size()) {
            input->setProperty(TextProperty, m_entry->attributes()->value(m_fieldKeys.at(index)));
        }
    }

    void QuickEntryEditor::generatePassword(QQuickItem* input)
    {
        if (!m_dbWidget || !input) {
            return;
        }
        // The existing generator (algorithm and settings unchanged), styled like the rest of the Modern UI
        auto generator = PasswordGeneratorWidget::popupGenerator(m_dbWidget);
        stylePasswordGenerator(generator, Theme::current(), false);
        QPointer<QQuickItem> target(input);
        connect(generator, &PasswordGeneratorWidget::appliedPassword, this, [this, target](const QString& password) {
            if (target) {
                target->setProperty(TextProperty, password);
                setModified(true);
                emit passwordGenerated();
            }
        });
    }

    int QuickEntryEditor::passwordQuality(QQuickItem* input) const
    {
        const auto password = input ? input->property(TextProperty).toString() : QString();
        if (password.isEmpty()) {
            return -1;
        }
        return static_cast<int>(PasswordHealth(password).quality());
    }

    bool QuickEntryEditor::save(const QVariantMap& form)
    {
        if (!m_dbWidget || (!m_create && !m_entry) || (m_create && !m_parent)) {
            // The entry or its group was removed meanwhile (e.g. by a merge or another action)
            setError(tr("This entry no longer exists. Your changes could not be saved."));
            return false;
        }

        // Custom fields: names must be unique, non-empty and not reserved
        struct Field
        {
            QString name;
            QString value;
            bool protect;
        };
        QList<Field> fields;
        QStringList names;
        for (const auto& item : form.value(QStringLiteral("fields")).toList()) {
            const auto map = item.toMap();
            const auto name = singleLine(map.value(QStringLiteral("name")).toString()).trimmed();
            if (name.isEmpty()) {
                setError(tr("Every custom field needs a name."));
                return false;
            }
            if (EntryAttributes::isDefaultAttribute(name)) {
                setError(tr("\"%1\" is a reserved field name.").arg(name));
                return false;
            }
            if (names.contains(name) || m_preservedKeys.contains(name) || isPreservedKey(name)) {
                setError(tr("There is already a field named \"%1\".").arg(name));
                return false;
            }
            names << name;
            fields.append(
                {name, inputText(map.value(QStringLiteral("input"))), map.value(QStringLiteral("protected")).toBool()});
        }

        const bool expires = form.value(QStringLiteral("expires")).toBool();
        const auto expiryDate = QDate::fromString(form.value(QStringLiteral("expiry")).toString(), DateFormat);
        if (expires && !expiryDate.isValid()) {
            setError(tr("Enter the expiry date as YYYY-MM-DD."));
            return false;
        }

        auto apply = [&](Entry* entry) {
            entry->setTitle(singleLine(form.value(QStringLiteral("title")).toString()));
            entry->setUsername(singleLine(form.value(QStringLiteral("username")).toString()));
            entry->setUrl(singleLine(form.value(QStringLiteral("url")).toString()));
            entry->setPassword(inputText(form.value(QStringLiteral("password"))));
            entry->setNotes(form.value(QStringLiteral("notes")).toString());
            QStringList tags;
            for (const auto& tag : form.value(QStringLiteral("tags")).toStringList()) {
                if (!tag.trimmed().isEmpty() && !tags.contains(tag.trimmed())) {
                    tags << tag.trimmed();
                }
            }
            entry->setTags(tags.join(QStringLiteral(";")));
            entry->setExpires(expires);
            if (expires) {
                entry->setExpiryTime(QDateTime(expiryDate, QTime(23, 59)).toUTC());
            }

            // Custom attributes: edited fields plus preserved keys, committed in one step
            EntryAttributes custom;
            for (const auto& key : asConst(m_preservedKeys)) {
                custom.set(key, entry->attributes()->value(key), entry->attributes()->isProtected(key));
            }
            for (const auto& field : asConst(fields)) {
                custom.set(field.name, field.value, field.protect);
            }
            if (entry->attributes()->areCustomKeysDifferent(&custom)) {
                entry->attributes()->copyCustomKeysFrom(&custom);
            }
        };

        if (m_create) {
            auto entry = new Entry();
            entry->setUuid(QUuid::createUuid());
            m_parent->applyGroupIconOnCreateTo(entry);
            apply(entry);
            entry->setGroup(m_parent);
            m_entry = entry;
            m_create = false;
        } else {
            m_entry->beginUpdate();
            apply(m_entry);
            m_entry->endUpdate();
        }
        setError({});
        setModified(false);
        emit finished(m_entry);
        return true;
    }

    void QuickEntryEditor::cancel()
    {
        if (m_modified) {
            auto result = MessageBox::question(m_dbWidget,
                                               tr("Discard changes?"),
                                               tr("You have unsaved changes to this entry."),
                                               MessageBox::Discard | MessageBox::Cancel,
                                               MessageBox::Cancel);
            if (result == MessageBox::Cancel) {
                return;
            }
        }
        setModified(false);
        emit finished(nullptr);
    }

    void QuickEntryEditor::moreOptions(const QVariantMap& form)
    {
        if ((m_modified || m_create) && !save(form)) {
            return;
        }
        if (m_entry) {
            emit moreOptionsRequested(m_entry);
        }
    }
} // namespace ModernUI
