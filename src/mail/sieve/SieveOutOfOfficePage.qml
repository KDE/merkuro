// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.formcard as FormCard
import org.kde.ki18n
import org.kde.merkuro.mail.sieve

SieveRulePage {
    id: root

    title: KI18n.i18nc("@title", "Out of Office")
    warnInactive: true
    ready: root.draft.canReply

    Component.onCompleted: root.draft.loadOutOfOffice(root.manager.scriptModel, root.script, root.row)

    Kirigami.PlaceholderMessage {
        Layout.fillWidth: true
        Layout.margins: Kirigami.Units.gridUnit * 2
        visible: !root.ready
        icon.name: "dialog-information"
        text: KI18n.i18nc("@info", "The server doesn't support automatic replies")
    }

    FormCard.FormCard {
        Layout.topMargin: Kirigami.Units.largeSpacing * 4
        visible: root.ready
        autoSeparators: true

        FormCard.FormSwitchDelegate {
            text: KI18n.i18nc("@option:check", "Send automatic replies")
            description: root.draft.ruleEnabled && root.draft.ended ? KI18n.i18nc("@info", "The last day is in the past, no replies are sent anymore.") : ""
            checked: root.draft.ruleEnabled
            onToggled: root.draft.ruleEnabled = checked
        }

        FormCard.FormDateTimeDelegate {
            visible: root.draft.canLimitDates
            enabled: root.draft.ruleEnabled
            text: KI18n.i18nc("@label:chooser", "First day")
            dateTimeDisplay: FormCard.FormDateTimeDelegate.DateTimeDisplay.Date
            resettable: true
            value: root.draft.startDate
            onValueChanged: root.draft.startDate = value
        }

        FormCard.FormDateTimeDelegate {
            visible: root.draft.canLimitDates
            enabled: root.draft.ruleEnabled
            text: KI18n.i18nc("@label:chooser", "Last day")
            dateTimeDisplay: FormCard.FormDateTimeDelegate.DateTimeDisplay.Date
            resettable: true
            value: root.draft.endDate
            onValueChanged: root.draft.endDate = value
            status: Kirigami.MessageType.Error
            statusMessage: root.draft.validDates ? "" : KI18n.i18nc("@info", "The last day is before the first day.")
        }
    }

    FormCard.FormHeader {
        visible: root.ready
        title: KI18n.i18nc("@title:group", "Reply")
    }

    FormCard.FormCard {
        visible: root.ready
        enabled: root.draft.ruleEnabled
        autoSeparators: true

        FormCard.FormTextFieldDelegate {
            label: KI18n.i18nc("@label:textbox", "Subject")
            placeholderText: KI18n.i18nc("@info:placeholder", "Optional")
            text: root.draft.replySubject
            onTextEdited: root.draft.replySubject = text
        }

        FormCard.FormTextAreaDelegate {
            label: KI18n.i18nc("@label:textbox", "Message")
            text: root.draft.replyMessage
            onTextChanged: root.draft.replyMessage = text
        }

        FormCard.FormSpinBoxDelegate {
            label: KI18n.i18nc("@label:spinbox", "Days between replies to the same sender (0 for the server's default)")
            from: 0
            to: 365
            value: root.draft.replyDays
            onValueChanged: root.draft.replyDays = value
        }

        FormCard.FormTextFieldDelegate {
            label: KI18n.i18nc("@label:textbox", "Your other addresses")
            placeholderText: KI18n.i18nc("@info:placeholder", "Optional, separated by commas")
            inputMethodHints: Qt.ImhEmailCharactersOnly
            text: root.draft.replyAddresses
            onTextEdited: root.draft.replyAddresses = text
        }
    }
}
