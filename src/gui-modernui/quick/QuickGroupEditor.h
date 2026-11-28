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

#ifndef KEEPASSXC_MODERNUI_QUICKGROUPEDITOR_H
#define KEEPASSXC_MODERNUI_QUICKGROUPEDITOR_H

#include <QObject>
#include <QPointer>
#include <QVariantList>

#include "QuickIconLibrary.h"

class DatabaseWidget;
class Group;

namespace ModernUI
{
    /**
     * Editing session for the Qt Quick group editor (new, edit, or a fresh clone).
     *
     * Saving follows EditGroupWidget::apply(): the values are applied to a temporary clone and copied with
     * Group::copyDataFrom() (one modification), the icon can be applied to subgroups and entries, and the
     * browser integration options use Group::setCustomDataTriState() only when changed. A new group gets a
     * fresh UUID and is attached to its parent on save, as DatabaseWidget::switchToMainView(true) does.
     * A clone is created by the standard flow first; cancelling its editor removes it again. KeeShare,
     * the restriction key and the properties page stay in the standard editor ("Advanced").
     */
    class QuickGroupEditor : public QObject
    {
        Q_OBJECT
        Q_PROPERTY(bool creating READ creating CONSTANT)
        Q_PROPERTY(QString parentName READ parentName CONSTANT)
        Q_PROPERTY(QString name READ name CONSTANT)
        Q_PROPERTY(QString notes READ notes CONSTANT)
        Q_PROPERTY(bool expires READ expires CONSTANT)
        Q_PROPERTY(QString expiry READ expiry CONSTANT)
        Q_PROPERTY(int searching READ searching CONSTANT)
        Q_PROPERTY(bool inheritedSearching READ inheritedSearching CONSTANT)
        Q_PROPERTY(int autoType READ autoType CONSTANT)
        Q_PROPERTY(bool inheritedAutoType READ inheritedAutoType CONSTANT)
        Q_PROPERTY(bool customSequence READ customSequence CONSTANT)
        Q_PROPERTY(QString sequence READ sequence CONSTANT)
        Q_PROPERTY(int iconNumber READ iconNumber CONSTANT)
        Q_PROPERTY(QString iconUuid READ iconUuid CONSTANT)
        Q_PROPERTY(QString color READ color CONSTANT)
        Q_PROPERTY(ModernUI::QuickIconLibrary* icons READ icons CONSTANT)
        Q_PROPERTY(int entryCount READ entryCount CONSTANT)
        Q_PROPERTY(int groupCount READ groupCount CONSTANT)
        Q_PROPERTY(QVariantList browserOptions READ browserOptions CONSTANT)
        // Properties and plugin data ([{key, value}], without the keys marked for removal)
        Q_PROPERTY(QString uuid READ uuid CONSTANT)
        Q_PROPERTY(QString created READ created CONSTANT)
        Q_PROPERTY(QString lastModified READ lastModified CONSTANT)
        Q_PROPERTY(QVariantList customData READ customData NOTIFY customDataChanged)
        // KeeShare is only available in builds with KPXC_FEATURE_KEESHARE (standard editor page)
        Q_PROPERTY(bool keeShareAvailable READ keeShareAvailable CONSTANT)
        Q_PROPERTY(bool modified READ modified WRITE setModified NOTIFY modifiedChanged)
        Q_PROPERTY(QString error READ error NOTIFY errorChanged)

    public:
        // group == nullptr: create a new group under parentGroup. discardOnCancel: the group is a fresh clone.
        QuickGroupEditor(DatabaseWidget* dbWidget,
                         Group* group,
                         Group* parentGroup,
                         int imageKey,
                         bool discardOnCancel = false,
                         QObject* parent = nullptr);

        Group* group() const;
        bool creating() const;
        QString parentName() const;
        QString name() const;
        QString notes() const;
        bool expires() const;
        QString expiry() const;
        int searching() const;
        bool inheritedSearching() const;
        int autoType() const;
        bool inheritedAutoType() const;
        bool customSequence() const;
        QString sequence() const;
        int iconNumber() const;
        QString iconUuid() const;
        QString color() const;
        // The color of a group in the sidebar ("#rrggbb" or empty). KDBX has no such field for groups: it
        // is kept in the group's custom data, where other KeePass programs leave it alone.
        static QString groupColor(const Group* group);
        static void setGroupColor(Group* group, const QString& color);
        static const QString ColorKey;
        QuickIconLibrary* icons() const;
        int entryCount() const;
        int groupCount() const;
        QVariantList browserOptions() const;
        bool modified() const;
        void setModified(bool modified);
        QString error() const;
        QString uuid() const;
        QString created() const;
        QString lastModified() const;
        QVariantList customData() const;
        bool keeShareAvailable() const;

        // Marks plugin data for removal after confirmation (applied on save)
        Q_INVOKABLE void removeCustomData(const QString& key);

        /**
         * form: name, notes, expires, expiry ("yyyy-MM-dd"), searching, autoType (0 inherit, 1 enable,
         * 2 disable), customSequence, sequence, iconNumber, iconUuid, applyIconTo ("none", "groups",
         * "entries", "all"), browser ({option key: tri-state}).
         */
        // Color dialog; returns the picked "#rrggbb", or `current` when cancelled
        Q_INVOKABLE QString pickColor(const QString& current);
        // Another group with this name next to this one. Allowed (groups are told apart by their id), but
        // worth a hint.
        Q_INVOKABLE bool nameTaken(const QString& name) const;
        Q_INVOKABLE bool save(const QVariantMap& form);
        Q_INVOKABLE void cancel();
        // Saves when needed, then opens the standard editor on its KeeShare page
        Q_INVOKABLE void moreOptions(const QVariantMap& form);

    signals:
        void finished(Group* savedGroup);
        void moreOptionsRequested(Group* group);
        void modifiedChanged();
        // Asks the page to save its form now (QuickBridge, before a lock or reload takes the database away)
        void commitRequested();
        void errorChanged();
        void customDataChanged();

    private:
        Group* sourceParent() const;
        void setError(const QString& error);

        QPointer<DatabaseWidget> m_dbWidget;
        QPointer<Group> m_group;
        QPointer<Group> m_parent;
        bool m_create;
        bool m_discardOnCancel;
        bool m_modified = false;
        QStringList m_removedCustomData;
        QString m_error;
        QuickIconLibrary* m_icons;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_QUICKGROUPEDITOR_H
