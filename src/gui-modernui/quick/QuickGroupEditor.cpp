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

#include "QuickGroupEditor.h"
#include "QuickSession.h"

#include <QColorDialog>
#include <QLocale>
#include <QRegularExpression>
#include <QScopedPointer>

#include "config-keepassx.h"
#include "core/Clock.h"
#include "core/Config.h"
#include "core/CustomData.h"
#include "core/Database.h"
#include "core/Global.h"
#include "core/Group.h"
#include "core/Tools.h"
#include "gui-modernui/quick/QuickMessageBox.h"
#include "gui/DatabaseWidget.h"
#include "gui/MessageBox.h"

#ifdef KPXC_FEATURE_BROWSER
#include "browser/BrowserService.h"
#endif

namespace ModernUI
{
    namespace
    {
        const QString DateFormat = QStringLiteral("yyyy-MM-dd");

        Group::TriState triState(const QVariant& value)
        {
            const int index = value.toInt();
            return index == 1 ? Group::Enable : index == 2 ? Group::Disable : Group::Inherit;
        }

        struct BrowserOption
        {
            QString key;
            QString label;
        };

        QList<BrowserOption> browserOptionList()
        {
            QList<BrowserOption> list;
#ifdef KPXC_FEATURE_BROWSER
            if (config()->get(Config::Browser_Enabled).toBool()) {
                list << BrowserOption{BrowserService::OPTION_HIDE_ENTRY,
                                      QuickGroupEditor::tr("Hide entries from browser extension")}
                     << BrowserOption{BrowserService::OPTION_SKIP_AUTO_SUBMIT, QuickGroupEditor::tr("Skip auto-submit")}
                     << BrowserOption{BrowserService::OPTION_ONLY_HTTP_AUTH,
                                      QuickGroupEditor::tr("Use only for HTTP Basic Auth")}
                     << BrowserOption{BrowserService::OPTION_NOT_HTTP_AUTH,
                                      QuickGroupEditor::tr("Do not use for HTTP Basic Auth")}
                     << BrowserOption{BrowserService::OPTION_OMIT_WWW,
                                      QuickGroupEditor::tr("Omit WWW subdomain from matching")};
            }
#endif
            return list;
        }
    } // namespace

    QuickGroupEditor::QuickGroupEditor(DatabaseWidget* dbWidget,
                                       Group* group,
                                       Group* parentGroup,
                                       int imageKey,
                                       bool discardOnCancel,
                                       QObject* parent)
        : QObject(parent)
        , m_dbWidget(dbWidget)
        , m_group(group)
        , m_parent(group ? group->parentGroup() : parentGroup)
        , m_create(!group)
        , m_discardOnCancel(discardOnCancel)
        , m_icons(new QuickIconLibrary(dbWidget, imageKey, this))
    {
    }

    Group* QuickGroupEditor::group() const
    {
        return m_group;
    }

    bool QuickGroupEditor::creating() const
    {
        return m_create || m_discardOnCancel;
    }

    Group* QuickGroupEditor::sourceParent() const
    {
        return m_parent;
    }

    bool QuickGroupEditor::nameTaken(const QString& name) const
    {
        const Group* parent = m_create || !m_group ? m_parent.data() : m_group->parentGroup();
        const auto wanted = name.trimmed();
        if (!parent || wanted.isEmpty()) {
            return false;
        }
        const auto siblings = parent->children();
        for (const auto sibling : siblings) {
            if (sibling != m_group && sibling->name().compare(wanted, Qt::CaseInsensitive) == 0) {
                return true;
            }
        }
        return false;
    }

    QString QuickGroupEditor::parentName() const
    {
        return m_parent ? m_parent->name() : QString();
    }

    QString QuickGroupEditor::name() const
    {
        return m_group ? m_group->name() : QString();
    }

    QString QuickGroupEditor::notes() const
    {
        return m_group ? m_group->notes() : QString();
    }

