# SPDX-FileCopyrightText: 2024 Carl Schwan <carl@carlschwan.eu>
# SPDX-License-Identifier: BSD-2-Clause

qt_add_library(mail_settings STATIC)

# QTBUG-154041: qmlcachegen 6.12 reads freed memory while importing this module's dependencies and crashes at random on Windows
set_target_properties(mail_settings PROPERTIES QT_QMLCACHEGEN_ARGUMENTS "--only-bytecode")

qt_add_qml_module(mail_settings
    URI org.kde.merkuro.mail.settings
    DEPENDENCIES
        org.kde.akonadi
        org.kde.akonadi.mime
        org.kde.kidentitymanagement
        org.kde.ki18n
        org.kde.kirigami
        org.kde.kirigamiaddons.components
        org.kde.kirigamiaddons.delegates
        org.kde.kirigamiaddons.formcard
        org.kde.kirigamiaddons.settings
        org.kde.mailtransport
        org.kde.merkuro.mail
        org.kde.merkuro.mail.sieve
    QML_FILES
        AccountSettingsPage.qml
        MessageViewerSettingsPage.qml
        Settings.qml
        TransportConfigurationForm.qml
)

target_link_libraries(mail_settings PRIVATE mail_sieveplugin)
