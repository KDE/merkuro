// SPDX-FileCopyrightText: 2022 Claudio Cambra <claudio.cambra@gmail.com>
// SPDX-License-Identifier: GPL-2.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtQml
import QtQuick.Layouts
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami

import org.kde.merkuro.calendar as Calendar
import org.kde.merkuro.components as MerkuroComponents

Kirigami.AbstractCard {
    id: incidenceCard

    required property var modelData
    required property Calendar.SchedulePage schedulePage
    required property MerkuroComponents.KDateTime periodStartDate

    property real paddingSize: Kirigami.Settings.isMobile ?
        Kirigami.Units.largeSpacing : Kirigami.Units.smallSpacing
    readonly property bool isDark: schedulePage ? schedulePage.isDark : Calendar.CalendarUiUtils.darkMode
    property bool isOpenOccurrence: incidenceCard.schedulePage && incidenceCard.schedulePage.openOccurrence ?
        incidenceCard.schedulePage.openOccurrence.incidenceId === modelData.incidenceId : false
    readonly property bool multiday: modelData.dayCount > 1
    property int incidenceDays: modelData.dayCount
    property int dayOfMultidayIncidence: modelData.dayNumber

    property alias mouseArea: incidenceMouseArea
    property var incidencePtr: modelData.incidencePtr
    property MerkuroComponents.KDateTime occurrenceDate: modelData.startTime
    property MerkuroComponents.KDateTime occurrenceEndDate: modelData.endTime
    function resetDragState(): void {
        caught = false;
        repositionAnimationEnabled = false;
        opacity = 1;
    }

    property bool repositionAnimationEnabled: false
    property bool caught: false
    property real caughtX: 0
    property real caughtY: 0

    Drag.active: mouseArea.drag.active
    Drag.hotSpot.x: mouseArea.mouseX
    Drag.hotSpot.y: mouseArea.mouseY

    topPadding: paddingSize
    bottomPadding: paddingSize
    leftPadding: Kirigami.Units.largeSpacing + incidenceBackground.contentInset

    showClickFeedback: true
    background: Calendar.IncidenceDelegateBackground {
        id: incidenceBackground
        incidenceColor: incidenceCard.modelData.color
        incidenceEnd: incidenceCard.modelData.endTime
        isOpenOccurrence: incidenceCard.isOpenOccurrence
        isDark: incidenceCard.isDark
        calendarColors: incidenceCard.modelData.calendarColors
    }

    Behavior on opacity { NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic } }

    // Drag reposition animations -- when the incidence goes to the section of the view
    Behavior on x {
        enabled: incidenceCard.repositionAnimationEnabled
        NumberAnimation {
            duration: Kirigami.Units.shortDuration
            easing.type: Easing.OutCubic
        }
    }

    Behavior on y {
        enabled: incidenceCard.repositionAnimationEnabled
        NumberAnimation {
            duration: Kirigami.Units.shortDuration
            easing.type: Easing.OutCubic
        }
    }

    states: [
        State {
            when: incidenceCard.mouseArea.drag.active
            ParentChange { target: incidenceCard; parent: incidenceCard.schedulePage.dragOverlay }
            PropertyChanges { target: incidenceCard; isOpenOccurrence: true }
        },
        State {
            when: incidenceCard.caught
            ParentChange { target: incidenceCard; parent: incidenceCard.schedulePage.dragOverlay }
            PropertyChanges {
                target: incidenceCard
                repositionAnimationEnabled: true
                x: caughtX
                y: caughtY
                opacity: 0
            }
        }
    ]

    contentItem: RowLayout {
        id: cardContents

        property color textColor: Calendar.ColorUtils.incidenceLabelColor(incidenceCard.modelData.color, Calendar.CalendarUiUtils.viewColor, incidenceCard.modelData.endTime, Calendar.Config.pastEventsTransparencyLevel)

        Kirigami.Icon {
            Layout.fillHeight: true
            source: incidenceCard.modelData.incidenceTypeIcon
            isMask: true
            Layout.preferredHeight: Kirigami.Units.iconSizes.small
            Layout.preferredWidth: Kirigami.Units.iconSizes.small
            Layout.maximumWidth: Kirigami.Units.iconSizes.small
            Layout.maximumHeight: Kirigami.Units.iconSizes.small
            Layout.alignment: Qt.AlignTop
            // TODO: This is quite arbitrary and may need some tweaking!
            Layout.topMargin: Kirigami.Units.smallSpacing / 2


            color: incidenceCard.isOpenOccurrence ?
                (Calendar.ColorUtils.isDarkColor(incidenceCard.modelData.color) ? "white" : "black") :
                cardContents.textColor
            Behavior on color { ColorAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic } }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: false
            Layout.alignment: Qt.AlignTop

            QQC2.Label {
                Layout.fillWidth: true

                color: incidenceCard.isOpenOccurrence ?
                    (Calendar.ColorUtils.isDarkColor(incidenceCard.modelData.color) ? "white" : "black") :
                    cardContents.textColor
                Behavior on color { ColorAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic } }
                text: {
                    if(incidenceCard.multiday) {
                        return i18nc("%1 is the name of the event", "%1 (Day %2 of %3)", incidenceCard.modelData.text, incidenceCard.dayOfMultidayIncidence, incidenceCard.incidenceDays);
                    } else {
                        return modelData.text;
                    }
                }
                elide: Text.ElideRight
                textFormat: Text.PlainText
                font.weight: Font.Medium
                font.strikeout: incidenceCard.modelData.todoCompleted
            }

            QQC2.Label {
                Layout.fillWidth: true

                color: incidenceCard.isOpenOccurrence ? (Calendar.ColorUtils.isDarkColor(incidenceCard.modelData.color) ? "white" : "black") :
                    cardContents.textColor
                Behavior on color { ColorAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic } }
                text: {
                    if (incidenceCard.modelData.allDay) {
                        i18n("Runs all day")
                    } else if (modelData.startTime.sameDay(modelData.endTime) && modelData.startTime.sameTime(modelData.endTime)) {
                        modelData.startTime.toLocaleTimeString(Locale.ShortFormat);
                    } else if (!incidenceCard.multiday) {
                        i18nc("Displays times between incidence start and end", "%1 - %2",
                              modelData.startTime.toLocaleTimeString(Locale.ShortFormat), modelData.endTime.toLocaleTimeString(Locale.ShortFormat));
                    } else if (incidenceCard.dayOfMultidayIncidence === 1) {
                        i18n("Starts at %1", modelData.startTime.toLocaleTimeString(Locale.ShortFormat));
                    } else if (incidenceCard.dayOfMultidayIncidence === incidenceCard.incidenceDays) {
                        i18n("Ends at %1", modelData.endTime.toLocaleTimeString(Locale.ShortFormat));
                    } else {
                        i18nc("Label for incidence in between multiday start/finish", "Runs All Day")
                    }
                }
                visible: !incidenceCard.modelData.allDay && !incidenceCard.modelData.todoCompleted
            }

            QQC2.Label {
                Layout.fillWidth: true

                color: incidenceCard.isOpenOccurrence ? (Calendar.ColorUtils.isDarkColor(incidenceCard.modelData.color) ? "white" : "black") :
                    cardContents.textColor
                Behavior on color { ColorAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic } }
                text: i18nc("Location indicator for incidence. %1 is the location", "<b>Location</b>: %1", incidenceCard.modelData.location)
                textFormat: Text.StyledText
                visible: incidenceCard.modelData.location && !incidenceCard.modelData.todoCompleted
                elide: Text.ElideRight
            }

            QQC2.Label {
                Layout.fillWidth: true
                color: incidenceCard.isOpenOccurrence
                    ? (Calendar.ColorUtils.isDarkColor(incidenceCard.modelData.color) ? "white" : "black")
                    : cardContents.textColor
                text: incidenceCard.modelData.description
                wrapMode: Text.WordWrap
                elide: Text.ElideRight
                maximumLineCount: 3
                visible: text.length > 0 && !incidenceCard.modelData.todoCompleted
            }

        }

        RowLayout {
            id: additionalIcons

            Layout.alignment: Qt.AlignTop

            visible: incidenceCard.modelData.hasReminders || modelData.recurs

            Kirigami.Icon {
                id: recurringIcon
                Layout.preferredHeight: Kirigami.Units.iconSizes.small
                Layout.preferredWidth: Kirigami.Units.iconSizes.small
                Layout.maximumWidth: Kirigami.Units.iconSizes.small
                Layout.maximumHeight: Kirigami.Units.iconSizes.small
                source: "appointment-recurring"
                isMask: true
                color: incidenceCard.isOpenOccurrence ? (Calendar.ColorUtils.isDarkColor(incidenceCard.modelData.color) ? "white" : "black") :
                    cardContents.textColor
                Behavior on color { ColorAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic } }
                visible: incidenceCard.modelData.recurs
            }
            Kirigami.Icon {
                id: reminderIcon
                Layout.preferredHeight: Kirigami.Units.iconSizes.small
                Layout.preferredWidth: Kirigami.Units.iconSizes.small
                Layout.maximumWidth: Kirigami.Units.iconSizes.small
                Layout.maximumHeight: Kirigami.Units.iconSizes.small
                Layout.fillHeight: true
                source: "appointment-reminder"
                isMask: true
                color: incidenceCard.isOpenOccurrence ? (Calendar.ColorUtils.isDarkColor(incidenceCard.modelData.color) ? "white" : "black") :
                    cardContents.textColor
                Behavior on color { ColorAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic } }
                visible: incidenceCard.modelData.hasReminders
            }
        }
    }

    Calendar.IncidenceMouseArea {
        id: incidenceMouseArea

        preventStealing: !Kirigami.Settings.tabletMode && !Kirigami.Settings.isMobile
        incidenceData: incidenceCard.modelData
        collectionId: incidenceCard.modelData.collectionId

        drag.target: !Kirigami.Settings.isMobile && !incidenceCard.modelData.isReadOnly && incidenceCard.schedulePage && incidenceCard.schedulePage.dragDropEnabled ? incidenceCard : undefined
        onReleased: incidenceCard.Drag.drop()

        onViewClicked: incidenceCard.schedulePage.viewIncidence(incidenceCard.modelData, incidenceCard)
        onDeleteClicked: function(incidencePtr: var, deleteDate: MerkuroComponents.KDateTime): void {
            incidenceCard.schedulePage.deleteIncidence(incidencePtr, deleteDate, incidenceCard.modelData);
        }
        onTodoCompletedClicked: incidenceCard.schedulePage.completeTodo(incidenceCard.incidencePtr)
    }
}
