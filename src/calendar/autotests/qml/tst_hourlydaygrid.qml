// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import QtTest
import org.kde.merkuro.calendar as Calendar
import org.kde.merkuro.components as MerkuroComponents

Rectangle {
    id: root
    color: "black"

    readonly property real hourHeight: 40
    readonly property real gridLineWidth: 1
    readonly property real dayHeight: 24 * hourHeight + 23 * gridLineWidth

    width: 200
    height: dayHeight

    Component {
        id: gridComponent

        Calendar.HourlyDayGrid {
            width: 100
            height: root.dayHeight
            date: MerkuroComponents.KDateTimeFactory.fromDateTime(new Date(2026, 10, 30))
            hourHeight: root.hourHeight
            gridLineWidth: root.gridLineWidth
        }
    }

    Component {
        id: draggerComponent

        Item {
            width: 10
            height: 10
            Drag.hotSpot.x: 0
            Drag.hotSpot.y: 0
        }
    }

    Component {
        id: spyComponent

        SignalSpy {}
    }

    TestCase {
        name: "HourlyDayGridTest"
        when: windowShown

        function createGrid(): Calendar.HourlyDayGrid {
            const grid = createTemporaryObject(gridComponent, root) as Calendar.HourlyDayGrid;
            verify(!!grid);
            return grid;
        }

        function test_slotMapping_data(): var {
            // An hour row is 40px followed by a 1px grid line, and has 4 slots of 10px.
            return [
                {tag: "top", y: 0, hour: 0, slot: 0, minute: 0, slotY: 0},
                {tag: "end of first slot", y: 9.9, hour: 0, slot: 0, minute: 0, slotY: 0},
                {tag: "second slot", y: 10, hour: 0, slot: 1, minute: 15, slotY: 10},
                {tag: "last slot", y: 39.9, hour: 0, slot: 3, minute: 45, slotY: 30},
                {tag: "grid line", y: 40.5, hour: 0, slot: 3, minute: 45, slotY: 30},
                {tag: "second hour", y: 41, hour: 1, slot: 0, minute: 0, slotY: 41},
                {tag: "half past one", y: 66, hour: 1, slot: 2, minute: 30, slotY: 61},
                {tag: "last slot of day", y: 23 * 41 + 35, hour: 23, slot: 3, minute: 45, slotY: 23 * 41 + 30},
                {tag: "below the day", y: 5000, hour: 23, slot: 3, minute: 45, slotY: 23 * 41 + 30},
                {tag: "above the day", y: -5, hour: 0, slot: 0, minute: 0, slotY: 0},
            ];
        }

        function test_slotMapping(data: var): void {
            const grid = createGrid();
            compare(grid.hourAt(data.y), data.hour);
            compare(grid.slotAt(data.y), data.slot);

            const slotStart = grid.slotStartAt(data.y);
            verify(slotStart.sameDay(grid.date));
            compare(slotStart.hour, data.hour);
            compare(slotStart.minute, data.minute);
            compare(slotStart.second, 0);

            const rect = grid.slotRect(data.y);
            compare(rect.x, 0);
            compare(rect.y, data.slotY);
            compare(rect.width, grid.width);
            compare(rect.height, 10);
        }

        function test_slotStartDoesNotModifyDate(): void {
            const grid = createGrid();
            grid.slotStartAt(5 * 41 + 25);
            compare(grid.date.hour, 0);
            compare(grid.date.minute, 0);
        }

        function test_hourRows(): void {
            const grid = createGrid();
            grid.color = "red";
            verify(waitForRendering(grid));
            const image = grabImage(root);
            for (let hour = 0; hour < 24; ++hour) {
                const y = hour * 41;
                compare(image.pixel(0, y), grid.color);
                compare(image.pixel(99, y + 39), grid.color);
                if (hour < 23) {
                    compare(image.pixel(50, y + 40), root.color);
                }
            }

            grid.hourHeight = 20;
            grid.gridLineWidth = 2;
            grid.color = "blue";
            verify(waitForRendering(grid));
            const resized = grabImage(root);
            compare(resized.pixel(50, 19), grid.color);
            compare(resized.pixel(50, 21), root.color);
            compare(resized.pixel(50, 22), grid.color);
        }

        function test_tapDeselects(): void {
            const grid = createGrid();
            const deselectSpy = createTemporaryObject(spyComponent, root, {target: grid, signalName: "deselect"}) as SignalSpy;

            mouseClick(grid, 50, 5 * 41 + 25);

            compare(deselectSpy.count, 1);
        }

        function test_newEvent(): void {
            const grid = createGrid();
            const tappedSpy = createTemporaryObject(spyComponent, root, {target: grid, signalName: "hourTapped"}) as SignalSpy;
            const requestedSpy = createTemporaryObject(spyComponent, root, {target: grid, signalName: "newEventRequested"}) as SignalSpy;

            mouseClick(grid, 50, 5 * 41 + 25);
            compare(tappedSpy.count, 1);
            const start = tappedSpy.signalArguments[0][0];
            verify(start.sameDay(grid.date));
            compare(start.hour, 5);
            compare(start.minute, 0);
            compare(requestedSpy.count, 0);

            grid.newEventStart = start;
            mouseClick(grid, 50, 5 * 41 + 25);
            compare(tappedSpy.count, 1);
            compare(requestedSpy.count, 1);
            compare(requestedSpy.signalArguments[0][0].hour, 5);

            // Another day of the view
            grid.newEventStart = start.addDays(1);
            mouseClick(grid, 50, 5 * 41 + 25);
            compare(tappedSpy.count, 2);
            compare(requestedSpy.count, 1);
        }

        function test_contextMenuRequestSetsHour(): void {
            const grid = createGrid();

            // A single tap only deselects. The hour comes from the position of a context menu request or a double tap.
            grid.QQC2.ContextMenu.requested(Qt.point(50, 5 * 41 + 25));

            const addDate = grid.tapHandler.addDate;
            verify(addDate.sameDay(grid.date));
            compare(addDate.hour, 5);
            compare(addDate.minute, 0);
        }

        function test_drop(): void {
            const grid = createGrid();
            const droppedSpy = createTemporaryObject(spyComponent, root, {target: grid, signalName: "dropped"}) as SignalSpy;
            const dragger = createTemporaryObject(draggerComponent, root, {x: 20, y: 2 * 41 + 25}) as Item;
            verify(!!dragger);

            dragger.Drag.active = true;
            tryVerify(() => grid.containsDrag);
            dragger.Drag.drop();

            compare(droppedSpy.count, 1);
            const slotStart = droppedSpy.signalArguments[0][1];
            verify(slotStart.sameDay(grid.date));
            compare(slotStart.hour, 2);
            compare(slotStart.minute, 30);
            const rect = droppedSpy.signalArguments[0][2];
            compare(rect.y, 2 * 41 + 20);
            compare(rect.height, 10);
        }
    }
}
