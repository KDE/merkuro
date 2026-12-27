// SPDX-FileCopyrightText: 2021 Claudio Cambra <claudio.cambra@gmail.com>
// SPDX-License-Identifier: LGPL-2.1-or-later

pragma ComponentBehavior: Bound

import QtCore
import QtQuick
import QtQuick.Window
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import QtQuick.Dialogs
import QtLocation
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.delegates as Delegates
import org.kde.kirigamiaddons.components as Components
import org.kde.kirigamiaddons.formcard as FormCard
import org.kde.merkuro.contact
import org.kde.merkuro.calendar as Calendar
import org.kde.merkuro.components as MerkuroComponents
import org.kde.akonadi as Akonadi
import org.kde.kidentitymanagement as KIdentityManagement

FormCard.FormCardPage {
    id: root

    signal cancel

    // Setting the incidenceWrapper here and now causes some *really* weird behaviour.
    // Set it after this component has already been instantiated.
    property Calendar.IncidenceWrapper incidenceWrapper
    property bool editMode: false
    property bool splitTimeZones: false

    onIncidenceWrapperChanged: root.updateSplitTimeZones()
    readonly property bool saving: editorBackend.saving

    onBackRequested: event => {
        if (editorBackend.saving) {
            event.accepted = true;
        }
    }

    function defaultCalendarCollectionId(collectionCombo: Akonadi.FormCollectionComboBox, collectionId: int, lastUsedCollectionId: int): int {
        if (collectionId !== -1) {
            return collectionId;
        }
        if (lastUsedCollectionId !== -1) {
            return lastUsedCollectionId;
        }
        if (collectionCombo.currentIndex < 0 || collectionCombo.currentIndex >= collectionCombo.count) {
            return -1;
        }
        const currentCollectionIndex = collectionCombo.model.index(collectionCombo.currentIndex, 0);
        return collectionCombo.model.data(currentCollectionIndex, Akonadi.EntityTreeModel.CollectionIdRole);
    }

    Calendar.CalendarEditorBackend {
        id: editorBackend
        calendarManager: Calendar.CalendarManager

        onFinished: {
            if (!root.editMode) {
                if (root.incidenceWrapper.incidenceType === Calendar.IncidenceWrapper.TypeTodo) {
                    Calendar.Config.lastUsedTodoCollection = root.incidenceWrapper.collectionId;
                } else {
                    Calendar.Config.lastUsedEventCollection = root.incidenceWrapper.collectionId;
                }
                Calendar.Config.save();
            }
            root.cancel();
        }
    }

    function updateSplitTimeZones(): void {
        if (!root.incidenceWrapper) {
            root.splitTimeZones = false;
            return;
        }
        // Compare QByteArray contents as strings.
        const startZone = String(incidenceWrapper.startTimeZone);
        const endZone = String(incidenceWrapper.endTimeZone);
        splitTimeZones = startZone !== "" && endZone !== "" && startZone !== endZone;
    }

    function applyStartTimeZone(newZone: string): void {
        root.incidenceWrapper.startTimeZone = newZone;
        if (!root.splitTimeZones && root.incidenceWrapper.incidenceEnd.isValid) {
            root.incidenceWrapper.endTimeZone = newZone;
        }
    }

    function wallDate(dateTime: MerkuroComponents.KDateTime): date {
        if (!dateTime.isValid) {
            return dateTime.dateTime;
        }
        const date = new Date(2000, 0, 1, 12);
        date.setFullYear(dateTime.year, dateTime.month - 1, dateTime.day);
        return date;
    }

    function timeZoneDisplayName(zone): string {
        return timeZonesModel.displayNameForZone(zone);
    }

    function openTimeZonePicker(target: string): void {
        timeZonePicker.target = target;
        timeZonePicker.currentZone = String(target === "start" ? root.incidenceWrapper.startTimeZone : root.incidenceWrapper.endTimeZone);
        timeZonePicker.title = target === "start" ? i18n("Timezone") : i18n("End timezone");
        timeZonePicker.open();
    }

    Calendar.TimeZoneListModel {
        id: timeZonesModel
    }

    Calendar.TimeZonePickerDialog {
        id: timeZonePicker
        objectName: "timeZonePicker"

        property string target: "start"

        onPicked: zoneId => {
            if (target === "start") {
                root.applyStartTimeZone(zoneId);
            } else {
                root.incidenceWrapper.endTimeZone = zoneId;
            }
        }
    }

    function save(): void {
        if (!root.validDates || root.tooManyReminders || editorBackend.saving || root.incidenceWrapper.hasExternalChanges) {
            return;
        }
        if (!root.editMode && root.incidenceWrapper.collectionId < 0) {
            root.incidenceWrapper.collectionId = editorLoader.item.calendarCombo.currentValue;
            if (root.incidenceWrapper.collectionId < 0) {
                root.incidenceWrapper.collectionId = editorLoader.item.calendarCombo.defaultCollectionId;
            }
        }
        editorBackend.save(root.incidenceWrapper, root.editMode);
    }

    Components.MessageDialog {
        id: reloadDialog
        objectName: "reloadIncidenceDialog"
        dialogType: Components.MessageDialog.Warning
        title: i18nc("@title:window", "Reload Incidence")
        subtitle: i18n("Reloading will discard your unsaved changes and load the latest version.")
        standardButtons: QQC2.Dialog.Ok | QQC2.Dialog.Cancel
        onAccepted: editorBackend.reload(root.incidenceWrapper)
    }

    readonly property bool tooManyReminders: editorLoader.status === Loader.Ready && editorLoader.item.tooManyReminders

    readonly property bool validDates: {
        if (!incidenceWrapper) {
            return false;
        }
        if (incidenceWrapper.incidenceType === Calendar.IncidenceWrapper.TypeTodo) {
            return editorLoader.status === Loader.Ready && editorLoader.item.validEndDate
        } else {
            return editorLoader.status === Loader.Ready && editorLoader.item.validFormDates && (incidenceWrapper.allDay || root.incidenceWrapper.incidenceStart.msecsTo(root.incidenceWrapper.incidenceEnd) >= 0)
        }
    }

    title: if (incidenceWrapper) {
        editMode ? i18nc("%1 is incidence type", "Edit %1", incidenceWrapper.incidenceTypeStr) :
            i18nc("%1 is incidence type", "Add %1", incidenceWrapper.incidenceTypeStr);
    } else {
        "";
    }

    header: ColumnLayout {
        spacing: 0

        Components.Banner {
            objectName: "externalChangeMessage"
            Layout.fillWidth: true
            visible: root.incidenceWrapper && root.incidenceWrapper.hasExternalChanges
            type: Kirigami.MessageType.Warning
            text: root.incidenceWrapper && root.incidenceWrapper.incidenceDeleted
                ? i18n("This incidence was deleted. Your unsaved changes have been kept.")
                : i18n("This incidence changed outside this editor. Your unsaved changes have been kept. Reload the latest version before saving.")
            actions: Kirigami.Action {
                text: i18nc("@action:button", "Reload")
                icon.name: "view-refresh"
                enabled: !editorBackend.saving && root.incidenceWrapper && !root.incidenceWrapper.incidenceDeleted
                visible: root.incidenceWrapper && !root.incidenceWrapper.incidenceDeleted
                onTriggered: reloadDialog.open()
            }
        }

        Components.Banner {
            objectName: "saveErrorMessage"
            Layout.fillWidth: true
            visible: editorBackend.errorMessage.length > 0
            type: Kirigami.MessageType.Error
            text: editorBackend.errorMessage
        }

        Components.Banner {
            Layout.fillWidth: true
            visible: root.tooManyReminders
            type: Kirigami.MessageType.Error
            text: i18nc("@info", "Google Calendar allows up to five reminders per event. Remove extra reminders before saving.")
        }

        Components.Banner {
            id: invalidDateMessage

            Layout.fillWidth: true
            visible: !root.validDates && root.incidenceWrapper !== null && editorLoader.status === Loader.Ready
            type: Kirigami.MessageType.Error
            // Specify what the problem is to aid user
            text: if (!root.incidenceWrapper || !editorLoader.active) {
                return '';
            } else {
                if (incidenceWrapper.incidenceType === Calendar.IncidenceWrapper.TypeTodo) {
                    return i18n("Invalid dates provided.");
                } else {
                    if (!editorLoader.item.validFormDates) {
                        return i18n("Invalid dates provided.");
                    }
                    return i18n("End date cannot be before start date.");
                }
            }
        }
    }

    footer: ColumnLayout {
        spacing: 0

        Kirigami.Separator {
            Layout.fillWidth: true
        }

        QQC2.DialogButtonBox {
            Layout.fillWidth: true
            enabled: !editorBackend.saving

            standardButtons: QQC2.DialogButtonBox.Cancel

            QQC2.Button {
                objectName: "saveButton"
                icon.name: root.editMode ? "document-save" : "list-add"
                text: root.editMode ? i18n("Save") : i18n("Add")
                enabled: !editorBackend.saving && root.validDates && !root.tooManyReminders && !root.incidenceWrapper.hasExternalChanges && root.incidenceWrapper.summary.trim().length > 0
                QQC2.DialogButtonBox.buttonRole: QQC2.DialogButtonBox.AcceptRole
            }

            onRejected: if (!editorBackend.saving) root.cancel()
            onAccepted: root.save()
        }
    }

    Loader {
        id: editorLoader

        active: root.incidenceWrapper !== null
        enabled: !editorBackend.saving

        Layout.fillWidth: true

        sourceComponent: ColumnLayout {
            id: incidenceForm
            property alias calendarCombo: calendarCombo
            readonly property bool googleEvent: root.incidenceWrapper.incidenceType === Calendar.IncidenceWrapper.TypeEvent
                && calendarCombo.calendarResource.startsWith("akonadi_google_resource_")
            readonly property bool tooManyReminders: googleEvent && remindersRepeater.count > 5

	        spacing: 0

            readonly property bool validStartDate: incidenceForm.isTodo ?
                incidenceStartDateCombo.validDate || !incidenceStartCheckBox.checked :
                incidenceStartDateCombo.validDate
            readonly property bool validEndDate: incidenceForm.isTodo ?
                incidenceEndDateCombo.validDate || !incidenceEndCheckBox.checked :
                incidenceEndDateCombo.validDate
            readonly property bool validFormDates: validStartDate && (validEndDate || root.incidenceWrapper.allDay)
            property bool isTodo: root.incidenceWrapper.incidenceType === Calendar.IncidenceWrapper.TypeTodo
            property bool isJournal: root.incidenceWrapper.incidenceType === Calendar.IncidenceWrapper.TypeJournal

            function clearAllDayForUndatedTodo(): void {
                if (isTodo && !root.incidenceWrapper.incidenceStart.isValid && !root.incidenceWrapper.incidenceEnd.isValid) {
                    root.incidenceWrapper.allDay = false;
                }
            }

            // Removing an entry (attendee, reminder, attachment or
            // recurrence exception) destroys the delegate holding the
            // clicked delete button, and the resulting focus change
            // scrolls the page, losing the user's place. While a removal
            // is in flight, hold the scroll position; the guard below
            // has to act synchronously, as restoring the position after
            // the removal still renders a frame at the wrong position.
            property real scrollPositionBeforeRemoval: 0
            property bool removingEntry: false

            function saveScrollPosition(): void {
                scrollPositionBeforeRemoval = root.flickable.contentY;
                removingEntry = true;

                // The delete button dies with its delegate and focus
                // falls back to the editorLoader scope, which
                // FormCardPage scrolls into view, jumping to the top of
                // the form. Move focus to the page's scroll view first:
                // it is never scrolled into view, so the position stays
                // put. Only button-like controls are relocated; text
                // fields and combo boxes keep focus.
                const focusItem = root.Window.activeFocusItem;
                let isButtonLike = false;
                try {
                    isButtonLike = focusItem !== null
                        && focusItem !== root.contentItem
                        && focusItem.clicked !== undefined
                        && focusItem.checkable !== undefined
                        && focusItem.display !== undefined;
                } catch (e) {
                }
                if (isButtonLike) {
                    root.contentItem.forceActiveFocus();
                }
            }

            function restoreScrollPosition(): void {
                // The removal is complete and the flickable Connections
                // below has held the position throughout. Lift the guard
                // once this event has settled, so that scrolling caused
                // by the removal itself is still covered by it.
                Qt.callLater(() => {
                    removingEntry = false;
                });
            }

            Connections {
                target: root.flickable

                function onContentYChanged(): void {
                    if (incidenceForm.removingEntry) {
                        const maxContentY = Math.max(0, root.flickable.contentHeight - root.flickable.height);
                        const y = Math.min(incidenceForm.scrollPositionBeforeRemoval, maxContentY);
                        if (root.flickable.contentY !== y) {
                            root.flickable.contentY = y;
                        }
                    }
                }
            }

            Connections {
                target: root.incidenceWrapper.attendeesModel

                function onRowsAboutToBeRemoved(): void {
                    incidenceForm.saveScrollPosition();
                }

                function onRowsRemoved(): void {
                    incidenceForm.restoreScrollPosition();
                }
            }

            Connections {
                target: remindersModel

                function onRowsAboutToBeRemoved(): void {
                    incidenceForm.saveScrollPosition();
                }

                function onRowsRemoved(): void {
                    incidenceForm.restoreScrollPosition();
                }
            }

            Connections {
                target: root.incidenceWrapper.attachmentsModel

                function onRowsAboutToBeRemoved(): void {
                    incidenceForm.saveScrollPosition();
                }

                function onRowsRemoved(): void {
                    incidenceForm.restoreScrollPosition();
                }
            }

            Connections {
                target: root.incidenceWrapper.recurrenceExceptionsModel

                function onModelAboutToBeReset(): void {
                    incidenceForm.saveScrollPosition();
                }

                function onModelReset(): void {
                    incidenceForm.restoreScrollPosition();
                }
            }

            FormCard.FormCard {
                autoSeparators: true

                Layout.topMargin: Kirigami.Units.gridUnit

                FormCard.FormTextFieldDelegate {
                    id: summaryField
                    objectName: "summaryField"

                    label: i18n("Summary")
                    placeholderText: switch (root.incidenceWrapper.incidenceType) {
                    case Calendar.IncidenceWrapper.TypeTodo:
                        return i18n("Add a title for your task")
                    case Calendar.IncidenceWrapper.TypeEvent:
                        return i18n("Add a title for your event")
                    case Calendar.IncidenceWrapper.TypeJournal:
                        return i18n("Add a title for your journal entry")
                    }
                    text: root.incidenceWrapper.summary
                    onTextEdited: root.incidenceWrapper.summary = text
                }

                FormCard.AbstractFormDelegate {
                    background: null

                    contentItem: ColumnLayout {
                        QQC2.Label {
                            text: i18nc("@label", "Location")
                            Layout.fillWidth: true
                        }

                        RowLayout {
                            QQC2.SearchField {
                                id: locationField
                                objectName: "locationField"
                                Layout.fillWidth: true
                                Accessible.name: i18nc("@label", "Location")
                                text: root.incidenceWrapper.location
                                onTextEdited: {
                                    root.incidenceWrapper.location = locationField.text;
                                    queryUpdateTimer.restart();
                                }
                                onActivated: function(index: int): void {
                                    root.incidenceWrapper.location = locationField.suggestionModel[index];
                                }
                            }

                            QQC2.BusyIndicator {
                                implicitWidth: Kirigami.Units.iconSizes.smallMedium
                                implicitHeight: Kirigami.Units.iconSizes.smallMedium
                                running: locationsModel.status === GeocodeModel.Loading
                                visible: running
                            }
                        }
                    }

                    Timer {
                        id: queryUpdateTimer
                        interval: 300
                        onTriggered: {
                            locationsModel.query = Calendar.Config.enableMaps ? root.incidenceWrapper.location : "";
                        }
                    }

                    GeocodeModel {
                        id: locationsModel
                        plugin: Plugin {
                            name: "osm"
                            PluginParameter {
                                name: "osm.useragent"
                                value: Application.name + "/" + Application.version + " (kde-pim@kde.org)"
                            }
                            PluginParameter {
                                name: "osm.mapping.providersrepository.address"
                                value: "https://autoconfig.kde.org/qtlocation/"
                            }
                        }
                        autoUpdate: true
                        onLocationsChanged: {
                            const suggestions = [];
                            for (let index = 0; index < locationsModel.count; ++index) {
                                suggestions.push(locationsModel.get(index).address.text);
                            }
                            locationField.suggestionModel = suggestions;
                        }
                    }
                }

                FormCard.AbstractFormDelegate {
                    id: mapDelegate
                    visible: Calendar.Config.enableMaps
                    background: null

                    contentItem: Loader {
                        id: mapLoader

                        active: mapDelegate.visible
                        asynchronous: true

                        sourceComponent: Calendar.LocationMap {
                            id: map
                            implicitHeight: Kirigami.Units.gridUnit * 12
                            selectMode: true
                            query: root.incidenceWrapper.location
                            onSelectedLocationAddress: address => root.incidenceWrapper.location = address
                        }
                    }
                }

                Akonadi.FormCollectionComboBox {
                    id: calendarCombo
                    objectName: "calendarCombo"

                    property string calendarResource: {
                        if (currentIndex < 0 || currentIndex >= count || currentValue < 0) {
                            return "";
                        }
                        const collection = model.data(model.index(currentIndex, 0), Akonadi.EntityTreeModel.CollectionRole);
                        return collection?.resource ?? "";
                    }

                    text: i18nc("@label", "Calendar")

                    mimeTypeFilter: if (root.incidenceWrapper.incidenceType === Calendar.IncidenceWrapper.TypeEvent) {
                        return [Akonadi.MimeTypes.calendar]
                    } else if (root.incidenceWrapper.incidenceType === Calendar.IncidenceWrapper.TypeTodo) {
                        return [Akonadi.MimeTypes.todo]
                    }
                    accessRightsFilter: Akonadi.Collection.CanCreateItem

                    defaultCollectionId: root.defaultCalendarCollectionId(
                        calendarCombo,
                        root.incidenceWrapper.collectionId,
                        incidenceForm.isTodo ? Calendar.Config.lastUsedTodoCollection : Calendar.Config.lastUsedEventCollection
                    )

                    onActivated: {
                        if (calendarCombo.model.rowCount() === 0) {
                            return;
                        }
                        let selectedModelIndex = calendarCombo.model.index(currentIndex, 0);
                        let selectedCollection = calendarCombo.model.data(selectedModelIndex, Akonadi.EntityTreeModel.CollectionRole);
                        root.incidenceWrapper.setCollection(selectedCollection)
                    }
                }
            }

            FormCard.FormHeader {
                title: i18nc("@title:group", "Task")
                visible: incidenceForm.isTodo
            }

            FormCard.FormCard {
                autoSeparators: true

                visible: incidenceForm.isTodo

                FormCard.AbstractFormDelegate {
                    contentItem: ColumnLayout {
                        spacing: Kirigami.Units.smallSpacing

                        RowLayout {
                            spacing: Kirigami.Units.smallSpacing

                            QQC2.Label {
                                Layout.fillWidth: true
                                text: i18n("Completion")
                                elide: Text.ElideRight
                                color: root.enabled ? Kirigami.Theme.textColor : Kirigami.Theme.disabledTextColor
                                wrapMode: Text.Wrap
                                maximumLineCount: 2
                                Accessible.ignored: true
                            }

                            QQC2.Label {
                                Layout.alignment: Qt.AlignRight
                                text: i18n("%1%", slider.value)
                            }
                        }

                        QQC2.Slider {
                            id: slider
                            objectName: "completionSlider"
                            Layout.fillWidth: true
                            orientation: Qt.Horizontal
                            from: 0
                            to: 100.0
                            stepSize: 10.0
                            value: root.incidenceWrapper.todoPercentComplete
                            onMoved: root.incidenceWrapper.todoPercentComplete = value
                        }
                    }
                }

                FormCard.FormComboBoxDelegate {
                    text: i18n("Priority")
                    model: [
                        {display: i18n("Unassigned"), value: 0},
                        {display: i18n("1 (Highest Priority)"), value: 1},
                        {display: i18n("2"), value: 2},
                        {display: i18n("3"), value: 3},
                        {display: i18n("4"), value: 4},
                        {display: i18n("5 (Medium Priority)"), value: 5},
                        {display: i18n("6"), value: 6},
                        {display: i18n("7"), value: 7},
                        {display: i18n("8"), value: 8},
                        {display: i18n("9 (Lowest Priority)"), value: 9}
                    ]

                    currentIndex: root.incidenceWrapper.priority
                    onActivated: root.incidenceWrapper.priority = currentValue
                    visible: incidenceForm.isTodo

                    textRole: "display"
                    valueRole: "value"
                }
            }

            FormCard.FormHeader {
                title: i18nc("@title:group", "Start")

                trailing: QQC2.CheckBox {
                    id: allDayCheckBox

                    text: i18n("All day")
                    enabled: !incidenceForm.isTodo || root.incidenceWrapper.incidenceStart.isValid || root.incidenceWrapper.incidenceEnd.isValid
                    checked: root.incidenceWrapper.allDay
                    onToggled: {
                        if (!checked) {
                            root.incidenceWrapper.setIncidenceTimeToNearestQuarterHour(
                                root.incidenceWrapper.incidenceStart.isValid,
                                root.incidenceWrapper.incidenceEnd.isValid,
                            );
                        }
                        root.incidenceWrapper.allDay = checked;
                    }
                }
            }

            Connections {
                target: root.incidenceWrapper
                function onIncidenceItemChanged(): void {
                    root.updateSplitTimeZones();
                }

                function onIncidenceStartChanged(): void {
                    incidenceStartDateCombo.dateTime = root.incidenceWrapper.incidenceStart;
                            incidenceStartTimeCombo.dateTime = root.incidenceWrapper.incidenceStart;
                    incidenceStartTimeCombo.display = root.incidenceWrapper.incidenceStart.toLocaleTimeStringInZone(Locale.NarrowFormat);
                }

                function onIncidenceEndChanged() {
                    incidenceEndDateCombo.dateTime = root.incidenceWrapper.incidenceEnd;
                            incidenceEndTimeCombo.dateTime = root.incidenceWrapper.incidenceEnd;
                    incidenceEndTimeCombo.display = root.incidenceWrapper.incidenceEnd.toLocaleTimeStringInZone(Locale.NarrowFormat);
                }
            }

            FormCard.FormCard {
                autoSeparators: true

                FormCard.AbstractFormDelegate {
                    background: null
                    contentItem: RowLayout {
                        spacing: Kirigami.Units.smallSpacing

                        QQC2.CheckBox {
                            id: incidenceStartCheckBox
                            objectName: "incidenceStartCheckBox"

                            property MerkuroComponents.KDateTime oldDate: MerkuroComponents.KDateTimeFactory.invalid()

                            checked: root.incidenceWrapper.incidenceStart.isValid
                            onClicked: {
                                if (!checked && incidenceForm.isTodo) {
                                    oldDate = root.incidenceWrapper.incidenceStart
                                    root.incidenceWrapper.incidenceStart = MerkuroComponents.KDateTimeFactory.invalid()
                                } else if(incidenceForm.isTodo && oldDate.isValid) {
                                    root.incidenceWrapper.incidenceStart = oldDate
                                } else if(incidenceForm.isTodo) {
                                    root.incidenceWrapper.setIncidenceTimeToNearestQuarterHour(true, false);
                                }
                                incidenceForm.clearAllDayForUndatedTodo();
                            }
                            visible: incidenceForm.isTodo
                        }

                        Calendar.DateCombo {
                            id: incidenceStartDateCombo
                            objectName: "incidenceStartDateCombo"

                            Layout.fillWidth: true
                            display: root.incidenceWrapper.incidenceStart.toLocaleDateStringInZone(Locale.NarrowFormat)
                            dateTime: root.incidenceWrapper.incidenceStart
                            popupDate: root.wallDate(dateTime)
                            onNewDateChosen: (day, month, year) => {
                                root.incidenceWrapper.setIncidenceStartDate(day, month, year)
                            }

                            enabled: incidenceStartCheckBox.checked
                        }

                        Calendar.TimeCombo {
                            id: incidenceStartTimeCombo

                            Layout.fillWidth: true
                            display: root.incidenceWrapper.incidenceStart.toLocaleTimeStringInZone(Locale.NarrowFormat)
                            dateTime: root.incidenceWrapper.incidenceStart
                            onNewTimeChosen: (hours, minutes) => root.incidenceWrapper.setIncidenceStartTime(hours, minutes)
                            enabled: !allDayCheckBox.checked && incidenceStartDateCombo.enabled
                            visible: !allDayCheckBox.checked
                        }
                    }
                }

                FormCard.FormButtonDelegate {
                    id: startTimeZoneDelegate
                    objectName: "startTimeZoneDelegate"
                    text: i18n("Timezone")
                    description: root.timeZoneDisplayName(root.incidenceWrapper.startTimeZone)
                    onClicked: root.openTimeZonePicker("start")
                    visible: incidenceStartCheckBox.checked
                    enabled: !allDayCheckBox.checked
                }
            }

            FormCard.FormHeader {
                title: incidenceForm.isTodo ? i18nc("@title:group", "Due") : i18nc("@title:group", "End")
                visible: !incidenceForm.isJournal
            }

            FormCard.FormCard {
                autoSeparators: true

                visible: !incidenceForm.isJournal

                FormCard.AbstractFormDelegate {
                    background: null
                    contentItem: RowLayout {
                        spacing: Kirigami.Units.smallSpacing

                        QQC2.CheckBox {
                            id: incidenceEndCheckBox
                            objectName: "incidenceEndCheckBox"

                            property MerkuroComponents.KDateTime oldDate: MerkuroComponents.KDateTimeFactory.invalid()

                            checked: root.incidenceWrapper.incidenceEnd.isValid
                            onClicked: {
                                if (!checked && incidenceForm.isTodo) {
                                    oldDate = root.incidenceWrapper.incidenceEnd
                                    root.incidenceWrapper.incidenceEnd = MerkuroComponents.KDateTimeFactory.invalid()
                                } else if(incidenceForm.isTodo && oldDate.isValid) {
                                    root.incidenceWrapper.incidenceEnd = oldDate
                                } else if(incidenceForm.isTodo) {
                                    root.incidenceWrapper.setIncidenceTimeToNearestQuarterHour(false, true);
                                }
                                incidenceForm.clearAllDayForUndatedTodo();
                            }
                            visible: incidenceForm.isTodo
                        }

                        Calendar.DateCombo {
                            id: incidenceEndDateCombo

                            Layout.fillWidth: true
                            display: root.incidenceWrapper.incidenceEnd.toLocaleDateStringInZone(Locale.NarrowFormat)
                            dateTime: root.incidenceWrapper.incidenceEnd
                            popupDate: root.wallDate(dateTime)
                            onNewDateChosen: (day, month, year) => {
                                root.incidenceWrapper.setIncidenceEndDate(day, month, year)
                            }
                            enabled: incidenceEndCheckBox.checked
                        }
                        Calendar.TimeCombo {
                            id: incidenceEndTimeCombo

                            Layout.fillWidth: true
                            display: root.incidenceWrapper.incidenceEnd.toLocaleTimeStringInZone(Locale.NarrowFormat)
                            dateTime: root.incidenceWrapper.incidenceEnd
                            onNewTimeChosen: (hours, minutes) => root.incidenceWrapper.setIncidenceEndTime(hours, minutes)
                            enabled: !allDayCheckBox.checked && incidenceEndDateCombo.enabled
                            visible: !allDayCheckBox.checked
                        }
                    }
                }

                FormCard.FormSwitchDelegate {
                    id: splitTimeZonesSwitch
                    text: i18n("Different end timezone")
                    checked: root.splitTimeZones
                    visible: incidenceStartCheckBox.checked && incidenceEndCheckBox.checked
                    onCheckedChanged: {
                        if (checked === root.splitTimeZones) {
                            return;
                        }
                        root.splitTimeZones = checked;
                        if (!checked) {
                            root.incidenceWrapper.endTimeZone = root.incidenceWrapper.startTimeZone;
                        }
                    }
                    enabled: !allDayCheckBox.checked
                }

                FormCard.FormButtonDelegate {
                    id: endTimeZoneDelegate
                    objectName: "endTimeZoneDelegate"
                    text: incidenceStartCheckBox.checked ? i18n("End timezone") : i18n("Timezone")
                    description: root.timeZoneDisplayName(root.incidenceWrapper.endTimeZone)
                    onClicked: root.openTimeZonePicker("end")
                    visible: incidenceEndCheckBox.checked && (!incidenceStartCheckBox.checked || root.splitTimeZones)
                    enabled: !allDayCheckBox.checked
                }
            }

            FormCard.FormHeader {
                title: i18nc("@title", "Repeat")
            }

            Calendar.RecurrenceEditor {
                incidenceWrapper: root.incidenceWrapper
            }

            FormCard.FormHeader {
                title: i18nc("@title:group", "Attendees")
                trailing: QQC2.ToolButton {
                    id: attendeesButton

                    down: pressed || attendeeAddChoices.opened

                    text: i18n("Add Attendee")
                    icon.name: 'list-add-symbolic'

                    onPressed: openMenu()

                    Keys.onReturnPressed: openMenu()
                    Keys.onEnterPressed: openMenu()

                    Layout.alignment: Qt.AlignTop
                    Layout.margins: Kirigami.Units.smallSpacing

                    Accessible.role: Accessible.ButtonMenu
                    Accessible.onPressAction: openMenu()

                    QQC2.ToolTip.visible: hovered && !attendeeAddChoices.visible
                    QQC2.ToolTip.text: text
                    QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay

                    function openMenu(): void {
			attendeeAddChoices.open()
                    }

                    QQC2.Menu {
                        id: attendeeAddChoices
                        y: parent.height // Y is relative to parent

                        QQC2.MenuItem {
                            text: i18n("Choose from Contacts")
                            onClicked: pageStack.push(contactsPage)
                        }

                        QQC2.MenuItem {
                            text: i18n("Fill in Manually")
                            onClicked: root.incidenceWrapper.attendeesModel.addAttendee();
                        }
                    }
                }
            }

            FormCard.FormCard {
                autoSeparators: true

                FormCard.FormComboBoxDelegate {
                    id: organizerComboBox
                    objectName: "organizerComboBox"
                    text: i18nc("@label:listbox", "Organizer:")
                    visible: !root.editMode
                    model: KIdentityManagement.IdentityModel {}
                    textRole: "display"
                    valueRole: "uoid"
                    currentIndex: organizerComboBox.indexOfValue(root.incidenceWrapper.organizerIdentity)
                    onActivated: function(index: int): void {
                        root.incidenceWrapper.organizerIdentity = organizerComboBox.currentValue;
                    }
                }

                FormCard.FormPlaceholderMessageDelegate {
                    text: i18nc("@info:placeholder", "There are no attendees")
                    visible: attendeesRepeater.count === 0
                }

                Repeater {
                    id: attendeesRepeater

                    model: root.incidenceWrapper.attendeesModel
                    // All of the alarms are handled within the delegates.
                    Layout.fillWidth: true

                    delegate: FormCard.AbstractFormDelegate {
                        id: attendeeDelegate

                        required property int index
                        required property string email
                        required property string name
                        required property bool rsvp
                        required property int status

                        topPadding: Kirigami.Units.smallSpacing
                        bottomPadding: Kirigami.Units.smallSpacing

                        background: null
                        contentItem: Item {
                            implicitWidth: attendeeCardContent.implicitWidth
                            implicitHeight: attendeeCardContent.implicitHeight

                            GridLayout {
                                id: attendeeCardContent

                                anchors {
                                    left: parent.left
                                    top: parent.top
                                    right: parent.right
                                    //IMPORTANT: never put the bottom margin
                                }

                                columns: 6
                                rows: 4

                                QQC2.Label{
                                    Layout.row: 0
                                    Layout.column: 0
                                    text: i18n("Name:")
                                }
                                QQC2.TextField {
                                    Layout.fillWidth: true
                                    Layout.row: 0
                                    Layout.column: 1
                                    Layout.columnSpan: 4
                                    placeholderText: i18n("Optional")
                                    objectName: "attendeeName" + attendeeDelegate.index
                                    text: attendeeDelegate.name
                                    onTextEdited: root.incidenceWrapper.attendeesModel.setData(root.incidenceWrapper.attendeesModel.index(attendeeDelegate.index, 0),
                                                                                                text,
                                                                                                Calendar.AttendeesModel.NameRole)
                                }

                                QQC2.Button {
                                    Layout.alignment: Qt.AlignTop
                                    Layout.column: 5
                                    Layout.row: 0
                                    icon.name: "edit-delete-remove"
                                    onClicked: root.incidenceWrapper.attendeesModel.deleteAttendee(attendeeDelegate.index);
                                }

                                QQC2.Label {
                                    Layout.row: 1
                                    Layout.column: 0
                                    text: i18n("Email:")
                                }
                                MerkuroComponents.RecipientField {
                                    id: attendeeEmailField

                                    Layout.fillWidth: true
                                    Layout.row: 1
                                    Layout.column: 1
                                    Layout.columnSpan: 4
                                    Accessible.name: i18nc("@label", "Attendee email")
                                    objectName: "attendeeEmail" + attendeeDelegate.index
                                    text: attendeeDelegate.email
                                    onTextChanged: {
                                        if (text.length === 0 && attendeeDelegate.email.length > 0) {
                                            root.incidenceWrapper.attendeesModel.setData(root.incidenceWrapper.attendeesModel.index(attendeeDelegate.index, 0),
                                                                                        "",
                                                                                        Calendar.AttendeesModel.EmailRole);
                                        }
                                    }
                                    onTextEdited: root.incidenceWrapper.attendeesModel.setData(root.incidenceWrapper.attendeesModel.index(attendeeDelegate.index, 0),
                                                                                                text,
                                                                                                Calendar.AttendeesModel.EmailRole)
                                    onActivated: function(index: int): void {
                                        root.incidenceWrapper.attendeesModel.setData(root.incidenceWrapper.attendeesModel.index(attendeeDelegate.index, 0),
                                                                                    attendeeEmailField.text,
                                                                                    Calendar.AttendeesModel.FullNameRole);
                                    }
                                }
                                QQC2.Label {
                                    Layout.row: 2
                                    Layout.column: 0
                                    text: i18n("Status:")
                                    visible: root.editMode
                                }
                                QQC2.ComboBox {
                                    Layout.fillWidth: true
                                    Layout.row: 2
                                    Layout.column: 1
                                    Layout.columnSpan: 2
                                    model: root.incidenceWrapper.attendeesModel.attendeeStatusModel
                                    textRole: "display"
                                    valueRole: "value"
                                    objectName: "attendeeStatus" + attendeeDelegate.index
                                    currentIndex: attendeeDelegate.status // role of parent
                                    onActivated: root.incidenceWrapper.attendeesModel.setData(root.incidenceWrapper.attendeesModel.index(attendeeDelegate.index, 0),
                                                                                                        currentValue,
                                                                                                        Calendar.AttendeesModel.StatusRole)

                                    popup.z: 1000
                                    visible: root.editMode
                                }
                                QQC2.CheckBox {
                                    Layout.fillWidth: true
                                    Layout.row: 2
                                    Layout.column: 3
                                    Layout.columnSpan: 2
                                    text: i18n("Request RSVP")
                                    objectName: "attendeeRsvp" + attendeeDelegate.index
                                    checked: attendeeDelegate.rsvp
                                    onToggled: root.incidenceWrapper.attendeesModel.setData(root.incidenceWrapper.attendeesModel.index(attendeeDelegate.index, 0),
                                                                                                    checked,
                                                                                                    Calendar.AttendeesModel.RSVPRole)
                                    visible: root.editMode
                                }
                            }
                        }
                    }
                }
            }

            FormCard.FormHeader {
                title: i18nc("@title:group", "Reminders")
                trailing: QQC2.ToolButton {
                    objectName: "addReminderButton"
                    text: i18n("Add Reminder")
                    enabled: !incidenceForm.googleEvent || remindersRepeater.count < 5
                    icon.name: 'list-add-symbolic'
                    onClicked: remindersModel.addAlarm()
                }
            }

            FormCard.FormCard {
                autoSeparators: true

                FormCard.FormTextDelegate {
                    visible: incidenceForm.googleEvent && remindersRepeater.count === 5
                    text: i18nc("@info", "Google Calendar allows up to five reminders per event.")
                }

                FormCard.FormPlaceholderMessageDelegate {
                    text: i18nc("@info:placeholder", "There are no reminders")
                    visible: remindersRepeater.count === 0
                }

                Repeater {
                    id: remindersRepeater

                    model: Calendar.RemindersModel {
                        id: remindersModel
                        objectName: "remindersModel"
                        incidence: root.incidenceWrapper.incidencePtr
                    }

                    delegate: Calendar.ReminderDelegate {
                        isTodo: incidenceForm.isTodo
                        remindersModel: remindersRepeater.model
                    }
                }
            }

            FormCard.FormHeader {
                title: i18nc("@title:group", "Tags")
                trailing: QQC2.ToolButton {
                    text: i18n("Manage tags…")
                    icon.name: 'tag-symbolic'
                    onClicked: Calendar.CalendarApplication.action("open_tag_manager").trigger()
                }
            }

            FormCard.FormCard {
                autoSeparators: true

                FormCard.AbstractFormDelegate {
                    background: null
                    contentItem: QQC2.ComboBox {
                        objectName: "categorySelector"
                        enabled: count > 0
                        model: Akonadi.TagManager.tagModel
                        displayText: root.incidenceWrapper.categories.length > 0 ?
                            root.incidenceWrapper.categories.join(i18nc("List separator", ", ")) :
                            Kirigami.Settings.tabletMode ? i18n("Tap to set tags…") : i18n("Click to set tags…")

                        delegate: Delegates.RoundedItemDelegate {
                            id: delegate

                            required property int index
                            required property string name

                            objectName: "categoryDelegate" + name
                            text: name

                            checkable: true
                            checked: root.incidenceWrapper.categories.includes(name)
                            highlighted: false

                            topInset: index === 0 ? Kirigami.Units.smallSpacing : Math.round(Kirigami.Units.smallSpacing / 2)
                            bottomInset: ListView.view && index === ListView.view.count - 1 ? Kirigami.Units.smallSpacing : Math.round(Kirigami.Units.smallSpacing / 2)

                            contentItem: RowLayout {
                                QQC2.CheckBox {
                                    id: checkBox
                                    objectName: "categoryCheckbox" + delegate.name
                                    activeFocusOnTab: false

                                    checked: delegate.checked
                                    onClicked: delegate.toggleCategory()
                                }

                                Delegates.DefaultContentItem {
                                    itemDelegate: delegate
                                }
                            }

                            function toggleCategory(): void {
                                root.incidenceWrapper.categories = root.incidenceWrapper.categories.includes(name)
                                    ? root.incidenceWrapper.categories.filter(tag => tag !== name)
                                    : [...root.incidenceWrapper.categories, name];
                            }

                            onClicked: toggleCategory()

                        }
                    }
                }
            }

            FormCard.FormHeader {
                title: i18nc("@title:group", "Attachments")
                trailing: QQC2.ToolButton {
                    text: i18n("Add Attachment")
                    icon.name: "list-add-symbolic"
                    onClicked: attachmentFileDialog.open();

                    FileDialog {
                        id: attachmentFileDialog

                        title: i18n("Add an attachment")
                        currentFolder: StandardPaths.standardLocations(StandardPaths.HomeLocation)[0]
                        onAccepted: root.incidenceWrapper.attachmentsModel.addAttachment(selectedFile)
                    }
                }
            }

            FormCard.FormCard {
                autoSeparators: true

                FormCard.FormPlaceholderMessageDelegate {
                    text: i18nc("@info:placeholder", "There are no attachments")
                    visible: attachmentsRepeater.count === 0
                }

                Repeater {
                    id: attachmentsRepeater
                    model: root.incidenceWrapper.attachmentsModel
                    delegate: FormCard.AbstractFormDelegate {
                        id: attachmentDelegate
     
                        required property string iconName
                        required property string attachmentLabel
                        required property string uri
     
                        icon.name: iconName
                        text: attachmentLabel
     
                        onClicked: Qt.openUrlExternally(uri)
     
                        contentItem: RowLayout {
                            QQC2.Label {
                                text: attachmentDelegate.attachmentLabel
				Layout.fillWidth: true
                            }
     
                            QQC2.Button {
                                icon.name: "edit-delete-remove"
                                onClicked: root.incidenceWrapper.attachmentsModel.deleteAttachment(attachmentDelegate.uri)
                            }
                        }
                    }
                }
            }

            FormCard.FormHeader {
                title: i18nc("@title:group", "Note")
            }

            FormCard.FormCard {
                autoSeparators: true

                QQC2.ScrollView {
                    id: noteScrollView

                    readonly property real sixLineHeight: noteTextArea.topPadding + noteTextArea.bottomPadding + noteFontMetrics.lineSpacing * 6 + Kirigami.Units.gridUnit - Kirigami.Units.smallSpacing

                    Layout.minimumHeight: sixLineHeight
                    Layout.preferredHeight: sixLineHeight
                    Layout.maximumHeight: sixLineHeight
                    Layout.fillWidth: true

                    FontMetrics {
                        id: noteFontMetrics
                        font: noteTextArea.font
                    }

                    QQC2.TextArea {
                        id: noteTextArea
                        objectName: "descriptionField"
                        text: root.incidenceWrapper.description
                        wrapMode: TextEdit.Wrap
                        onTextEdited: root.incidenceWrapper.description = text
                        background.visible: activeFocus

                        leftPadding: Kirigami.Units.largeSpacing + Kirigami.Units.smallSpacing
                        rightPadding: Kirigami.Units.largeSpacing + Kirigami.Units.smallSpacing
                        topPadding: Kirigami.Units.largeSpacing + Kirigami.Units.smallSpacing
                        bottomPadding: Kirigami.Units.largeSpacing + Kirigami.Units.smallSpacing

                        Keys.onTabPressed: nextItemInFocusChain().forceActiveFocus()

                        Keys.onReturnPressed: event => {
                            if (event.modifiers & Qt.ShiftModifier) {
                                submitAction.trigger();
                            } else {
                                event.accepted = false;
                            }
                        }
                    }
                }
            }
        }
    }

    Component {
        id: contactsPage

        ContactChooserPage {
            id: contactChooserPage

            Connections {
                target: root.incidenceWrapper.attendeesModel

                function onAttendeeDeleted(itemId: int): void {
                    contactChooserPage.removeAttendeeByItemId(itemId);
                }
            }

            attendeeAkonadiIds: root.incidenceWrapper.attendeesModel.attendeesAkonadiIds

            onAddAttendee: (itemId, email) => {
                root.incidenceWrapper.attendeesModel.addAttendee(itemId, email);
                root.flickable.contentY = editorLoader.item.attendeesColumnY;
            }
            onRemoveAttendee: itemId => {
                root.incidenceWrapper.attendeesModel.deleteAttendeeFromAkonadiId(itemId)
                root.flickable.contentY = editorLoader.item.attendeesColumnY;
            }
        }
    }
}
