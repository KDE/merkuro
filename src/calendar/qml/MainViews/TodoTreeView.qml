// SPDX-FileCopyrightText: 2021 Claudio Cambra <claudio.cambra@gmail.com>

// SPDX-License-Identifier: GPL-2.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.delegates as Delegates
import org.kde.kitemmodels

import org.kde.merkuro.calendar as Calendar
import org.kde.merkuro.components as MerkuroComponents

ListView {
    id: root

    readonly property Item dragOverlay: QQC2.Overlay.overlay

    // We need to store a copy of opened incidence data or we will lose it as we scroll the listviews.
    function viewAndRetainTodoData(todoData, incidenceItem) {
        retainedTodoData = {
            incidencePtr: todoData.incidencePtr,
            incidenceId: todoData.incidenceId,
            text: todoData.text,
            color: todoData.color,
            startTime: todoData.startTime,
            endTime: todoData.endTime,
            allDay: todoData.allDay,
            durationString: todoData.durationString
        };
        Calendar.CalendarUiUtils.setUpView(retainedTodoData, incidenceItem);
    }

    property var retainedTodoData: ({})
    property var retainedCollectionData: ({})

    property var filterCollectionDetails

    property int showCompleted: Calendar.TodoSortFilterProxyModel.ShowAll
    property int sortBy: Calendar.TodoSortFilterProxyModel.SummaryColumn
    property bool ascendingOrder: false
    property bool dragDropEnabled: true

    readonly property bool isDark: Calendar.CalendarUiUtils.darkMode

    currentIndex: -1
    clip: true

    section {
        criteria: sortBy === Calendar.TodoSortFilterProxyModel.SummaryColumn ?
            ViewSection.FirstCharacter : ViewSection.FullString
        property: switch(sortBy) {
            case Calendar.TodoSortFilterProxyModel.PriorityColumn:
                return "topMostParentPriority";
            case Calendar.TodoSortFilterProxyModel.DueDateColumn:
                return "topMostParentDueDate";
            case Calendar.TodoSortFilterProxyModel.SummaryColumn:
            default:
                return "topMostParentSummary";
        }
        delegate: Kirigami.ListSectionHeader {
            id: listSection

            required property string section
            readonly property bool dateSort: root.sortBy === Calendar.TodoSortFilterProxyModel.DueDateColumn
            readonly property bool isOverdue: dateSort && section === i18n("Overdue")
            readonly property bool isToday: dateSort && section === i18n("Today")

            width: root.width

            text: {
                switch(root.sortBy) {
                    case Calendar.TodoSortFilterProxyModel.PriorityColumn:
                        return section !== "--" ? i18n("Priority %1", section) : i18n("No set priority");
                    case Calendar.TodoSortFilterProxyModel.DueDateColumn:
                    case Calendar.TodoSortFilterProxyModel.SummaryColumn:
                    default:
                        return section;
                }
            }

            contentItem: Kirigami.Heading {
                opacity: listSection.isOverdue || listSection.isToday ? 1 : 0.7
                level: 5
                type: Kirigami.Heading.Primary
                text: listSection.text
                elide: Text.ElideRight

                font.weight: Font.Bold
                color: listSection.isOverdue ? Kirigami.Theme.negativeTextColor : listSection.isToday ? Kirigami.Theme.highlightColor : Kirigami.Theme.textColor
            }
        }
    }

    MouseArea {
        id: incidenceDeselectorMouseArea
        anchors.fill: parent
        enabled: !Kirigami.Settings.isMobile
        parent: background
        onClicked: Calendar.CalendarUiUtils.appMain.incidenceInfoViewer.close()
        propagateComposedEvents: true
    }

    Kirigami.PlaceholderMessage {
        id: allTasksPlaceholderMessage
        anchors.centerIn: parent
        visible: (!Calendar.Filter.collectionId || Calendar.Filter.collectionId < 0) && Calendar.CalendarManager.enabledTodoCollections.length === 0 && parent.count === 0
        text: i18n("No task sets enabled.")
    }

    Kirigami.PlaceholderMessage {
        id: collectionPlaceholderMessage
        anchors.centerIn: parent
        visible: Calendar.Filter && Calendar.Filter.collectionId >= 0 && !Calendar.CalendarManager.enabledTodoCollections.includes(Calendar.Filter.collectionId) && parent.count === 0
        text: i18n("Calendar is not enabled")
        helpfulAction: Kirigami.Action {
            icon.name: "gtk-yes"
            text: i18n("Enable")
            onTriggered: Calendar.CalendarManager.toggleCollection(root.filterCollectionDetails.id)
        }
    }

    Kirigami.PlaceholderMessage {
        anchors.centerIn: parent
        visible: parent.count === 0 && !allTasksPlaceholderMessage.visible && !collectionPlaceholderMessage.visible
        text: root.showCompleted === Calendar.TodoSortFilterProxyModel.ShowCompleteOnly ?
            i18n("No tasks completed") : i18n("No tasks left to complete")
        helpfulAction: Kirigami.Action {
            text: i18n("Create")
            icon.name: "list-add"
            onTriggered: Calendar.IncidenceEditorManager.openNewIncidenceEditorDialog(root.QQC2.ApplicationWindow.window, Calendar.IncidenceWrapper.TypeTodo, MerkuroComponents.KDateTimeFactory.now(), Calendar.Filter.collectionId);
        }
    }

    model: KDescendantsProxyModel {
        model: Calendar.TodoSortFilterProxyModel {
            id: todoModel
            calendar: Calendar.CalendarManager.calendar
            incidenceChanger: Calendar.CalendarManager.incidenceChanger
            filterObject: Calendar.Filter
            showCompleted: root.showCompleted
            sortBy: root.sortBy
            sortAscending: root.ascendingOrder
            showCompletedSubtodosInIncomplete: Calendar.Config.showCompletedSubtodos
        }
    }

    delegate: Delegates.RoundedItemDelegate {
        id: listItem

        readonly property bool validEndDt: model.endTime.isValid
        readonly property bool compact: root.width < Kirigami.Units.gridUnit * 28
        readonly property real indentation: (kDescendantLevel - 1) * Kirigami.Units.gridUnit * 1.5
        readonly property string priorityText: priority > 0 ? i18n("Priority %1", Calendar.LabelUtils.priorityString(priority)) : ""

        property alias mouseArea: mouseArea
        property bool repositionAnimationEnabled: false
        property bool caught: false
        property real caughtX: x
        property real caughtY: y

        required property var model
        required property int index
        required property int kDescendantLevel
        required property bool kDescendantExpandable
        required property bool kDescendantExpanded

        required property string displayDueDate
        required property string compactDueDate
        required property string collectionName
        required property bool isOverdue
        required property int percent
        required property bool todoCompleted
        required property bool isReadOnly
        required property var color
        required property var incidencePtr
        required property var collectionId
        required property MerkuroComponents.KDateTime startTime
        required property MerkuroComponents.KDateTime endTime
        required property int priority
        required property var todoCategories
        required property bool recurs

        objectName: "taskDelegate"

        Drag.active: mouseArea.drag.active
        Drag.hotSpot.x: mouseArea.mouseX
        Drag.hotSpot.y: mouseArea.mouseY

        Kirigami.Theme.inherit: false
        Kirigami.Theme.colorSet: Kirigami.Theme.View
        Kirigami.Theme.highlightColor: Calendar.LabelUtils.getIncidenceDelegateBackgroundColor(color, root.isDark)

        Behavior on x {
            enabled: listItem.repositionAnimationEnabled
            NumberAnimation {
                duration: Kirigami.Units.shortDuration
                easing.type: Easing.OutCubic
            }
        }

        Behavior on y {
            enabled: listItem.repositionAnimationEnabled
            NumberAnimation {
                duration: Kirigami.Units.shortDuration
                easing.type: Easing.OutCubic
            }
        }

        states: [
            State {
                when: listItem.mouseArea.drag.active
                ParentChange { target: listItem; parent: root.dragOverlay }
                PropertyChanges { target: listItem; highlighted: true; z: 9999 }
            },
            State {
                when: listItem.caught
                ParentChange { target: listItem; parent: root.dragOverlay }
                PropertyChanges {
                    target: listItem
                    repositionAnimationEnabled: true
                    x: caughtX
                    y: caughtY
                }
            }
        ]

        onClicked: root.viewAndRetainTodoData(model, listItem);

        Accessible.description: [listItem.displayDueDate, listItem.priorityText].filter(text => text.length > 0).join(", ")

        Kirigami.Separator {
            anchors {
                left: parent.left
                leftMargin: listItem.leftPadding + listItem.indentation
                right: parent.right
                rightMargin: listItem.rightPadding
                bottom: parent.bottom
            }
            opacity: 0.5
            visible: !listItem.Drag.active && listItem.ListView.nextSection === listItem.ListView.section
        }

        contentItem: Calendar.IncidenceMouseArea {
            id: mouseArea

            implicitHeight: todoItemContents.implicitHeight

            incidenceData: listItem.model
            collectionId: listItem.collectionId
            anchors.fill: null

            preventStealing: !Kirigami.Settings.tabletMode && !Kirigami.Settings.isMobile

            drag.target: !Kirigami.Settings.isMobile && !listItem.isReadOnly && root.dragDropEnabled ? listItem : undefined
            onReleased: listItem.Drag.drop()

            onViewClicked: listItem.clicked()
            onDeleteClicked: Calendar.CalendarUiUtils.setUpDelete(listItem.incidencePtr,
                                                         listItem.endTime.isValid ? listItem.endTime :
                                                                         listItem.startTime.isValid ? listItem.startTime :
                                                                                           MerkuroComponents.KDateTimeFactory.invalid())
            onTodoCompletedClicked: listItem.model.checked = listItem.model.checked === 0 ? 2 : 0

            GridLayout {
                id: todoItemContents

                anchors {
                    left: parent.left
                    right: parent.right
                    verticalCenter: parent.verticalCenter
                }

                columns: 4
                rows: 3
                columnSpacing: Kirigami.Units.largeSpacing
                rowSpacing: Kirigami.Units.smallSpacing

                Calendar.TodoCheckBox {
                    id: checkBox

                    // The touch area is larger than the space taken in the layout
                    readonly property real overlap: (Kirigami.Units.iconSizes.smallMedium - Kirigami.Units.gridUnit * 2) / 2

                    Layout.row: 0
                    Layout.column: 0
                    Layout.preferredWidth: Kirigami.Units.gridUnit * 2
                    Layout.preferredHeight: Kirigami.Units.gridUnit * 2
                    Layout.margins: overlap
                    Layout.leftMargin: overlap + listItem.indentation

                    todoCompleted: listItem.todoCompleted
                    todoCompletion: listItem.percent
                    todoPtr: listItem.incidencePtr
                    color: {
                        if (!listItem.todoCompleted && listItem.priority > 0 && listItem.priority < 5) {
                            return Kirigami.Theme.negativeTextColor;
                        }
                        if (!listItem.todoCompleted && listItem.priority === 5) {
                            return Kirigami.Theme.neutralTextColor;
                        }
                        return listItem.color;
                    }

                    QQC2.ToolTip.visible: hovered && listItem.priorityText.length > 0
                    QQC2.ToolTip.text: listItem.priorityText
                    QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
                }

                QQC2.Label {
                    Layout.row: 0
                    Layout.column: 1
                    Layout.columnSpan: !listItem.compact ? 1 : listItem.kDescendantExpandable ? 2 : 3
                    Layout.fillWidth: true
                    text: listItem.model.text
                    font.strikeout: listItem.todoCompleted
                    font.weight: Font.Medium
                    color: listItem.todoCompleted ? Kirigami.Theme.disabledTextColor : Kirigami.Theme.textColor
                    wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                }

                RowLayout {
                    Layout.row: 1
                    Layout.column: 1
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing

                    Rectangle {
                        Layout.preferredWidth: Kirigami.Units.smallSpacing * 2
                        Layout.preferredHeight: Layout.preferredWidth
                        radius: width / 2
                        color: listItem.color
                    }

                    QQC2.Label {
                        Layout.fillWidth: true
                        Layout.maximumWidth: Math.ceil(implicitWidth)
                        text: listItem.collectionName
                        elide: Text.ElideRight
                        font: Kirigami.Theme.smallFont
                        color: Kirigami.Theme.disabledTextColor
                    }

                    Kirigami.Icon {
                        source: "task-recurring"
                        visible: listItem.recurs
                        Layout.preferredWidth: Kirigami.Units.iconSizes.small
                        Layout.preferredHeight: Layout.preferredWidth
                        opacity: 0.65
                    }

                    Item { Layout.fillWidth: true }
                }

                QQC2.Label {
                    id: dateLabel
                    Layout.row: listItem.compact ? 1 : 0
                    Layout.column: 2
                    Layout.rowSpan: listItem.compact ? 1 : 2
                    Layout.columnSpan: listItem.compact ? 2 : 1
                    Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
                    visible: listItem.validEndDt
                    text: listItem.compactDueDate
                    color: listItem.isOverdue ? Kirigami.Theme.negativeTextColor : Kirigami.Theme.linkColor
                    font: Kirigami.Theme.smallFont
                    leftPadding: Kirigami.Units.smallSpacing
                    rightPadding: leftPadding
                    topPadding: 1
                    bottomPadding: topPadding
                    background: Rectangle {
                        radius: Kirigami.Units.cornerRadius
                        color: Qt.alpha(dateLabel.color, 0.12)
                    }
                    QQC2.ToolTip.visible: dateHover.hovered
                    QQC2.ToolTip.text: listItem.displayDueDate
                    HoverHandler { id: dateHover }
                }

                Item {
                    Layout.row: 0
                    Layout.column: 3
                    Layout.rowSpan: listItem.compact ? 1 : 2
                    // Reserved in the wide layout to keep the dates aligned
                    visible: !listItem.compact || listItem.kDescendantExpandable
                    implicitWidth: Kirigami.Units.iconSizes.smallMedium
                    implicitHeight: Kirigami.Units.iconSizes.smallMedium

                    QQC2.ToolButton {
                        anchors.centerIn: parent
                        width: Kirigami.Settings.tabletMode || Kirigami.Settings.hasTransientTouchInput ? Kirigami.Units.gridUnit * 2 : parent.width
                        height: width
                        padding: 0
                        visible: listItem.kDescendantExpandable
                        display: QQC2.AbstractButton.IconOnly
                        text: listItem.kDescendantExpanded ? i18nc("@action:button", "Collapse Subtasks") : i18nc("@action:button", "Expand Subtasks")
                        icon.name: listItem.kDescendantExpanded ? "go-up-symbolic" : "go-down-symbolic"
                        icon.width: Kirigami.Units.iconSizes.small
                        icon.height: Kirigami.Units.iconSizes.small
                        onClicked: root.model.toggleChildren(listItem.index)

                        QQC2.ToolTip.visible: hovered
                        QQC2.ToolTip.text: text
                        QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
                    }
                }

                Flow {
                    id: tagFlow
                    Layout.row: 2
                    Layout.column: 1
                    Layout.columnSpan: 3
                    Layout.fillWidth: true
                    visible: tagsRepeater.count > 0
                    spacing: Kirigami.Units.smallSpacing

                    Repeater {
                        id: tagsRepeater
                        model: listItem.todoCategories // From todoModel

                        delegate: Kirigami.Chip {
                            required property string modelData
                            width: implicitWidth > tagFlow.width ? tagFlow.width : implicitWidth
                            text: modelData
                            closable: false
                        }
                    }
                }
            }
        }
    }
}
