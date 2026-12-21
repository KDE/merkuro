// SPDX-FileCopyrightText: 2026 Carl Schwan <carlschwan@kde.org>
// SPDX-License-Identifier: LGPL-2.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import QtTest
import org.kde.merkuro.calendar as Calendar
import org.kde.merkuro.components as MerkuroComponents

Item {
    id: root
    width: 500
    height: 700

    Component {
        id: scheduleComponent
        Calendar.SchedulePage {
            createEventAction: QQC2.Action {}
            titleDelegate: Item {}
            width: root.width
            height: root.height
            openOccurrence: null
            dragDropEnabled: false
        }
    }

    TestCase {
        name: "SchedulePageTest"
        when: windowShown

        function initTestCase(): void {
            editorTestHelper.setAgendaCollectionFiltering(Calendar.CalendarManager, false);
        }

        function cleanupTestCase(): void {
            editorTestHelper.setAgendaCollectionFiltering(Calendar.CalendarManager, true);
        }

        function date(year: int, month: int, day: int): MerkuroComponents.KDateTime {
            return MerkuroComponents.KDateTimeFactory.fromDateTime(new Date(year, month - 1, day));
        }

        function prepareView(): Calendar.SchedulePage {
            const view = createTemporaryObject(scheduleComponent, root);
            verify(!!view, "Component exists");
            view.moveToDate(date(2040, 1, 17));
            tryVerify(() => !view.waitingForLoad);
            tryCompare(view, "extending", false);
            tryVerify(() => view.listView.count > 0);
            tryVerify(() => view.visibleDate.sameDay(date(2040, 1, 17)));
            return view;
        }

        function test_dateNavigation(): void {
            const view = prepareView();
            view.moveToDate(date(2041, 12, 3));
            tryVerify(() => !view.waitingForLoad);
            tryVerify(() => view.visibleDate.sameDay(date(2041, 12, 3)));
        }

        function test_prependPreservesPosition_data(): list<var> {
            return [
                {tag: "empty days hidden", hideEmptyDays: true},
                {tag: "empty days shown", hideEmptyDays: false},
            ];
        }

        function test_prependPreservesPosition(data: var): void {
            const view = prepareView();
            view.agendaModel.hideEmptyDays = data.hideEmptyDays;
            tryCompare(view, "restoringPosition", false);
            const list = view.listView;
            const index = list.firstVisibleIndex();
            const key = view.agendaModel.keyAt(index);
            const offset = list.itemAtIndex(index).y - list.contentY;
            const count = list.count;
            view.extendRange(false);
            // No row goes away while the earlier month loads
            verify(list.count >= count);
            tryCompare(view, "extending", false);
            tryVerify(() => view.agendaModel.indexForKey(key) > index);
            tryVerify(() => {
                const item = list.itemAtIndex(view.agendaModel.indexForKey(key));
                return !!item && Math.abs(item.y - list.contentY - offset) < 2;
            });
        }

        function test_navigationWinsOverQueuedRestore(): void {
            const view = prepareView();
            // A rebuild queues a restore of the current position
            view.agendaModel.hideEmptyDays = !view.agendaModel.hideEmptyDays;
            view.moveToDate(date(2040, 2, 20));
            let queueDone = false;
            Qt.callLater(() => queueDone = true);
            tryVerify(() => queueDone);
            verify(view.visibleDate.sameDay(date(2040, 2, 20)));
        }

        function test_navigationIntoMonthThatIsLoading(): void {
            const view = prepareView();
            view.extendRange(false);
            view.moveToDate(date(2039, 11, 10));
            tryCompare(view, "extending", false);
            tryVerify(() => view.visibleDate.sameDay(date(2039, 11, 10)));
        }

        function test_todayNavigation(): void {
            const view = prepareView();
            view.moveToDate(Calendar.DateTimeState.currentDate);
            tryVerify(() => !view.waitingForLoad);
            tryVerify(() => view.visibleDate.sameDay(Calendar.DateTimeState.currentDate));
        }

        function test_automaticRangeLoading(): void {
            const view = prepareView();
            const source = view.agendaModel.sourceModel;
            const previousStart = source.start.dateTime.getTime();
            view.moveToDate(source.start.addDays(1));
            view.listView.flick(0, 600);
            tryVerify(() => source.start.dateTime.getTime() < previousStart);
            tryCompare(view, "extending", false);
            view.listView.cancelFlick();

            const previousLength = source.length;
            const lastDate = view.agendaModel.dateAt(view.listView.count - 1);
            view.moveToDate(lastDate);
            // At the very end a flick cannot move the view
            view.listView.contentY -= view.listView.height / 2;
            view.listView.flick(0, -600);
            tryVerify(() => source.length > previousLength);
            tryCompare(view, "extending", false);
            view.listView.cancelFlick();
        }

    }
}
