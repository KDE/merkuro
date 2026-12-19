// SPDX-FileCopyrightText: 2021 Claudio Cambra <claudio.cambra@gmail.com>
// SPDX-License-Identifier: LGPL-2.1-or-later

import QtQuick
import QtQuick.Controls as QQC2
import org.kde.merkuro.calendar as Calendar
import org.kde.merkuro.components as MerkuroComponents

TapHandler {
    id: dayTapHandler

    signal deselect

    property string defaultType: Calendar.IncidenceWrapper.TypeEvent
    property MerkuroComponents.KDateTime addDate
    property bool includeTime: false
    property double clickX
    property double clickY
    property Component _dayActions: Component {
        QQC2.Menu {
            id: actionsPopup
            y: dayTapHandler.clickY
            x: dayTapHandler.clickX

            onClosed: destroy()

            // TODO: Add journals
            QQC2.MenuItem {
                text: i18n("New Event…")
                icon.name: "resource-calendar-insert"
                onClicked: {
                    Calendar.IncidenceEditorManager.openNewIncidenceEditorDialog(parent.QQC2.ApplicationWindow.window, Calendar.IncidenceWrapper.TypeEvent, dayTapHandler.addDate, 0, dayTapHandler.includeTime);
                }
            }
            QQC2.MenuItem {
                text: i18n("New Task…")
                icon.name: "view-task-add"
                onClicked: {
                    Calendar.IncidenceEditorManager.openNewIncidenceEditorDialog(parent.QQC2.ApplicationWindow.window, Calendar.IncidenceWrapper.TypeTodo, dayTapHandler.addDate, 0, dayTapHandler.includeTime);
                }
            }
        }
    }

    /*
     * The day's actions open on a context menu request for the parent item. Handling the right button
     * here instead would accept the press, so Qt would send no context menu event, and the menus of
     * incidences on this day would never open.
     */
    readonly property Connections _contextMenuConnection: Connections {
        target: dayTapHandler.parent.QQC2.ContextMenu
        function onRequested(position: point): void {
            dayTapHandler.clickX = position.x;
            dayTapHandler.clickY = position.y;
            (dayTapHandler._dayActions.createObject(dayTapHandler, {}) as QQC2.Menu).open();
        }
    }

    acceptedButtons: Qt.LeftButton

    onSingleTapped: deselect()

    onDoubleTapped: function(eventPoint) {
        clickX = eventPoint.position.x;
        clickY = eventPoint.position.y;
        Calendar.IncidenceEditorManager.openNewIncidenceEditorDialog(parent.QQC2.ApplicationWindow.window, defaultType, addDate, 0, includeTime);
    }
}
