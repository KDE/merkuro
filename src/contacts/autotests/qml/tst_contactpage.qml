// SPDX-FileCopyrightText: 2026 Till Adam <till.adam@kdab.com>
// SPDX-License-Identifier: LGPL-2.1-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtTest

import org.kde.merkuro.contact

TestCase {
    id: testCase
    name: "ContactPageTest"
    when: windowShown
    width: 400
    height: 600

    // From the module's resources: ContactPage uses ShareAction, which only exists there
    readonly property Component contactPageComponent: Qt.createComponent("qrc:/qt/qml/org/kde/merkuro/contact/private/ContactPage.qml")
    readonly property Component groupPageComponent: Qt.createComponent("qrc:/qt/qml/org/kde/merkuro/contact/private/ContactGroupPage.qml")

    function test_editIsDisabledInReadOnlyAddressBook_data(): list<var> {
        return [
            {tag: "contact", component: contactPageComponent},
            {tag: "group", component: groupPageComponent},
        ]
    }

    function test_editIsDisabledInReadOnlyAddressBook(data: var): void {
        tryVerify(() => contactTestItemProvider.id(contactTestItemProvider.readOnlyItem) >= 0, 5000)
        const readOnlyId = contactTestItemProvider.id(contactTestItemProvider.readOnlyItem)
        tryVerify(() => !ContactManager.canChangeItem(readOnlyId), 5000)

        const readOnlyPage = createTemporaryObject(data.component, testCase, {itemId: readOnlyId})
        verify(readOnlyPage)
        verify(!readOnlyPage.actions[0].enabled)

        const unknownPage = createTemporaryObject(data.component, testCase, {itemId: 999997})
        verify(unknownPage)
        verify(unknownPage.actions[0].enabled)
    }
}
