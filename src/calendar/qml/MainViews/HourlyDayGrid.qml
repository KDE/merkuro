// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: GPL-2.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import org.kde.kirigami as Kirigami
import org.kde.merkuro.calendar as Calendar
import org.kde.merkuro.components as MerkuroComponents

/*!
 * Background, drop target and tap target of a single day column in the hourly view.
 */
Item {
    id: root

    /*! The day displayed by this column; only the date part is used. */
    required property MerkuroComponents.KDateTime date
    required property real hourHeight
    required property real gridLineWidth
    property color color: Kirigami.Theme.backgroundColor

    readonly property int slotsPerHour: 4
    readonly property int slotMinutes: 60 / slotsPerHour
    readonly property real slotHeight: hourHeight / slotsPerHour
    readonly property alias containsDrag: dropArea.containsDrag
    readonly property alias tapHandler: tapHandler

    /*!
     * Emitted when something is dropped on the column.
     */
    signal dropped(drop: DragEvent, slotStart: MerkuroComponents.KDateTime, slotRect: rect)
    signal deselect()

    /*! Start of the event suggested in the view, only shown when it is on this day. */
    property MerkuroComponents.KDateTime newEventStart: MerkuroComponents.KDateTimeFactory.invalid()

    /*! Emitted when the user taps an hour. */
    signal hourTapped(start: MerkuroComponents.KDateTime)
    signal newEventRequested(start: MerkuroComponents.KDateTime)

    function hourAt(y: real): int {
        return Math.max(0, Math.min(23, Math.floor(y / (hourHeight + gridLineWidth))));
    }

    function slotAt(y: real): int {
        const yInHour = y - hourAt(y) * (hourHeight + gridLineWidth);
        return Math.max(0, Math.min(slotsPerHour - 1, Math.floor(yInHour / slotHeight)));
    }

    function slotRect(y: real): rect {
        return Qt.rect(0, hourAt(y) * (hourHeight + gridLineWidth) + slotAt(y) * slotHeight, width, slotHeight);
    }

    function dateTimeAt(hour: int, minute: int): MerkuroComponents.KDateTime {
        const dateTime = root.date.addSecs(0);
        dateTime.hour = hour;
        dateTime.minute = minute;
        return dateTime;
    }

    function slotStartAt(y: real): MerkuroComponents.KDateTime {
        return dateTimeAt(hourAt(y), slotAt(y) * slotMinutes);
    }

    Calendar.HourlyGridBackground {
        anchors.fill: parent
        hourHeight: root.hourHeight
        gridLineWidth: root.gridLineWidth
        color: root.color
    }

    DropArea {
        id: dropArea

        anchors.fill: parent

        onDropped: function(drop: DragEvent): void {
            root.dropped(drop, root.slotStartAt(drop.y), root.slotRect(drop.y));
        }

        Rectangle {
            readonly property rect slot: root.slotRect(dropArea.drag.y)

            x: slot.x
            y: slot.y
            width: slot.width
            height: slot.height
            color: Kirigami.Theme.positiveBackgroundColor
            visible: dropArea.containsDrag
        }
    }

    Calendar.DayTapHandler {
        id: tapHandler

        includeTime: true
        addDate: root.dateTimeAt(root.hourAt(clickY), 0)
        onDeselect: root.deselect()
        onSingleTapped: eventPoint => root.hourTapped(root.dateTimeAt(root.hourAt(eventPoint.position.y), 0))
    }

    Loader {
        active: root.newEventStart.isValid && root.newEventStart.sameDay(root.date)
        y: root.newEventStart.hour * (root.hourHeight + root.gridLineWidth)
        width: root.width
        height: root.hourHeight
        sourceComponent: Calendar.NewEventSlot {
            start: root.newEventStart
            onClicked: root.newEventRequested(start)
        }
    }
}
