// SPDX-FileCopyrightText: 2026 Carl Schwan <carlschwan@kde.org>
// SPDX-License-Identifier: LGPL-2.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtTest
import org.kde.merkuro.calendar as Calendar
import org.kde.merkuro.components as MerkuroComponents

Item {
    id: root
    width: 700
    height: 600

    Component {
        id: pagerComponent
        Calendar.DatePager {
            width: root.width
            height: root.height
            interactive: true
            scale: Calendar.InfiniteMerkuroCalendarViewModel.MonthScale
            pageComponent: Item {}
        }
    }

    Component {
        id: hourlyComponent
        Calendar.SwipeableInternalHourlyView {
            width: root.width
            height: root.height
            dragOverlay: root
            daysToShow: 7
            interactive: true
            openOccurrence: null
            dragDropEnabled: false
        }
    }

    property list<int> createdMonths

    Component {
        id: recordingPagerComponent
        Calendar.DatePager {
            width: root.width
            height: root.height
            scale: Calendar.InfiniteMerkuroCalendarViewModel.MonthScale
            pageComponent: Item {
                Component.onCompleted: root.createdMonths.push((parent as Calendar.DatePagerLoader).firstDayOfMonth.month)
            }
        }
    }

    TestCase {
        name: "DatePagerTest"
        when: windowShown
        property MerkuroComponents.KDateTime savedDate

        function init(): void {
            savedDate = Calendar.DateTimeState.selectedDate;
        }

        function cleanup(): void {
            Calendar.DateTimeState.setSelectedDate(savedDate);
        }

        function date(year: int, month: int, day: int): MerkuroComponents.KDateTime {
            return MerkuroComponents.KDateTimeFactory.fromDateTime(new Date(year, month - 1, day));
        }

        function test_swipeUpdatesSelectedDate(): void {
            Calendar.DateTimeState.setSelectedDate(date(2040, 1, 17));
            const pager = createTemporaryObject(pagerComponent, root);
            verify(!!pager);
            tryVerify(() => !!pager.currentItem && pager.currentItem.status === Loader.Ready);
            mouseDrag(pager, pager.width * 0.8, pager.height / 2, -pager.width * 0.7, 0, Qt.LeftButton);
            tryVerify(() => Calendar.DateTimeState.selectedDate.sameDay(date(2040, 2, 1)));
            tryCompare(pager, "moving", false);
            pager.forceActiveFocus();
            keyClick(Qt.Key_Right);
            tryVerify(() => Calendar.DateTimeState.selectedDate.sameDay(date(2040, 3, 1)));
            Calendar.DateTimeState.setSelectedDate(date(1900, 12, 3));
            tryVerify(() => pager.currentItem.firstDayOfMonth.sameDay(date(1900, 12, 1)));
            verify(pager.count <= pager.model.datesToAdd);
        }

        function test_selectedPageIsCreatedFirst(): void {
            root.createdMonths = [];
            Calendar.DateTimeState.setSelectedDate(date(2040, 1, 17));
            const pager = createTemporaryObject(recordingPagerComponent, root) as Calendar.DatePager;
            verify(!!pager);
            compare(root.createdMonths, [1], "Only the page of the selected date is created immediately");
        }

        function test_nextAndPreviousPage(): void {
            Calendar.DateTimeState.setSelectedDate(date(2040, 1, 17));
            const pager = createTemporaryObject(pagerComponent, root) as Calendar.DatePager;
            verify(!!pager);
            tryVerify(() => !!pager.currentItem && pager.currentItem.status === Loader.Ready);

            pager.nextPage();
            tryVerify(() => Calendar.DateTimeState.selectedDate.sameDay(date(2040, 2, 1)));
            pager.previousPage();
            tryVerify(() => Calendar.DateTimeState.selectedDate.sameDay(date(2040, 1, 1)));
            pager.previousPage();
            tryVerify(() => Calendar.DateTimeState.selectedDate.sameDay(date(2039, 12, 1)));
            tryVerify(() => pager.currentItem.firstDayOfMonth.sameDay(date(2039, 12, 1)));
        }

        function test_hourlyTimeSurvivesNavigation_data(): var {
            return [1, 3, 5, 7].map(days => ({tag: String(days), days: days}));
        }

        function test_hourlyTimeSurvivesNavigation(data: var): void {
            const pager = createTemporaryObject(hourlyComponent, root, {daysToShow: data.days});
            verify(!!pager);
            tryVerify(() => !!pager.currentItem && pager.currentItem.status === Loader.Ready);
            // Allow the newly loaded page to finish its initial layout and restoration.
            waitForRendering(pager);
            pager.currentItem.item.hourScrollView.scrollToMinute(9 * 60 + 15);
            Calendar.DateTimeState.setSelectedDate(date(2040, 5, 3));
            tryVerify(() => !!pager.currentItem && pager.currentItem.status === Loader.Ready);
            tryVerify(() => Math.abs(pager.currentItem.item.hourScrollView.firstVisibleMinute - 555) < 1);
            const nextDate = pager.currentItem.startDate.addDays(data.days === 5 ? 7 : data.days);
            mouseDrag(pager, pager.width * 0.8, pager.height / 2, -pager.width * 0.7, 0, Qt.LeftButton);
            tryVerify(() => Calendar.DateTimeState.selectedDate.sameDay(nextDate));
            tryCompare(pager, "moving", false);
            tryVerify(() => Math.abs(pager.currentItem.item.hourScrollView.firstVisibleMinute - 555) < 1);
            Calendar.DateTimeState.setSelectedDate(date(1900, 2, 9));
            tryVerify(() => !!pager.currentItem && pager.currentItem.status === Loader.Ready);
            tryVerify(() => Math.abs(pager.currentItem.item.hourScrollView.firstVisibleMinute - 555) < 1);
        }
    }
}
