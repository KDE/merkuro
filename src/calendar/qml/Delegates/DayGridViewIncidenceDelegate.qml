// SPDX-FileCopyrightText: 2021 Claudio Cambra <claudio.cambra@gmail.com>
// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

import org.kde.merkuro.calendar as Calendar
import org.kde.merkuro.components as MerkuroComponents

Item {
    id: incidenceDelegate

    required property Item dragOverlay

    required property int starts
    required property int duration
    required property var incidenceId
    required property var incidencePtr
    required property MerkuroComponents.KDateTime occurrenceDate
    required property MerkuroComponents.KDateTime occurrenceEndDate
    required property bool allDay
    required property bool isDark

    property int month: 0
    property real dayWidth: 0
    property real parentViewSpacing: 0
    property int horizontalSpacing: 0 // In between incidence spaces
    property real radius: Kirigami.Units.smallSpacing
    property string openOccurrenceId: ""
    property bool isOpenOccurrence: openOccurrenceId.length > 0 ?
        openOccurrenceId === incidenceDelegate.incidenceId : false
    property bool reactToCurrentMonth: true
    readonly property bool isInCurrentMonth: reactToCurrentMonth ?
        incidenceDelegate.occurrenceEndDate.month - 1 === incidenceDelegate.month || incidenceDelegate.occurrenceDate.month - 1 === incidenceDelegate.month :
        true
    readonly property bool isMultiDay: !occurrenceDate.sameDay(occurrenceEndDate)
    readonly property bool backgroundShown: isOpenOccurrence || (isInCurrentMonth && allDay)

    property alias mouseArea: mouseArea
    property bool repositionAnimationEnabled: false
    property bool caught: false
    property real caughtX: 0
    property real caughtY: 0
    property bool dragDropEnabled: true

    x: ((dayWidth + parentViewSpacing) * incidenceDelegate.starts) + horizontalSpacing
    y: 0
    z: 10
    width: ((dayWidth + parentViewSpacing) * incidenceDelegate.duration) - (horizontalSpacing * 2) - parentViewSpacing // Account for spacing added to x and for spacing at end of line
    height: parent.height
    opacity: isOpenOccurrence || isInCurrentMonth ? 1.0 : 0.5

    Behavior on opacity {
        NumberAnimation {
            duration: Kirigami.Units.longDuration
            easing.type: Easing.OutCubic
        }
    }

    // Drag reposition animations -- when the incidence goes to the correct cell of the monthgrid
    Behavior on x {
        enabled: repositionAnimationEnabled
        NumberAnimation {
            duration: Kirigami.Units.shortDuration
            easing.type: Easing.OutCubic
        }
    }

    Behavior on y {
        enabled: repositionAnimationEnabled
        NumberAnimation {
            duration: Kirigami.Units.shortDuration
            easing.type: Easing.OutCubic
        }
    }

    Drag.active: mouseArea.drag.active
    Drag.hotSpot.x: mouseArea.mouseX
    Drag.hotSpot.y: mouseArea.mouseY

    states: [
        State {
            when: !incidenceDelegate.mouseArea.drag.active && !incidenceDelegate.caught
        },
        State {
            when: incidenceDelegate.mouseArea.drag.active
            ParentChange { target: incidenceDelegate; parent: incidenceDelegate.dragOverlay }
            PropertyChanges {
                target: incidenceDelegate
                isOpenOccurrence: true
            }
        },
        State {
            when: incidenceDelegate.caught
            ParentChange { target: incidenceDelegate; parent: incidenceDelegate.dragOverlay }
            PropertyChanges {
                target: incidenceDelegate
                repositionAnimationEnabled: true
                x: caughtX
                y: caughtY
                opacity: 0
            }
        }
    ]

    Loader {
        id: backgroundLoader
        anchors.fill: parent
        active: incidenceDelegate.backgroundShown
        sourceComponent: IncidenceDelegateBackground {
            isInDayGridView: true
            isOpenOccurrence: incidenceDelegate.isOpenOccurrence
            reactToCurrentMonth: incidenceDelegate.reactToCurrentMonth
            isInCurrentMonth: incidenceDelegate.isInCurrentMonth
            isDark: incidenceDelegate.isDark
            allDay: incidenceDelegate.allDay
            calendarColors: modelData.calendarColors
        }
    }

    RowLayout {
        id: incidenceContents
        clip: true

        readonly property bool spaceRestricted: parent.width < Kirigami.Units.gridUnit * 5
        readonly property font font: spaceRestricted ? Kirigami.Theme.smallFont : Kirigami.Theme.defaultFont

        readonly property color textColor: incidenceDelegate.backgroundShown ?
            Calendar.LabelUtils.getIncidenceLabelColor(modelData.color, incidenceDelegate.isDark) : Kirigami.Theme.textColor
        readonly property color otherMonthTextColor: {
            if (incidenceDelegate.backgroundShown) {
                if (incidenceDelegate.isDark) {
                    return Calendar.LabelUtils.getDarkness(modelData.color) >= 0.5 ?
                        Qt.lighter(modelData.color, 2) : Qt.lighter(modelData.color, 1.5);
                }

                return Qt.darker(modelData.color, 3);
            }

            return Kirigami.Theme.textColor;
        }
        readonly property color selectedContentColor: Calendar.LabelUtils.isDarkColor(modelData.color) ? "white" : "black"
        readonly property color contentColor: incidenceDelegate.isOpenOccurrence ?
            selectedContentColor : incidenceDelegate.isInCurrentMonth ?
            textColor : otherMonthTextColor

        readonly property int leadingIconSize: Kirigami.Units.gridUnit / 2

        anchors {
            fill: parent
            leftMargin: (spaceRestricted ? Kirigami.Units.smallSpacing / 2 : Kirigami.Units.smallSpacing) + ((backgroundLoader.item as Calendar.IncidenceDelegateBackground)?.contentInset ?? 0)
            rightMargin: spaceRestricted ? Kirigami.Units.smallSpacing / 2 : Kirigami.Units.smallSpacing
        }

        Rectangle {
            id: dotRectangle
            width: incidenceContents.leadingIconSize
            height: width
            radius: width / 2

            // We want equal alignment for items that both have a dot, don't have a dot because they are all-day, and
            // items that don't have a dot because they represent todos. Hidden items are compressed to a size of 0 so
            // instead we set the color to transparent.
            color: incidenceDelegate.allDay ? "transparent" :
            incidenceDelegate.isOpenOccurrence ? incidenceContents.selectedContentColor : modelData.color
            Behavior on color { ColorAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic } }

            Loader {
                anchors.fill: parent
                active: !incidenceDelegate.allDay && !incidenceDelegate.isOpenOccurrence && modelData.calendarColors.length > 1
                sourceComponent: Calendar.CalendarColorDot {
                    colors: modelData.calendarColors
                }
            }
        }

        Text {
            id: incidenceSubjectLabel

            // Make sure to fill width on non-multiday incidences
            Layout.fillWidth: !incidenceDelegate.isMultiDay
            text: modelData.text
            clip: true
            elide: parent.spaceRestricted ? Text.ElideNone : Text.ElideRight // Eliding takes up space
            font.family: incidenceContents.font.family
            font.weight: Font.Medium
            font.pointSize: incidenceContents.font.pointSize
            font.strikeout: modelData.todoCompleted
            renderType: Text.QtRendering
            color: incidenceContents.contentColor
            Behavior on color { ColorAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic } }
        }

        Rectangle {
            id: widthMarker

            // Only display for wide multiday events
            Layout.fillWidth: incidenceDelegate.isMultiDay
            Layout.preferredHeight: Kirigami.Units.gridUnit / 8

            radius: width / 2
            color: incidenceDelegate.isOpenOccurrence ? incidenceContents.selectedContentColor : modelData.color
            Behavior on color { ColorAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic } }
        }

        Text {
            text: modelData.incidenceType === Calendar.IncidenceWrapper.TypeTodo ?
                incidenceDelegate.occurrenceEndDate.toLocaleTimeString(Locale.NarrowFormat) :
                incidenceDelegate.occurrenceDate.toLocaleTimeString(Locale.NarrowFormat)
            font.family: incidenceContents.font.family
            font.pointSize: incidenceContents.font.pointSize
            renderType: Text.QtRendering
            color: incidenceContents.contentColor
            Behavior on color { ColorAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic } }
            visible: !incidenceDelegate.allDay
        }
    }

    Calendar.IncidenceMouseArea {
        id: mouseArea
        incidenceData: modelData
        collectionId: modelData.collectionId

        preventStealing: !Kirigami.Settings.tabletMode && !Kirigami.Settings.isMobile
        drag.target: !Kirigami.Settings.isMobile && !modelData.isReadOnly && incidenceDelegate.dragDropEnabled ? parent : undefined
        onReleased: parent.Drag.drop()

        onViewClicked: Calendar.CalendarUiUtils.setUpView(modelData, incidenceDelegate)
        onDeleteClicked: Calendar.CalendarUiUtils.setUpDelete(incidenceDelegate.incidencePtr, deleteDate, modelData)
        onTodoCompletedClicked: Calendar.CalendarUiUtils.completeTodo(incidenceDelegate.incidencePtr)
    }
}
