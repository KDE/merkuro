// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtTest
import org.kde.merkuro.calendar as Calendar

Item {
    id: root
    width: 440
    height: 700

    Component {
        id: todoViewComponent
        Calendar.TodoView {
            width: root.width
            height: root.height
        }
    }

    TestCase {
        name: "TodoViewTest"
        when: windowShown

        function test_load(): void {
            failOnWarning(/TodoTreeView|TodoCheckBox/);
            const view = createTemporaryObject(todoViewComponent, root) as Calendar.TodoView;
            verify(!!view, "Component exists");
        }
    }
}
