// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n
import org.kde.merkuro.mail.sieve

/*!
 * \brief Dialog to create a rule from an email.
 */
SieveRuleEditor {
    id: root

    required property string accountId
    required property int field
    required property string value

    function loadRule(): void {
        const script = root.manager.scriptForNewRule();
        if (!root.ready && root.manager.canEditRules(script)) {
            root.script = script;
            root.draft.loadCondition(root.manager.scriptModel, script, root.field, root.value);
            root.ready = true;
        }
    }

    dialog: true
    ready: false
    manager: SieveManager {}

    Component.onCompleted: root.manager.selectAccount(root.accountId)

    Connections {
        target: root.manager
        function onChanged(): void {
            root.loadRule();
        }
    }

    Kirigami.PlaceholderMessage {
        Layout.fillWidth: true
        Layout.margins: Kirigami.Units.gridUnit * 2
        visible: !root.ready && !root.manager.busy && root.manager.errorMessage.length === 0
        icon.name: "view-filter"
        text: root.manager.connectedToServer
            ? KI18n.i18nc("@info", "The rules can't be edited")
            : KI18n.i18nc("@info", "Server filters are turned off")
        explanation: root.manager.connectedToServer
            ? KI18n.i18nc("@info", "Fix the scripts of this account in the settings, under Server Filters.")
            : KI18n.i18nc("@info", "Turn on Sieve filters in the settings of this IMAP account to use them.")
    }
}
