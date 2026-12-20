// SPDX-FileCopyrightText: 2026 Till Adam <till.adam@kdab.com>
// SPDX-License-Identifier: LGPL-2.1-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtTest
import Qt.labs.platform as Labs
import org.kde.merkuro.calendar as Calendar

TestCase {
    id: testCase

    name: "GlobalMenuBarTest"
    when: windowShown

    Component {
        id: menuBarComponent

        Calendar.GlobalMenuBar {}
    }

    function findItem(menus: var, actionName: string): Labs.MenuItem {
        for (const menu of menus) {
            for (const item of menu.items) {
                if (item.actionName === actionName) {
                    return item;
                }
                const found = item.subMenu ? findItem([item.subMenu], actionName) : null;
                if (found) {
                    return found;
                }
            }
        }
        return null;
    }

    function test_viewEntriesFollowMode_data(): list<var> {
        return [
            // The event and to-do editors have no view; they use the default.
            {tag: "no view", todoEntries: false, eventEntries: false},
            {tag: "tasks", mode: Calendar.CalendarApplication.Todo, todoEntries: true, eventEntries: false},
            {tag: "month", mode: Calendar.CalendarApplication.Month, todoEntries: false, eventEntries: true},
            {tag: "schedule", mode: Calendar.CalendarApplication.Schedule, todoEntries: false, eventEntries: true},
        ];
    }

    function test_viewEntriesFollowMode(data: var): void {
        const properties = data.mode === undefined ? {} : {mode: data.mode};
        const bar = createTemporaryObject(menuBarComponent, testCase, properties) as Calendar.GlobalMenuBar;
        verify(!!bar);

        const sortByDueDate = findItem(bar.menus, "todoview_sort_by_due_date");
        verify(!!sortByDueDate);
        // The sort entries are enabled and disabled through their submenu.
        compare(sortByDueDate.menu.enabled, data.todoEntries);
        compare(findItem(bar.menus, "todoview_show_completed").enabled, data.todoEntries);

        for (const actionName of ["move_view_backwards", "move_view_forwards", "move_view_to_today", "open_date_changer"]) {
            const item = findItem(bar.menus, actionName);
            verify(!!item, actionName);
            compare(item.enabled, data.eventEntries, actionName);
        }
    }
}
