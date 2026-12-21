// SPDX-FileCopyrightText: none
// SPDX-License-Identifier: LGPL-2.1-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtTest
import org.kde.kirigami as Kirigami
import org.kde.merkuro.calendar as Calendar
import org.kde.merkuro.components as MerkuroComponents

TestCase {
    id: testCase

    name: "IncidenceEditorManagerTest"
    when: windowShown

    property Kirigami.ApplicationWindow calendarWindow
    property Calendar.IncidenceEditorPage editor

    function initTestCase(): void {
        const comp = Qt.createComponent("org.kde.kirigami", "ApplicationWindow");
        compare(comp.status, Component.Ready, comp.errorString());
        calendarWindow = comp.createObject(null, {width: 800, height: 600, visible: false});
        verify(!!calendarWindow, "Object exists");
    }

    function cleanup(): void {
        if (editor) {
            editor.cancel();
            editor = null;
        }
    }

    function cleanupTestCase(): void {
        calendarWindow.destroy();
        // destroy() is deferred: the engine must not go away with the editors' menus still alive
        tryVerify(() => calendarWindow === null);
    }

    function test_prefill_data(): list<var> {
        return [
            {tag: "event", type: Calendar.IncidenceWrapper.TypeEvent},
            {tag: "todo", type: Calendar.IncidenceWrapper.TypeTodo},
        ];
    }

    function test_prefill(data: var): void {
        const summary = qsTr("Review mockups");
        const description = qsTr("Please review the mockups.\nSend feedback by Friday.");
        editor = Calendar.IncidenceEditorManager.openNewIncidenceEditor(calendarWindow, data.type,
            MerkuroComponents.KDateTimeFactory.invalid(), 0, false, summary, description);
        verify(!!editor, "Object exists");
        tryVerify(() => !!editor.incidenceWrapper);
        compare(editor.incidenceWrapper.incidenceType, data.type);
        compare(editor.incidenceWrapper.summary, summary);
        compare(editor.incidenceWrapper.description, description);
        compare(editor.editMode, false);
    }
}
