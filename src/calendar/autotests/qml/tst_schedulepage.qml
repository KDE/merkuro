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
            return view;
        }

        function test_dateNavigation(): void {
            const view = prepareView();
            tryVerify(() => view.visibleDate.sameDay(date(2040, 1, 17)));
            view.moveToDate(date(2041, 12, 3));
            tryVerify(() => !view.waitingForLoad);
            tryVerify(() => view.visibleDate.sameDay(date(2041, 12, 3)));
        }

        function test_prependPreservesPosition(): void {
            const view = prepareView();
            const list = view.listView;
            const index = list.firstVisibleIndex();
            const key = view.agendaModel.keyAt(index);
            const offset = list.itemAtIndex(index).y - list.contentY;
            view.extendRange(false);
            tryCompare(view, "extending", false);
            tryVerify(() => view.agendaModel.indexForKey(key) > index);
            tryVerify(() => {
                const item = list.itemAtIndex(view.agendaModel.indexForKey(key));
                return !!item && Math.abs(item.y - list.contentY - offset) < 2;
            });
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
            view.listView.flick(0, -600);
            tryVerify(() => source.length > previousLength);
            tryCompare(view, "extending", false);
            view.listView.cancelFlick();
        }

    }
}
