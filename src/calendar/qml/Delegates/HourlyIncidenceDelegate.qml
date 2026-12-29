// SPDX-FileCopyrightText: 2022 Claudio Cambra <claudio.cambra@gmail.com>
// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: GPL-2.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import org.kde.kirigami as Kirigami

import org.kde.merkuro.calendar as Calendar
import org.kde.merkuro.components as MerkuroComponents

// Keep it light: anything that is only needed while dragging or resizing belongs in dragStates or resizer.
Item {
    id: root

    objectName: "hourlyIncidenceDelegateBackgroundBackground"

    required property var incidenceData
    required property Item dragOverlay
    required property bool isDark
    required property string openOccurrenceId
    required property bool dragDropEnabled

    required property real dayWidth
    required property real periodHeight
    required property real periodsPerHour
    required property real incidenceSpacing
    required property real gridLineWidth

    /*! Whether to use a smaller font and smaller margins. */
    property bool compact: false

    // Passed by the view, so that not every delegate needs its own Kirigami.Theme object
    required property font defaultFont
    required property font smallFont

    readonly property var incidencePtr: incidenceData.incidencePtr
    readonly property MerkuroComponents.KDateTime occurrenceDate: incidenceData.startTime
    readonly property MerkuroComponents.KDateTime occurrenceEndDate: incidenceData.endTime
    readonly property color incidenceColor: incidenceData.color
    readonly property list<color> calendarColors: incidenceData.calendarColors
    readonly property real starts: incidenceData.starts
    readonly property real duration: incidenceData.duration

    readonly property int initialIncidenceHeight: (duration * periodHeight) - (incidenceSpacing * 2) + (duration / periodsPerHour * gridLineWidth) - gridLineWidth
    property bool isOpenOccurrence: mouseArea.lifted || (openOccurrenceId.length > 0 && openOccurrenceId === incidenceData.incidenceId)

    /*! Emitted when the incidence was dropped where it already is, so that nothing changes. */
    signal droppedInPlace()

    property alias mouseArea: mouseArea
    property bool caught: false
    property real caughtX: 0
    property real caughtY: 0
    property real caughtHeight: 0
    property real resizeHeight: 0
    property bool resizing: false

    property color textColor: isOpenOccurrence ?
        (Calendar.ColorUtils.isDarkColor(incidenceColor) ? "white" : "black") :
        Calendar.ColorUtils.incidenceLabelColor(incidenceColor, Calendar.CalendarUiUtils.viewColor, occurrenceEndDate, Calendar.Config.pastEventsTransparencyLevel)
    Behavior on textColor { ColorAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic } }

    x: incidenceSpacing + (incidenceData.priorTakenWidthShare * dayWidth)
    y: (starts * periodHeight) + incidenceSpacing + (starts / periodsPerHour * gridLineWidth)
    width: (dayWidth * incidenceData.widthShare) - (incidenceSpacing * 2)
    height: initialIncidenceHeight
    visible: !incidenceData.allDay

    onCaughtChanged: if (!caught) resizing = false

    Drag.active: mouseArea.drag.active
    Drag.hotSpot.x: mouseArea.mouseX
    Drag.hotSpot.y: dropTargetNudge

    property real dropTargetNudge: 0

    /*! Update the drop target after scrolling, as Qt only does it when the incidence or its hot spot moves. */
    function updateDropTarget(): void {
        dropTargetNudge = dropTargetNudge === 0 ? 0.01 : 0;
    }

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
                    when: root.caught && !root.resizing
                    ParentChange { target: root; parent: root.dragOverlay }
                    PropertyChanges {
                        root.x: root.caughtX
                        root.y: root.caughtY
                    }
                },
                State {
                    name: "resized"
                    when: root.caught
                    PropertyChanges {
                        root.height: root.caughtHeight
                    }
                },
                State {
                    name: "resizing"
                    when: root.resizing
                    PropertyChanges {
                        root.height: root.resizeHeight
                    }
                }
            ]

            // When the incidence goes to the correct slot of the hourly grid
            transitions: Transition {
                to: "caught,resized"
                NumberAnimation {
                    target: root
                    properties: "x,y,height"
                    duration: Kirigami.Units.shortDuration
                    easing.type: Easing.OutCubic
                }
            }
        }
    }

    Calendar.IncidenceDelegateBackground {
        incidenceColor: root.incidenceColor
        incidenceEnd: root.occurrenceEndDate
        isOpenOccurrence: root.isOpenOccurrence
        isDark: root.isDark
        calendarColors: root.calendarColors
    }

    // Positioned by hand, a layout per incidence is expensive
    Item {
        id: contents

        readonly property int spacing: 5
        readonly property bool isTinyHeight: root.height <= Kirigami.Units.gridUnit
        readonly property real horizontalMargin: root.compact ? Kirigami.Units.smallSpacing / 2 : Kirigami.Units.smallSpacing
        readonly property real verticalMargin: isTinyHeight ? 0 : Kirigami.Units.smallSpacing

        anchors {
            fill: parent
            leftMargin: horizontalMargin + (root.calendarColors.length > 1 ? Kirigami.Units.smallSpacing : 0)
            rightMargin: horizontalMargin
            topMargin: verticalMargin
            bottomMargin: verticalMargin
        }
        clip: true

        Text {
            width: contents.width
            height: Math.max(0, contents.height - (footer.active ? footer.height + contents.spacing : 0))
            text: root.incidenceData.text
            verticalAlignment: Text.AlignTop
            wrapMode: Text.Wrap
            elide: Text.ElideRight
            font.family: root.defaultFont.family
            font.pointSize: contents.isTinyHeight || root.compact ? root.smallFont.pointSize : root.defaultFont.pointSize
            font.weight: Font.Medium
            font.strikeout: root.incidenceData.todoCompleted
            renderType: Text.QtRendering
            color: root.textColor
        }

        Loader {
            id: footer

            active: contents.height > Kirigami.Units.gridUnit * 3
            // Whole pixels keep the text sharp
            y: Math.ceil(contents.height - height)
            width: contents.width
            sourceComponent: Item {
                implicitHeight: Math.max(icon.visible ? icon.height : 0, timeLabel.visible ? Math.ceil(timeLabel.implicitHeight) : 0)

                Kirigami.Icon {
                    id: icon

                    y: Math.ceil((parent.height - height) / 2)
                    width: Kirigami.Units.iconSizes.smallMedium
                    height: Kirigami.Units.iconSizes.smallMedium
                    source: root.incidenceData.incidenceTypeIcon
                    isMask: true
                    color: root.textColor
                    visible: contents.width > Kirigami.Units.gridUnit * 4
                }

                Text {
                    id: timeLabel

                    x: icon.visible ? icon.width + contents.spacing : 0
                    width: parent.width - x
                    y: Math.ceil((parent.height - Math.ceil(implicitHeight)) / 2)
                    horizontalAlignment: Text.AlignRight
                    // Zero-width space after the dash: when the tile is too
                    // narrow for the whole range, the label wraps there
                    // instead of in the middle of a time.
                    text: root.occurrenceDate.toLocaleTimeString(Locale.NarrowFormat) + "–\u200B" + root.occurrenceEndDate.toLocaleTimeString(Locale.NarrowFormat)
                    wrapMode: Text.Wrap
                    font.family: root.defaultFont.family
                    font.pointSize: root.defaultFont.pointSize
                    renderType: Text.QtRendering
                    color: root.textColor
                    visible: contents.width > Kirigami.Units.gridUnit * 3
                }
            }
        }
    }

    Calendar.IncidenceMouseArea {
        id: mouseArea

        readonly property bool draggable: !root.incidenceData.isReadOnly && root.dragDropEnabled

        preventStealing: !Kirigami.Settings.tabletMode && !Kirigami.Settings.isMobile
        liftable: draggable
        incidenceData: root.incidenceData
        collectionId: root.incidenceData.collectionId

        drag.target: draggable && (lifted || !Kirigami.Settings.isMobile) ? root : undefined
        onContainsMouseChanged: if (containsMouse) resizer.active = resizer.canResize
        onPressed: dragStates.active = true
        onReleased: root.Drag.drop()

        onViewClicked: Calendar.CalendarUiUtils.setUpView(root.incidenceData, root)
        onDeleteClicked: (incidencePtr, deleteDate) => Calendar.CalendarUiUtils.setUpDelete(root.incidencePtr, deleteDate, root.incidenceData)
        onTodoCompletedClicked: Calendar.CalendarUiUtils.completeTodo(root.incidencePtr)
    }

    // Created when the incidence is first hovered
    Loader {
        id: resizer

        readonly property bool canResize: !Kirigami.Settings.isMobile && !root.incidenceData.isReadOnly && root.incidenceData.resizeable

        active: false
        anchors {
            left: parent.left
            leftMargin: Kirigami.Units.smallSpacing
            right: parent.right
            rightMargin: Kirigami.Units.smallSpacing
            bottom: parent.bottom
        }
        height: 1
        z: Infinity
        sourceComponent: Calendar.ResizerSeparator {
            readonly property Item incidenceDelegate: root

            oversizeMouseAreaVertical: 2
            unhoveredColor: "transparent"

            onDragBegin: {
                root.resizeHeight = root.height;
                dragStates.active = true;
                root.resizing = true;
            }
            onDragPositionChanged: (changeX, changeY) => root.resizeHeight = Math.max(root.periodHeight, root.initialIncidenceHeight + changeY)
            // The drop that sets caught comes right after this signal
            onDragReleased: Qt.callLater(() => {
                if (!root.caught) {
                    root.resizing = false;
                }
            })
        }
    }
}