    bool QuickGroupEditor::expires() const
    {
        return m_group && m_group->timeInfo().expires();
    }

    QString QuickGroupEditor::expiry() const
    {
        const auto time =
            expires() ? m_group->timeInfo().expiryTime().toLocalTime() : Clock::currentDateTime().addYears(1);
        return time.toString(DateFormat);
    }

    int QuickGroupEditor::searching() const
    {
        return m_group ? static_cast<int>(m_group->searchingEnabled()) : 0;
    }

    bool QuickGroupEditor::inheritedSearching() const
    {
        return m_parent ? m_parent->resolveSearchingEnabled() : true;
    }

    int QuickGroupEditor::autoType() const
    {
        return m_group ? static_cast<int>(m_group->autoTypeEnabled()) : 0;
    }

    bool QuickGroupEditor::inheritedAutoType() const
    {
        return m_parent ? m_parent->resolveAutoTypeEnabled() : true;
    }

    bool QuickGroupEditor::customSequence() const
    {
        return m_group && !m_group->defaultAutoTypeSequence().isEmpty();
    }

    QString QuickGroupEditor::sequence() const
    {
        if (m_group) {
            return m_group->effectiveAutoTypeSequence();
        }
        return m_parent ? m_parent->effectiveAutoTypeSequence() : QString();
    }

    int QuickGroupEditor::iconNumber() const
    {
        return m_group ? m_group->iconNumber() : Group::DefaultIconNumber;
    }

    QString QuickGroupEditor::iconUuid() const
    {
        return m_group && !m_group->iconUuid().isNull() ? Tools::uuidToHex(m_group->iconUuid()) : QString();
    }

    const QString QuickGroupEditor::ColorKey = QStringLiteral("KPXC_MODERNUI_GROUP_COLOR");

    QString QuickGroupEditor::groupColor(const Group* group)
    {
        if (!group || !group->customData()->contains(ColorKey)) {
            return {};
        }
        // Database content: only a plain "#rrggbb" gets to the scene
        static const QRegularExpression hexColor(QStringLiteral("^#[0-9a-fA-F]{6}$"));
        const auto value = group->customData()->value(ColorKey);
        return hexColor.match(value).hasMatch() ? value.toLower() : QString();
    }

    void QuickGroupEditor::setGroupColor(Group* group, const QString& color)
    {
        if (!group || groupColor(group) == color.toLower()) {
            return;
        }
        const QColor parsed(color);
        if (color.isEmpty() || !parsed.isValid()) {
            group->customData()->remove(ColorKey);
        } else {
            group->customData()->set(ColorKey, parsed.name());
        }
    }

    QString QuickGroupEditor::color() const
    {
        return m_create ? QString() : groupColor(m_group);
    }

    QString QuickGroupEditor::pickColor(const QString& current)
    {
        // Closed while the dialog below was open (lock, reload, another page): stop there
        SessionCall call(this);
        const auto color = QColorDialog::getColor(QColor(current), m_dbWidget);
        if (call.abandoned()) {
            return {};
        }
        if (!color.isValid()) {
            return current;
        }
        setModified(true);
        return color.name();
    }

    QuickIconLibrary* QuickGroupEditor::icons() const
    {
        return m_icons;
    }

    int QuickGroupEditor::entryCount() const
    {
        return m_group ? m_group->entriesRecursive().size() : 0;
    }

    int QuickGroupEditor::groupCount() const
    {
        return m_group ? m_group->groupsRecursive(false).size() : 0;
    }

    QVariantList QuickGroupEditor::browserOptions() const
    {
        QVariantList list;
        for (const auto& option : browserOptionList()) {
            const int value = m_group ? static_cast<int>(m_group->resolveCustomDataTriState(option.key, false)) : 0;
            const bool inherited = m_parent ? m_parent->resolveBrowserOptionEnabled(option.key) : false;
            list << QVariantMap{{QStringLiteral("key"), option.key},
                                {QStringLiteral("label"), option.label},
                                {QStringLiteral("value"), value},
                                {QStringLiteral("inherited"), inherited}};
        }
        return list;
    }

