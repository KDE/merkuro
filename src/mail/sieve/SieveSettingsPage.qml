// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import Qt.labs.qmlmodels
import org.kde.kirigami as Kirigami
import org.kde.ki18n
import org.kde.akonadi as Akonadi
import org.kde.kitemmodels
import org.kde.merkuro.mail.sieve

Kirigami.ScrollablePage {
    id: root

    readonly property SieveManager manager: SieveManager {}
    // The settings window shows the pushed page next to this one.
    property Kirigami.Page childPage: null
    readonly property bool editable: root.childPage === null && root.manager.connectedToServer && !root.manager.busy && !root.manager.dirty

    title: KI18n.i18nc("@title", "Server Filters")

    function selectFirstAccount(): void {
        if (root.manager.accountId.length === 0 && accounts.count > 0) {
            root.manager.selectAccount(String(accounts.valueAt(0)));
        }
    }

    function editRule(script: string, row: int): void {
        root.Kirigami.PageStack.push(ruleEditor, { script: script, row: row });
    }

    function editOutOfOffice(script: string, row: int): void {
        root.Kirigami.PageStack.push(outOfOfficePage, { script: script, row: row });
    }

    function editScript(name: string): void {
        root.manager.openScript(name);
        root.Kirigami.PageStack.push(scriptEditor);
    }

    function createScript(name: string): void {
        root.manager.createScript(name);
        if (root.manager.newScript) {
            root.Kirigami.PageStack.push(scriptEditor);
        }
    }

    Component.onCompleted: root.selectFirstAccount()

    Connections {
        target: root.manager

        function onAccountsChanged(): void {
            Qt.callLater(root.selectFirstAccount);
        }
    }

    actions: [
        Kirigami.Action {
            text: KI18n.i18nc("@action", "Out of Office…")
            icon.name: "appointment-new"
            displayHint: Kirigami.DisplayHint.KeepVisible
            enabled: root.editable && root.manager.canEditRules(root.manager.scriptForNewRule())
            onTriggered: {
                const script = root.manager.scriptForNewRule();
                root.editOutOfOffice(script, root.manager.scriptModel.outOfOfficeRow(script));
            }
        },
        Kirigami.Action {
            text: KI18n.i18nc("@action", "New Script…")
            icon.name: "document-new"
            enabled: root.editable
            onTriggered: newScriptDialog.open()
        },
        Kirigami.Action {
            text: KI18n.i18nc("@action", "Account Settings…")
            icon.name: "configure"
            enabled: root.manager.accountId.length > 0 && root.childPage === null && !root.manager.busy && !root.manager.dirty
            displayHint: Kirigami.DisplayHint.AlwaysHide
            onTriggered: agentConfiguration.editIdentifier(root.manager.accountId)
        },
        Kirigami.Action {
            text: KI18n.i18nc("@action", "Refresh")
            icon.name: "view-refresh"
            enabled: root.manager.accountId.length > 0 && root.childPage === null && !root.manager.busy && !root.manager.dirty
            displayHint: Kirigami.DisplayHint.AlwaysHide
            onTriggered: root.manager.refresh()
        }
    ]

    Component {
        id: ruleEditor

        SieveRuleEditor {
            manager: root.manager
            Component.onCompleted: root.childPage = this
        }
    }

    Component {
        id: outOfOfficePage

        SieveOutOfOfficePage {
            manager: root.manager
            Component.onCompleted: root.childPage = this
        }
    }

    QQC2.Dialog {
        id: newScriptDialog

        title: KI18n.i18nc("@title:dialog", "New Script")
        parent: root.QQC2.Overlay.overlay
        anchors.centerIn: parent
        modal: true
        standardButtons: QQC2.Dialog.Ok | QQC2.Dialog.Cancel

        onOpened: {
            scriptName.text = "";
            scriptName.forceActiveFocus();
        }
        onAccepted: root.createScript(scriptName.text)

        QQC2.TextField {
            id: scriptName

            placeholderText: KI18n.i18nc("@info:placeholder", "Script name")
            Accessible.name: placeholderText
            onAccepted: newScriptDialog.accept()
        }
    }

    // The connection to the filter server is part of the settings of the IMAP account.
    Akonadi.AgentConfiguration {
        id: agentConfiguration

        onErrorOccurred: error => (root.QQC2.ApplicationWindow.window as Kirigami.ApplicationWindow).showPassiveNotification(error)
        onConfigurationRequested: session => {
            const stack = (root.QQC2.ApplicationWindow.window as Kirigami.ApplicationWindow).pageStack;
            const page = stack.pushDialogLayer(session.page, {
                configuration: session
            }, {
                width: Kirigami.Units.gridUnit * 25,
                height: Kirigami.Units.gridUnit * 40
            });
            if (!page) {
                session.cancel();
                return;
            }
            session.finished.connect(() => {
                page.closeDialog();
                root.manager.refresh();
            });
            page.Component.destruction.connect(() => session.cancel());
        }
    }

    header: ColumnLayout {
        spacing: 0

        SieveMessages {
            Layout.fillWidth: true
            manager: root.manager
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.margins: Kirigami.Units.largeSpacing
            spacing: Kirigami.Units.largeSpacing

            QQC2.ComboBox {
                id: accounts

                Layout.fillWidth: true
                Layout.maximumWidth: Kirigami.Units.gridUnit * 16
                visible: count > 1
                model: root.manager.accounts
                textRole: "name"
                valueRole: "id"
                currentIndex: root.manager.accounts.findIndex(account => account.id === root.manager.accountId)
                enabled: root.childPage === null && !root.manager.busy && !root.manager.dirty
                Accessible.name: KI18n.i18nc("@label:listbox", "IMAP account")
                onActivated: function(index: int): void {
                    root.manager.selectAccount(String(valueAt(index)));
                }
            }

            Kirigami.SearchField {
                id: searchField

                Layout.fillWidth: true
                enabled: root.manager.scripts.length > 0
            }
        }

        Kirigami.Separator {
            Layout.fillWidth: true
        }
    }

    ListView {
        id: ruleList

        reuseItems: false
        currentIndex: -1

        property int dropIndex: -1

        model: KDescendantsProxyModel {
            id: treeModel

            model: KSortFilterProxyModel {
                sourceModel: root.manager.scriptModel
                filterRoleName: "search"
                filterString: searchField.text
                filterCaseSensitivity: Qt.CaseInsensitive
                recursiveFilteringEnabled: true
                autoAcceptChildRows: true
            }
        }

        delegate: DelegateChooser {
            role: "isScript"

            DelegateChoice {
                roleValue: true

                SieveScriptDelegate {
                    id: scriptDelegate

                    manager: root.manager
                    enabled: root.editable
                    onClicked: treeModel.toggleChildren(scriptDelegate.index)
                    onEditRequested: root.editScript(scriptDelegate.scriptName)
                    onRuleRequested: root.editRule(scriptDelegate.scriptName, -1)
                }
            }

            DelegateChoice {
                roleValue: false

                SieveRuleDelegate {
                    id: ruleDelegate

                    manager: root.manager
                    enabled: root.editable
                    reorderable: searchField.text.length === 0
                    dropAreaHovered: ruleDelegate.index === ruleList.dropIndex
                    onDraggedOver: index => ruleList.dropIndex = index
                    // The delegate might not survive the move.
                    onMoveRequested: offset => Qt.callLater(root.manager.moveRule, ruleDelegate.scriptName, ruleDelegate.ruleRow, ruleDelegate.ruleRow + offset)
                    onClicked: {
                        if (ruleDelegate.outOfOffice) {
                            root.editOutOfOffice(ruleDelegate.scriptName, ruleDelegate.ruleRow);
                        } else if (ruleDelegate.editable) {
                            root.editRule(ruleDelegate.scriptName, ruleDelegate.ruleRow);
                        } else {
                            root.editScript(ruleDelegate.scriptName);
                        }
                    }
                }
            }
        }

        Kirigami.PlaceholderMessage {
            anchors.centerIn: parent
            width: parent.width - Kirigami.Units.gridUnit * 4
            visible: ruleList.count === 0 && !root.manager.busy && !(accounts.count === 0 && root.manager.loadingAccounts)
            icon.name: "view-filter"
            text: {
                if (accounts.count === 0) {
                    return KI18n.i18nc("@info", "No account with server filters");
                }
                if (!root.manager.connectedToServer) {
                    return KI18n.i18nc("@info", "Not connected to the filter server");
                }
                return searchField.text.length > 0
                    ? KI18n.i18nc("@info", "No matching rules")
                    : KI18n.i18nc("@info", "No rules yet");
            }
            explanation: {
                if (accounts.count === 0) {
                    return KI18n.i18nc("@info", "Turn on Sieve filters in the settings of an IMAP account to use them.");
                }
                if (!root.manager.connectedToServer) {
                    return "";
                }
                return searchField.text.length > 0
                    ? ""
                    : KI18n.i18nc("@info", "Rules let you take actions automatically when a message arrives.");
            }
            helpfulAction: root.manager.connectedToServer ? createRuleAction : connectionAction
        }

        Kirigami.Action {
            id: createRuleAction

            // Otherwise the rules are created from their script.
            enabled: root.editable && root.manager.scripts.length === 0
            text: KI18n.i18nc("@action:button", "Create Rule")
            icon.name: "list-add"
            onTriggered: root.editRule("", -1)
        }

        Kirigami.Action {
            id: connectionAction

            enabled: root.manager.accountId.length > 0 && !root.manager.connectedToServer && !root.manager.busy
            text: KI18n.i18nc("@action:button", "Account Settings…")
            icon.name: "configure"
            onTriggered: agentConfiguration.editIdentifier(root.manager.accountId)
        }
    }

    Component {
        id: scriptEditor

        SieveEditor {
            manager: root.manager
            Component.onCompleted: root.childPage = this
        }
    }
}
