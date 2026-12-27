// SPDX-FileCopyrightText: 2022 Devin Lin <devin@kde.org>
// SPDX-License-Identifier: GPL-2.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import QtQml.Models
import QtQuick.Templates as T

import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.components as Components

import org.kde.merkuro.components
import org.kde.ki18n

Item {
    id: root

    required property date datetime
    required property string from
    required property string to
    required property string sender
    required property string title
    required property var status
    required property var item
    required property var dispatchMode
    required property ItemSelectionModel selectionModel
    required property T.ItemDelegate control
    required property int index
    required property bool threaded
    required property bool expandable
    required property bool expanded
    required property int unreadDescendantCount
    required property var threadSenders

    readonly property bool hasSendAfter: !!(root.dispatchMode && root.dispatchMode.sendAfter instanceof Date && !isNaN(root.dispatchMode.sendAfter.getTime()))
    readonly property bool isScheduled: !!(root.dispatchMode && (!root.dispatchMode.automatic || root.hasSendAfter))

    readonly property string datetimeText: datetime.toLocaleTimeString(Qt.locale(), Locale.ShortFormat)
    readonly property string senderText: {
        if (!root.threaded || !root.expandable || root.expanded) {
            return root.displayName(root.from)
        }

        const names = []
        for (const sender of root.threadSenders) {
            const name = root.displayName(sender)
            if (name.length > 0 && !names.includes(name)) {
                names.push(name)
            }
        }
        return names.join(", ")
    }

    function displayName(address: string): string {
        const match = /^(.*?)\s*<[^>]*>$/.exec(address)
        return match ? match[1] : address
    }

    // Expected format for `from` is
    //     Some Name <email@domain.test>
    // The two properties bellow are for extracting the "name" and "email" part of the `from` field
    // while doing minor validation & sanity checks to avoid errors
    readonly property string fromEmail: {
        // If there are no `<>`s, it's likely that the email is in the following format instead:
        //     email@domain.test
        if (!(from.includes("<") && from.includes(">")))
            return from

        return /<(.*)>/.exec(root.from)[1]
    }
    readonly property string fromName: root.displayName(root.from)

    implicitHeight: root.control.implicitHeight
    height: implicitHeight
    children: [root.control]

    property bool checked: false

    function updateChecked(): void {
        root.checked = root.selectionModel.hasSelection && root.selectionModel.isRowSelected(root.index);
    }

    Component.onCompleted: updateChecked()
    // The view reuses the delegate for other messages
    onIndexChanged: updateChecked()

    readonly property bool unread: !!root.status && !root.status.isRead
    readonly property bool selected: root.selectionModel.currentIndex.row === root.index || root.checked

    signal openMailRequested()
    signal starMailRequested()
    signal contextMenuRequested()

    QQC2.ContextMenu.onRequested: root.contextMenuRequested()

    Connections {
        target: root.selectionModel

        function onSelectionChanged(): void {
            root.updateChecked();
        }
    }

    Connections {
        target: root.control

        function onClicked(): void {
            if (root.selectionModel.hasSelection) {
                root.selectionModel.select(root.selectionModel.model.index(root.index, 0), ItemSelectionModel.Toggle);
            } else {
                root.openMailRequested();
            }
        }

        function onPressAndHold(): void {
            root.selectionModel.clearCurrentIndex();
            root.selectionModel.select(root.selectionModel.model.index(root.index, 0), ItemSelectionModel.Toggle);
        }
    }

    readonly property Item mailContent: RowLayout {
        Layout.fillWidth: true
        spacing: Kirigami.Units.smallSpacing

        Loader {
            active: root.selectionModel.hasSelection
            visible: active
            Layout.rightMargin: Kirigami.Units.smallSpacing
            Layout.leftMargin: Kirigami.Units.smallSpacing

            sourceComponent: ColoredCheckbox {
                checked: root.checked
                onToggled: root.selectionModel.select(root.selectionModel.model.index(root.index, 0), ItemSelectionModel.Toggle)

                indicator {
                    implicitWidth: Kirigami.Units.gridUnit
                    implicitHeight: Kirigami.Units.gridUnit
                }
                leftPadding: Kirigami.Units.largeSpacing
                rightPadding: Kirigami.Units.largeSpacing
                topPadding: Kirigami.Units.largeSpacing
                bottomPadding: Kirigami.Units.largeSpacing
            }
        }

        Components.Avatar {
            name: root.fromName
            visible: !root.selectionModel.hasSelection
            // Use email address as unique identifier for image provider
            source: 'image://contact/' + root.fromEmail
            Layout.rightMargin: Kirigami.Units.largeSpacing
            sourceSize.width: Kirigami.Units.gridUnit + Kirigami.Units.largeSpacing * 2
            sourceSize.height: Kirigami.Units.gridUnit + Kirigami.Units.largeSpacing * 2
            Layout.preferredWidth: Kirigami.Units.gridUnit + Kirigami.Units.largeSpacing * 2
            Layout.preferredHeight: Kirigami.Units.gridUnit + Kirigami.Units.largeSpacing * 2
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing

            RowLayout {
                spacing: Kirigami.Units.smallSpacing
                Layout.fillWidth: true
                QQC2.Label {
                    Layout.fillWidth: true
                    text: root.senderText
                    elide: Text.ElideRight
                    font.weight: root.unread ? Font.Bold : Font.Normal
                }

                Loader {
                    active: root.threaded && root.unreadDescendantCount > 0
                    visible: active
                    Layout.preferredWidth: Kirigami.Units.gridUnit
                    Layout.preferredHeight: Kirigami.Units.gridUnit

                    sourceComponent: QQC2.Label {
                        text: root.unreadDescendantCount
                        color: Kirigami.Theme.highlightedTextColor
                        font.weight: Font.Bold
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter

                        background: Rectangle {
                            radius: height / 2
                            color: Kirigami.Theme.highlightColor
                        }

                        HoverHandler {
                            id: unreadChildrenHoverHandler
                        }

                        QQC2.ToolTip.visible: unreadChildrenHoverHandler.hovered
                        QQC2.ToolTip.text: KI18n.i18np("%1 unread message in this thread", "%1 unread messages in this thread", root.unreadDescendantCount)
                    }
                }

                Loader {
                    active: root.status.isImportant
                    visible: active
                    Layout.preferredWidth: Kirigami.Units.iconSizes.small
                    Layout.preferredHeight: Kirigami.Units.iconSizes.small

                    sourceComponent: QQC2.AbstractButton {
                        enabled: !root.selectionModel.hasSelection
                        contentItem: Kirigami.Icon {
                            source: 'favorite-favorited-symbolic'
                            color: 'yellow'
                            isMask: true
                        }
                        onClicked: root.starMailRequested()
                    }
                }

                QQC2.Label {
                    color: Kirigami.Theme.disabledTextColor
                    text: root.datetimeText
                }
            }

            QQC2.Label {
                Layout.fillWidth: true
                text: root.title
                elide: Text.ElideRight
                font.weight: root.unread ? Font.Bold : Font.Normal
            }

            Loader {
                Layout.alignment: Qt.AlignRight
                active: root.isScheduled
                visible: active

                sourceComponent: RowLayout {
                    spacing: Kirigami.Units.smallSpacing
    
                    HoverHandler {
                        id: scheduledHoverHandler
                    }
    
                    QQC2.ToolTip.visible: scheduledHoverHandler.hovered
                    QQC2.ToolTip.text: root.dispatchMode && root.dispatchMode.automatic
                        ? KI18n.i18nc("@info:tooltip %1 is a date and time", "Scheduled at %1", scheduledDate.text)
                        : KI18n.i18nc("@info:tooltip", "Require manual action. Use Send Now action to send immediately or use Reschedule action to set a date and time.")
    
                    Kirigami.Icon {
                        Layout.preferredWidth: Kirigami.Units.iconSizes.small
                        Layout.preferredHeight: Kirigami.Units.iconSizes.small
                        source: 'mail-queue-symbolic'
                    }
    
                    QQC2.Label {
                        id: scheduledDate
                        color: Kirigami.Theme.disabledTextColor
                        text: root.dispatchMode && root.dispatchMode.automatic
                            ? root.dispatchMode.sendAfter.toLocaleString(Qt.locale(), Locale.ShortFormat)
                            : KI18n.i18n("Manual")
                    }
                }
            }
        }
    }
}
