// SPDX-FileCopyrightText: 2021 Claudio Cambra <claudio.cambra@gmail.com>
// SPDX-License-Identifier: GPL-2.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import org.kde.kirigami as Kirigami

import org.kde.merkuro.calendar as Calendar
import org.kde.merkuro.components as MerkuroComponents

// A month page creates one of these per incidence and line, so keep it light: anything that is
// only needed while dragging belongs in dragStates.
Item {
    id: root

    objectName: "multiDayIncidenceDelegateBackgroundBackground"

    required property var incidenceData
    required property Item dragOverlay
    required property bool isDark

    // Passed by the view, so that not every delegate needs its own Kirigami.Theme object
    required property color themeTextColor
    required property font defaultFont
    required property font smallFont

    readonly property string incidenceId: incidenceData.incidenceId
    readonly property var incidencePtr: incidenceData.incidencePtr
    readonly property MerkuroComponents.KDateTime occurrenceDate: incidenceData.startTime
    readonly property MerkuroComponents.KDateTime occurrenceEndDate: incidenceData.endTime
    readonly property bool allDay: incidenceData.allDay
    readonly property color incidenceColor: incidenceData.color
    readonly property list<color> calendarColors: incidenceData.calendarColors

    property int month: 0
    property real dayWidth: 0
    property real parentViewSpacing: 0
    property int horizontalSpacing: 0 // In between incidence spaces
    property string openOccurrenceId: ""
    property bool isOpenOccurrence: openOccurrenceId.length > 0 && openOccurrenceId === incidenceId
    property bool reactToCurrentMonth: true
    readonly property bool isInCurrentMonth: !reactToCurrentMonth || occurrenceEndDate.month - 1 === month || occurrenceDate.month - 1 === month
    readonly property bool isMultiDay: !occurrenceDate.sameDay(occurrenceEndDate)
    readonly property bool backgroundShown: isOpenOccurrence || (isInCurrentMonth && allDay)

    property alias mouseArea: mouseArea
    property bool caught: false
    property real caughtX: 0
    property real caughtY: 0
    property bool dragDropEnabled: true
    /*! Whether to leave out the dot, the title is then in the color of the incidence. */
    property bool compact: false

    readonly property bool spaceRestricted: width < Kirigami.Units.gridUnit * 5
    // Depends on the width of a day and not of the incidence, so that either all incidences show their time or none
    readonly property bool timeShown: dayWidth >= Kirigami.Units.gridUnit * 9
    readonly property font labelFont: spaceRestricted ? smallFont : defaultFont

    readonly property color selectedContentColor: Calendar.ColorUtils.isDarkColor(incidenceColor) ? "white" : "black"
    property color contentColor: {
        if (isOpenOccurrence) {
            return selectedContentColor;
        }
        if (!backgroundShown && !compact) {
            return themeTextColor;
        }
        if (!backgroundShown) {
            return Calendar.ColorUtils.readableColor(incidenceColor, Calendar.CalendarUiUtils.viewColor);
        }
        return Calendar.ColorUtils.incidenceLabelColor(incidenceColor, Calendar.CalendarUiUtils.viewColor, occurrenceEndDate, Calendar.Config.pastEventsTransparencyLevel);
    }
    Behavior on contentColor { ColorAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic } }
    property color markerColor: isOpenOccurrence ? selectedContentColor : incidenceColor
    Behavior on markerColor { ColorAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic } }

    x: ((dayWidth + parentViewSpacing) * incidenceData.starts) + horizontalSpacing
    y: 0
    z: 10
    width: ((dayWidth + parentViewSpacing) * incidenceData.duration) - (horizontalSpacing * 2) - parentViewSpacing // Account for spacing added to x and for spacing at end of line
    height: parent.height
    opacity: isOpenOccurrence || isInCurrentMonth ? 1.0 : 0.5

    Drag.active: mouseArea.drag.active
    Drag.hotSpot.x: mouseArea.mouseX
    Drag.hotSpot.y: mouseArea.mouseY

    Loader {
        id: dragStates

        active: false
        sourceComponent: Item {
            states: [
                State {
                    name: "dragging"
                    when: mouseArea.drag.active
                    ParentChange { target: root; parent: root.dragOverlay }
                    PropertyChanges {
                        root.isOpenOccurrence: true
                    }
                },
                State {
                    name: "caught"
                    when: root.caught
                    ParentChange { target: root; parent: root.dragOverlay }
                    PropertyChanges {
                        root.x: root.caughtX
                        root.y: root.caughtY
                        root.opacity: 0
                    }
                }
            ]

            // When the incidence goes to the correct cell of the month grid
            transitions: Transition {
                to: "caught"
                NumberAnimation {
                    target: root
                    properties: "x,y"
                    duration: Kirigami.Units.shortDuration
                    easing.type: Easing.OutCubic
                }
                NumberAnimation {
                    target: root
                    property: "opacity"
                    duration: Kirigami.Units.longDuration
                    easing.type: Easing.OutCubic
                }
            }
        }
    }

    Loader {
        anchors.fill: parent
        active: root.backgroundShown
        sourceComponent: Calendar.IncidenceDelegateBackground {
            incidenceColor: root.incidenceColor
            incidenceEnd: root.occurrenceEndDate
            isInDayGridView: true
            isOpenOccurrence: root.isOpenOccurrence
            reactToCurrentMonth: root.reactToCurrentMonth
            isInCurrentMonth: root.isInCurrentMonth
            isDark: root.isDark
            allDay: root.allDay
            calendarColors: root.calendarColors
        }
    }

    // Positioned by hand, a layout per incidence is expensive
    Item {
        id: contents

        readonly property int spacing: 5
        readonly property real margin: root.spaceRestricted ? Kirigami.Units.smallSpacing / 2 : Kirigami.Units.smallSpacing
        readonly property real colorBarWidth: root.backgroundShown && root.calendarColors.length > 1 ? Kirigami.Units.smallSpacing : 0
        readonly property real labelX: root.compact ? 0 : dot.width + spacing
        readonly property real timeWidth: timeLabel.visible ? spacing + Math.ceil(timeLabel.implicitWidth) : 0
        // The marker keeps its spacing when it has no width
        readonly property real labelWidth: Math.max(0, width - labelX - spacing - timeWidth)

        // Whole pixels keep the text sharp
        function centered(itemHeight: real): real {
            return Math.ceil((height - Math.ceil(itemHeight)) / 2);
        }

        anchors {
            fill: parent
            leftMargin: margin + colorBarWidth
            rightMargin: margin
        }
        clip: true

        Rectangle {
            id: dot

            visible: !root.compact

            // All-day incidences keep the space of the dot, so that all labels are aligned
            y: contents.centered(height)
            width: Kirigami.Units.gridUnit / 2
            height: width
            radius: width / 2
            color: root.allDay ? "transparent" : root.markerColor

            Loader {
                anchors.fill: parent
                active: !root.allDay && !root.isOpenOccurrence && root.calendarColors.length > 1
                sourceComponent: Calendar.CalendarColorDot {
                    colors: root.calendarColors
                }
            }
        }

        Text {
            id: label

            y: contents.centered(height)
            x: contents.labelX
            width: root.isMultiDay ? Math.ceil(implicitWidth) : contents.labelWidth
            text: root.incidenceData.text
            clip: true
            elide: root.spaceRestricted ? Text.ElideNone : Text.ElideRight // Eliding takes up space
            font.family: root.labelFont.family
            font.weight: Font.Medium
            font.pointSize: root.labelFont.pointSize
            font.strikeout: root.incidenceData.todoCompleted
            renderType: Text.QtRendering
            color: root.contentColor
        }

        // Only has a width for multiday incidences
        Rectangle {
            id: marker

            y: contents.centered(height)
            x: label.x + label.width + contents.spacing
            width: root.isMultiDay ? Math.max(0, contents.labelWidth - label.width) : 0
            height: Kirigami.Units.gridUnit / 8
            radius: width / 2
            color: root.markerColor
        }

        Text {
            id: timeLabel

            y: contents.centered(height)
            x: marker.x + marker.width + contents.spacing
            visible: !root.allDay && root.timeShown
            text: {
                if (root.allDay) {
                    return "";
                }
                const time = root.incidenceData.incidenceType === Calendar.IncidenceWrapper.TypeTodo ? root.occurrenceEndDate : root.occurrenceDate;
                return time.toLocaleTimeString(Locale.NarrowFormat);
            }
            font.family: root.labelFont.family
            font.pointSize: root.labelFont.pointSize
            renderType: Text.QtRendering
            color: root.contentColor
        }
    }

    Calendar.IncidenceMouseArea {
        id: mouseArea
        incidenceData: root.incidenceData
        collectionId: root.incidenceData.collectionId

        preventStealing: !Kirigami.Settings.tabletMode && !Kirigami.Settings.isMobile
        drag.target: !Kirigami.Settings.isMobile && !root.incidenceData.isReadOnly && root.dragDropEnabled ? root : undefined
        onPressed: dragStates.active = true
        onReleased: root.Drag.drop()

        onViewClicked: Calendar.CalendarUiUtils.setUpView(root.incidenceData, root)
        onDeleteClicked: (incidencePtr, deleteDate) => Calendar.CalendarUiUtils.setUpDelete(root.incidencePtr, deleteDate, root.incidenceData)
        onTodoCompletedClicked: Calendar.CalendarUiUtils.completeTodo(root.incidencePtr)
    }
}
