// SPDX-FileCopyrightText: 2021 Claudio Cambra <claudio.cambra@gmail.com>
// SPDX-License-Identifier: LGPL-2.1-or-later

import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami
import org.kde.merkuro.calendar as Calendar
import org.kde.merkuro.components as MerkuroComponents

QQC2.ComboBox {
    id: root

    signal newTimeChosen(int hours, int minutes)

    property string display
    property MerkuroComponents.KDateTime dateTime
    property alias timePicker: popupTimePicker

    editable: true
    editText: activeFocus && !popupTimePicker.visible ? editText : display

    inputMethodHints: Qt.ImhTime

    onEditTextChanged: {
        if (activeFocus && !popupTimePicker.visible) {
            if (editText.length === 4 && editText[1] === ":") {
                editText = "0" + editText;
            }
            const timeFromText = MerkuroComponents.KDateTimeFactory.fromLocaleTimeString(editText, Locale.NarrowFormat);
            if (timeFromText.isValid) {
                newTimeChosen(timeFromText.hour, timeFromText.minute);
            }
        }
    }

    popup: QQC2.Popup {
        id: timePopup
        width: Kirigami.Units.gridUnit * 10
        height: Kirigami.Units.gridUnit * 14
        x: parent.width - width
        y: parent.y + parent.height
        z: 1000
        padding: 0
        onAboutToShow: popupTimePicker.timeChangeHandler()

        TimePicker {
            id: popupTimePicker

            // Suppress edit signals while syncing the picker.
            property bool syncing: false

            Component.onCompleted: {
                minuteMultiples = 5;
                timeChangeHandler();
            }

            function timeChangeHandler() {
                syncing = true;
                popupTimePicker.hours = root.dateTime.hour;
                popupTimePicker.minutes = root.dateTime.minute;
                Qt.callLater(() => {
                    syncing = false;
                });
            }

            Connections {
                target: root

                function onDateTimeChanged() {
                    if (!timePopup.visible) {
                        popupTimePicker.timeChangeHandler();
                    }
                }

            }

            function valuesChangedHandler() {
                if (timePopup.visible && !syncing) {
                    root.newTimeChosen(hours, minutes);
                }
            }

            onHoursChanged: valuesChangedHandler()
            onMinutesChanged: valuesChangedHandler()
        }
    }
}