    bool QuickGroupEditor::modified() const
    {
        return m_modified;
    }

    void QuickGroupEditor::setModified(bool modified)
    {
        if (m_modified != modified) {
            m_modified = modified;
            emit modifiedChanged();
        }
    }

    QString QuickGroupEditor::error() const
    {
        return m_error;
    }

    void QuickGroupEditor::setError(const QString& error)
    {
        if (m_error != error) {
            m_error = error;
            emit errorChanged();
        }
    }

    bool QuickGroupEditor::save(const QVariantMap& form)
    {
        if (!m_dbWidget || (!m_create && !m_group) || (m_create && !m_parent)) {
            setError(tr("This group no longer exists. Your changes could not be saved."));
            return false;
        }
        const auto name = form.value(QStringLiteral("name")).toString().trimmed();
        if (name.isEmpty()) {
            setError(tr("Enter a name for the group."));
            return false;
        }
        const bool expires = form.value(QStringLiteral("expires")).toBool();
        const auto expiryDate = QDate::fromString(form.value(QStringLiteral("expiry")).toString(), DateFormat);
        if (expires && !expiryDate.isValid()) {
            setError(tr("Enter the expiry date as YYYY-MM-DD."));
            return false;
        }

        auto apply = [&](Group* target, Group* original) {
            target->setName(name);
            target->setNotes(form.value(QStringLiteral("notes")).toString());
            target->setExpires(expires);
            if (expires) {
                target->setExpiryTime(QDateTime(expiryDate, QTime(23, 59)).toUTC());
            }
            target->setSearchingEnabled(triState(form.value(QStringLiteral("searching"))));
            target->setAutoTypeEnabled(triState(form.value(QStringLiteral("autoType"))));
            target->setDefaultAutoTypeSequence(form.value(QStringLiteral("customSequence")).toBool()
                                                   ? form.value(QStringLiteral("sequence")).toString()
                                                   : QString());
            const auto iconUuid = Tools::hexToUuid(form.value(QStringLiteral("iconUuid")).toString());
            const int iconNumber = form.value(QStringLiteral("iconNumber"), Group::DefaultIconNumber).toInt();
            auto db = m_dbWidget->database();
            if (!iconUuid.isNull() && db && db->metadata()->hasCustomIcon(iconUuid)) {
                target->setIcon(iconUuid);
            } else {
                target->setIcon(iconNumber >= 0 ? iconNumber : Group::DefaultIconNumber);
            }
            setGroupColor(target, form.value(QStringLiteral("color")).toString());
            // Browser options: written only when changed, as the standard editor does
            const auto browser = form.value(QStringLiteral("browser")).toMap();
            for (const auto& option : browserOptionList()) {
                if (!browser.contains(option.key)) {
                    continue;
                }
                const auto value = triState(browser.value(option.key));
                const auto current = original ? original->resolveCustomDataTriState(option.key, false) : Group::Inherit;
                if (value != current) {
                    target->setCustomDataTriState(option.key, value);
                }
            }
        };

        Group* saved = nullptr;
        if (m_create) {
            auto group = new Group();
            group->setUuid(QUuid::createUuid());
            apply(group, nullptr);
            group->setParent(m_parent);
            m_group = group;
            m_create = false;
            saved = group;
        } else {
            QScopedPointer<Group> temporary(m_group->clone(Entry::CloneNoFlags, Group::CloneNoFlags));
            apply(temporary.data(), m_group);
            for (const auto& key : asConst(m_removedCustomData)) {
                temporary->customData()->remove(key);
            }
            m_group->copyDataFrom(temporary.data());
            saved = m_group;
        }

        const auto applyTo = form.value(QStringLiteral("applyIconTo")).toString();
        if (applyTo == QLatin1String("groups") || applyTo == QLatin1String("all")) {
            saved->applyGroupIconToChildGroups();
        }
        if (applyTo == QLatin1String("entries") || applyTo == QLatin1String("all")) {
            saved->applyGroupIconToChildEntries();
        }

        m_discardOnCancel = false;
        m_removedCustomData.clear();
        setError({});
        setModified(false);
        emit finished(saved);
        return true;
    }

