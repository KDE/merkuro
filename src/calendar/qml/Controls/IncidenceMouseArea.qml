// SPDX-FileCopyrightText: 2021 Claudio Cambra <claudio.cambra@gmail.com>
// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.components as Components
import org.kde.merkuro.calendar as Calendar
import org.kde.merkuro.components as MerkuroComponents

MouseArea {
    id: mouseArea

    signal viewClicked(var incidenceData)
    signal deleteClicked(var incidencePtr, MerkuroComponents.KDateTime deleteDate)
    signal todoCompletedClicked(var incidencePtr)

    property double clickX
    property double clickY
    property var incidenceData
    property int collectionId
    property var collectionDetails

    /*! Whether a long press lifts the incidence, so that it can be dragged with a finger. */
    property bool liftable: false
    readonly property bool lifted: Calendar.CalendarUiUtils.liftedSource === mouseArea

    function putDown(): void {
        if (lifted) {
            Calendar.CalendarUiUtils.liftedSource = null;
        }
    }

    Connections {
        target: mouseArea.drag
        function onActiveChanged(): void {
            if (mouseArea.drag.active) {
                Calendar.CalendarUiUtils.dragSource = mouseArea;
            } else if (Calendar.CalendarUiUtils.dragSource === mouseArea) {
                Calendar.CalendarUiUtils.dragSource = null;
            }
        }
    }

    anchors.fill: parent
    hoverEnabled: true
    acceptedButtons: Qt.LeftButton
    cursorShape: Qt.PointingHandCursor

    onClicked: mouse => {
        if (mouse.button === Qt.LeftButton) {
            collectionDetails = Calendar.CalendarManager.getCollectionDetails(mouseArea.collectionId)
            viewClicked(incidenceData);
        }
    }
    QQC2.ContextMenu.onRequested: incidenceActions.createObject(mouseArea, {}).popup();
    onPressAndHold: if(Kirigami.Settings.isMobile) {
        clickX = mouseX;
        clickY = mouseY;
        if (liftable) {
            Calendar.CalendarUiUtils.liftedSource = mouseArea;
        } else {
            incidenceActions.createObject(mouseArea, {}).popup();
        }
    }
    onReleased: if (lifted) {
        if (!drag.active) {
            incidenceActions.createObject(mouseArea, {}).popup();
        }
        // The drag has to end first
        Qt.callLater(putDown);
    }
    onCanceled: putDown()
    onDoubleClicked: {
        collectionDetails = Calendar.CalendarManager.getCollectionDetails(mouseArea.collectionId)
        Calendar.IncidenceEditorManager.openEditorDialog(QQC2.ApplicationWindow.window as Kirigami.ApplicationWindow, incidenceData.incidencePtr)
    }

    Component {
        id: incidenceActions
        Components.ConvergentContextMenu {
            id: actionsPopup

            Component.onCompleted: if(mouseArea.collectionId && !mouseArea.collectionDetails) {
                mouseArea.collectionDetails = Calendar.CalendarManager.getCollectionDetails(mouseArea.collectionId)
            }

            QQC2.Action {
                icon.name: "dialog-icon-preview"
                text: i18n("View")
                onTriggered: viewClicked(incidenceData);
            }

            QQC2.Action {
                icon.name: "edit-entry"
                text: i18n("Edit")
                enabled: !mouseArea.collectionDetails["readOnly"]
                onTriggered: () => {
                    Calendar.IncidenceEditorManager.openEditorDialog(QQC2.ApplicationWindow.window as Kirigami.ApplicationWindow, incidenceData.incidencePtr)
                }
            }

            QQC2.Action {
                icon.name: "edit-delete"
                text:i18n("Delete")
                enabled: !mouseArea.collectionDetails["readOnly"]
                onTriggered: deleteClicked(incidenceData.incidencePtr, incidenceData.startTime)
            }

            Kirigami.Action {
                separator: true
                visible: incidenceData.incidenceType === Calendar.IncidenceWrapper.TypeTodo
            }

            Kirigami.Action {
                icon.name: "task-complete"
                text: incidenceData.todoCompleted ? i18n("Mark Task as Incomplete") : i18n("Mark Task as Complete")
                enabled: !mouseArea.collectionDetails["readOnly"]
                onTriggered: todoCompletedClicked(incidenceData.incidencePtr)
                visible: incidenceData.incidenceType === Calendar.IncidenceWrapper.TypeTodo
            }

            Kirigami.Action {
                icon.name: "list-add"
                text: i18n("Add Sub-Task")
                enabled: !mouseArea.collectionDetails["readOnly"]
                onTriggered: {
                    const parentWrapper = Calendar.CalendarManager.createIncidenceWrapper()
                    parentWrapper.incidenceItem = Calendar.CalendarManager.incidenceItem(mouseArea.incidenceData.incidencePtr);

                    Calendar.IncidenceEditorManager.openNewTodoEditorDialog(QQC2.ApplicationWindow.window as Kirigami.ApplicationWindow, parentWrapper)
                }
                visible: incidenceData.incidenceType === Calendar.IncidenceWrapper.TypeTodo
            }

            Kirigami.Action {
                id: setPriorityMenu
                text: i18n("Set priority…")
                visible: incidenceData.incidenceType === Calendar.IncidenceWrapper.TypeTodo

                function setPriority(level) {
                    const wrapper = Calendar.CalendarManager.createIncidenceWrapper()
                    wrapper.incidenceItem = Calendar.CalendarManager.incidenceItem(mouseArea.incidenceData.incidencePtr);
                    wrapper.priority = level;
                    Calendar.CalendarManager.editIncidence(wrapper);
                }

                QQC2.Action {
                    icon.name: "emblem-important-symbolic"
                    text: i18n("None")
                    onTriggered: setPriorityMenu.setPriority(0)
                }

                QQC2.Action {
                    icon.name: "emblem-important-symbolic"
                    text: i18n("1 (highest priority)")
                    onTriggered: setPriorityMenu.setPriority(1)
                }

                QQC2.Action {
                    icon.name: "emblem-important-symbolic"
                    text: i18n("2 (mid-high priority)")
                    onTriggered: setPriorityMenu.setPriority(2)
                }

                QQC2.Action {
                    icon.name: "emblem-important-symbolic"
                    text: i18n("3 (mid-high priority)")
                    onTriggered: setPriorityMenu.setPriority(3)
                }

                QQC2.Action {
                    icon.name: "emblem-important-symbolic"
                    text: i18n("4 (mid-high priority)")
                    onTriggered: setPriorityMenu.setPriority(4)
                }

                QQC2.Action {
                    icon.name: "emblem-important-symbolic"
                    text: i18n("5 (medium priority)")
                    onTriggered: setPriorityMenu.setPriority(5)
                }

                QQC2.Action {
                    icon.name: "emblem-important-symbolic"
                    text: i18n("6 (mid-low priority)")
                    onTriggered: setPriorityMenu.setPriority(6)
                }

                QQC2.Action {
                    icon.name: "emblem-important-symbolic"
                    text: i18n("7 (mid-low priority)")
                    onTriggered: setPriorityMenu.setPriority(7)
                }

                QQC2.Action {
                    icon.name: "emblem-important-symbolic"
                    text: i18n("8 (mid-low priority)")
                    onTriggered: setPriorityMenu.setPriority(8)
                }

                QQC2.Action {
                    icon.name: "emblem-important-symbolic"
                    text: i18n("9 (lowest priority)")
                    onTriggered: setPriorityMenu.setPriority(9)
                }
            }

            Kirigami.Action {
                id: setDueDateMenu
                readonly property MerkuroComponents.KDateTime dateToday: MerkuroComponents.KDateTimeFactory.now()
                text: i18n("Set due date…")
                visible: incidenceData.incidenceType === Calendar.IncidenceWrapper.TypeTodo

                function setDate(date) {
                    const wrapper = Calendar.CalendarManager.createIncidenceWrapper()
                    wrapper.incidenceItem = Calendar.CalendarManager.incidenceItem(mouseArea.incidenceData.incidencePtr);

                    if(date && date.isValid) {
                        wrapper.setIncidenceEndDate(date);
                        wrapper.allDay = true;
                    } else {
                        wrapper.incidenceEnd = MerkuroComponents.KDateTimeFactory.invalid();
                    }

                    Calendar.CalendarManager.editIncidence(wrapper);
                }

                QQC2.Action {
                    icon.name: "edit-none"
                    text: i18n("None")
                    onTriggered: setDueDateMenu.setDate(undefined)
                }

                QQC2.Action {
                    icon.name: "go-jump-today"
                    text: i18n("Today (%1)", setDueDateMenu.dateToday.toLocaleDateString(Locale.NarrowFormat))
                    onTriggered: setDueDateMenu.setDate(setDueDateMenu.dateToday)
                }

                QQC2.Action {
                    readonly property MerkuroComponents.KDateTime dateTomorrow: setDueDateMenu.dateToday.addDays(1)

                    icon.name: "view-calendar-day"
                    text: i18n("Tomorrow (%1)", dateTomorrow.toLocaleDateString(Locale.NarrowFormat))
                    onTriggered: setDueDateMenu.setDate(dateTomorrow);
                }

                QQC2.Action {
                    readonly property MerkuroComponents.KDateTime dateInAWeek: setDueDateMenu.dateToday.addDays(7)
                    icon.name: "view-calendar-week"
                    text: i18n("In a week (%1)", dateInAWeek.toLocaleDateString(Locale.NarrowFormat))
                    onTriggered: setDueDateMenu.setDate(dateInAWeek);
                }

                QQC2.Action {
                    readonly property MerkuroComponents.KDateTime dateInAMonth: setDueDateMenu.dateToday.addMonths(1)

                    icon.name: "view-calendar-month"
                    text: i18n("In a month (%1)", dateInAMonth.toLocaleDateString(Locale.NarrowFormat))
                    onTriggered: setDueDateMenu.setDate(dateInAMonth);
                }
            }
        }
    }
}
