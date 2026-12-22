// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtTest
import org.kde.kirigami as Kirigami
import org.kde.merkuro.mail.settings as MailSettings

TestCase {
    id: root

    name: "MailSettings"

    Kirigami.ApplicationWindow {
        id: mainWindow

        visible: true
    }

    Component {
        id: settingsComponent

        MailSettings.Settings {
            window: mainWindow
        }
    }

    function test_serverFiltersModule(): void {
        failOnWarning(/TypeError|ReferenceError|Cannot assign/);
        const settings = createTemporaryObject(settingsComponent, root) as MailSettings.Settings;
        verify(settings !== null);
        const sieveModule = settings.modules.find(entry => entry.moduleId === "sieve");
        verify(sieveModule !== undefined);
        const pageComponent = sieveModule.page();
        compare(pageComponent.status, Component.Ready, pageComponent.errorString());
    }
}