    QString QuickGroupEditor::uuid() const
    {
        return m_group && !m_create ? Tools::uuidToHex(m_group->uuid()) : QString();
    }

    QString QuickGroupEditor::created() const
    {
        return m_group && !m_create
                   ? QLocale().toString(m_group->timeInfo().creationTime().toLocalTime(), QLocale::ShortFormat)
                   : QString();
    }

    QString QuickGroupEditor::lastModified() const
    {
        return m_group && !m_create
                   ? QLocale().toString(m_group->timeInfo().lastModificationTime().toLocalTime(), QLocale::ShortFormat)
                   : QString();
    }

    QVariantList QuickGroupEditor::customData() const
    {
        QVariantList list;
        if (m_group && !m_create) {
            for (const auto& key : m_group->customData()->keys()) {
                // The sidebar color is edited above, not listed as a plugin value
                if (!m_removedCustomData.contains(key) && key != ColorKey) {
                    // The KeeShare reference of a shared group is a blob that carries the share password
                    // (KeeShare.cpp, "KeeShare/Reference"): the list names it, its value stays out of the scene
                    const bool secret = key == QLatin1String("KeeShare/Reference");
                    list << QVariantMap{
                        {QStringLiteral("key"), key},
                        {QStringLiteral("value"),
                         secret ? QString(QChar(0x25cf)).repeated(6) : m_group->customData()->value(key)}};
                }
            }
        }
        return list;
    }

    bool QuickGroupEditor::keeShareAvailable() const
    {
#ifdef KPXC_FEATURE_KEESHARE
        return true;
#else
        return false;
#endif
    }

    void QuickGroupEditor::removeCustomData(const QString& key)
    {
        // Closed while one of the dialogs below was open (lock, reload, another page): stop there
        SessionCall call(this);
        if (!m_group || m_create || !m_group->customData()->contains(key) || m_removedCustomData.contains(key)) {
            return;
        }
        // Same confirmation as EditWidgetProperties::removeSelectedPluginData()
        auto result = QuickMessageBox::question(m_dbWidget,
                                                tr("Delete plugin data?"),
                                                tr("Do you really want to delete the selected plugin data?\n"
                                                   "This may cause the affected plugins to malfunction."),
                                                MessageBox::Delete | MessageBox::Cancel,
                                                MessageBox::Cancel);
        if (call.abandoned()) {
            return;
        }
        if (result == MessageBox::Delete) {
            m_removedCustomData << key;
            setModified(true);
            emit customDataChanged();
        }
    }

    void QuickGroupEditor::cancel()
    {
        // Closed while one of the dialogs below was open (lock, reload, another page): stop there
        SessionCall call(this);
        if (m_modified) {
            auto result = QuickMessageBox::question(m_dbWidget,
                                                    tr("Discard changes?"),
                                                    tr("You have unsaved changes to this group."),
                                                    MessageBox::Discard | MessageBox::Cancel,
                                                    MessageBox::Cancel);
            if (call.abandoned()) {
                return;
            }
            if (result == MessageBox::Cancel) {
                return;
            }
        }
        setModified(false);
        Group* select = m_parent;
        if (m_discardOnCancel && m_group) {
            // A clone that was never confirmed: remove it again, like cancelling the standard editor does
            delete m_group.data();
        } else if (m_group) {
            select = m_group;
        }
        emit finished(m_create ? nullptr : select);
    }

    void QuickGroupEditor::moreOptions(const QVariantMap& form)
    {
        if ((m_modified || m_create || m_discardOnCancel) && !save(form)) {
            return;
        }
        if (m_group) {
            emit moreOptionsRequested(m_group);
        }
    }
} // namespace ModernUI
