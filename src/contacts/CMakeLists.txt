# SPDX-FileCopyrightText: 2022 Carl Schwan <carl@carlschwan.eu>
# SPDX-License-Identifier: BSD-2-Clause

### Contact QML Plugin lib

add_library(merkuro_contact SHARED)

ecm_qt_declare_logging_category(merkuro_contact_SRCS
    HEADER merkuro_contact_debug.h
    IDENTIFIER MERKURO_CONTACT_LOG
    CATEGORY_NAME org.kde.merkuro.contact
    DESCRIPTION "merkuro contact"
    EXPORT MERKURO
)

target_link_libraries(merkuro_contact PUBLIC
    Qt::Qml
    Qt::Quick
    KF6::XmlGui
    KF6::Contacts
    KF6::ConfigGui
    KPim6::AkonadiWidgets
    KPim6::AkonadiContactCore
    KPim6::AkonadiCalendar
    KPim6::AkonadiMime
    MerkuroComponents
    MerkuroContactImageProvider
    KF6::I18nQml
    KF6::KIOGui
    Gpgmepp
    QGpgmeQt6
    KPim6::Libkleo
)

kconfig_target_kcfg_file(merkuro_contact
    FILE contactconfig.kcfg
    CLASS_NAME ContactConfig
    MUTATORS
    GENERATE_PROPERTIES
    GENERATE_MOC
    DEFAULT_VALUE_GETTERS
    PARENT_IN_CONSTRUCTOR
    SINGLETON
    QML_REGISTRATION
)

ecm_generate_export_header(merkuro_contact
    VERSION ${RELEASE_SERVICE_VERSION}
    BASE_NAME MERKURO_CONTACT
)

if (WIN32 OR APPLE)
    set(contact_share_action_source qml/private/ShareActionDummy.qml)
    set(contact_purpose_qml)
else()
    set(contact_share_action_source qml/private/PurposeShareAction.qml)
    set(contact_purpose_qml qml/private/ContactShareDialog.qml)
endif()
set_target_properties(merkuro_contact PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_sources(merkuro_contact PRIVATE
    contactapplication.cpp
    contactapplication.h
    addresseewrapper.cpp
    addresseewrapper.h
    addressmodel.cpp
    addressmodel.h
    phonemodel.h
    phonemodel.cpp
    imppmodel.h
    imppmodel.cpp
    emailmodel.h
    emailmodel.cpp
    certificatesmodel.cpp
    certificatesmodel.h
    contactactions.cpp
    contactactions.h
    contactimportexport.cpp
    contactimportexport.h
    contactmanager.h
    contactmanager.cpp
    contactrepository.h
    contactrepository.cpp
    contactcollectionmodel.cpp
    contactcollectionmodel.h
    contactlistproxymodel.cpp
    contactlistproxymodel.h
    contactactivitymodel.cpp
    contactactivitymodel.h
    birthdaycalendar.cpp
    birthdaycalendar.h
    contacteditorbackend.h
    contacteditorbackend.cpp
    contactgroupeditor.h
    contactgroupeditor.cpp
    contactgroupwrapper.h
    contactgroupwrapper.cpp
    contactgroupmodel.h
    contactgroupmodel.cpp
    contactmetadata.cpp
    contactmetadata.h
    contactsmodel.cpp
    contactsmodel.h
    attributes/contactmetadataattribute_p.h
    attributes/contactmetadataattribute.cpp
    attributes/attributeregistrar.cpp
    avatarimageprovider.cpp
    avatarimageprovider.h
    imppservicelistmodel.cpp
    imppservicelistmodel.h
    ${merkuro_contact_SRCS}
)

ecm_add_qml_module(merkuro_contact
    URI "org.kde.merkuro.contact"
    GENERATE_PLUGIN_SOURCE
    DEPENDENCIES
        org.kde.akonadi
        org.kde.kirigami
        org.kde.kirigamiaddons.components
        org.kde.kirigamiaddons.delegates
        org.kde.kirigamiaddons.formcard
        org.kde.kirigamiaddons.labs.components
        org.kde.kirigamiaddons.actions
        org.kde.kirigamiaddons.actions.labs
        org.kde.kirigamiaddons.statefulapp
        org.kde.kitemmodels
        org.kde.contacts
        org.kde.ki18n
        org.kde.merkuro.components
        org.kde.prison
    RESOURCES
        resources/fallbackBackground.png
)

if(COMPILE_WITH_UNITY_CMAKE_SUPPORT)
    set_target_properties(merkuro_contact PROPERTIES UNITY_BUILD ON UNITY_BUILD_MODE BATCH)
endif()

ecm_target_qml_sources(merkuro_contact SOURCES
    qml/ContactChooserPage.qml
    qml/ContactView.qml
    qml/MenuBar.qml
    qml/Sidebar.qml
    qml/GlobalMenuBar.qml
    qml/ContactListItem.qml
    qml/Main.qml
    qml/Settings.qml
)

ecm_target_qml_sources(merkuro_contact
    PRIVATE PATH private SOURCES
    qml/private/ContactPage.qml
    qml/private/ContactActivityDelegate.qml
    ${contact_purpose_qml}
    qml/private/ContactGroupPage.qml
    qml/private/ContactsPage.qml
    qml/private/Header.qml
    qml/private/PhoneNumberDialog.qml
    qml/private/QrCodePage.qml
    qml/private/AddressBookMenu.qml
    qml/private/DeleteContactDialog.qml
)
set_source_files_properties(${contact_share_action_source} PROPERTIES
    QT_RESOURCE_ALIAS private/ShareAction.qml
    QT_QML_INTERNAL_TYPE TRUE
)
qt_target_qml_sources(merkuro_contact
    QML_FILES ${contact_share_action_source}
)
set_source_files_properties(${contact_share_action_source} PROPERTIES
    QT_RESOURCE_ALIAS private/ShareAction.qml
    QT_QML_INTERNAL_TYPE TRUE
)

ecm_target_qml_sources(merkuro_contact
    PRIVATE PATH private/contact_editor SOURCES
    qml/private/contact_editor/AddressBookEditorCard.qml
    qml/private/contact_editor/AddressEditorCard.qml
    qml/private/contact_editor/AddressEditorPage.qml
    qml/private/contact_editor/BusinessEditorCard.qml
    qml/private/contact_editor/ContactEditorPage.qml
    qml/private/contact_editor/ContactGroupEditorPage.qml
    qml/private/contact_editor/EmailEditorCard.qml
    qml/private/contact_editor/PersonalInfoEditorCard.qml
    qml/private/contact_editor/PhoneEditorCard.qml
    qml/private/contact_editor/PhotoEditor.qml
    qml/private/contact_editor/InstantMessengerEditorCard.qml
)

ecm_qt_install_logging_categories(
    EXPORT MERKURO
    FILE merkuro.contact.categories
    DESTINATION ${KDE_INSTALL_LOGGINGCATEGORIESDIR}
)

if(BUILD_TESTING)
    add_subdirectory(autotests)
endif()

add_subdirectory(applet)

ecm_finalize_qml_module(merkuro_contact
    DESTINATION ${KDE_INSTALL_QMLDIR})

set_target_properties(merkuro_contact PROPERTIES
    VERSION     ${PROJECT_VERSION}
    SOVERSION   6
    EXPORT_NAME "merkuro_contact_plugin"
)

install(TARGETS merkuro_contact EXPORT MerkuroComponents ${KF_INSTALL_TARGETS_DEFAULT_ARGS})

#### Binary

add_executable(merkuro-contact main.cpp)
if(APPLE)
    set_target_properties(merkuro-contact PROPERTIES
        MACOSX_BUNDLE_BUNDLE_NAME "Merkuro Contacts"
        MACOSX_BUNDLE_GUI_IDENTIFIER "org.kde.merkuro.contact"
    )
endif()
target_link_libraries(merkuro-contact
    PRIVATE
        Qt::Widgets
        Qt::Quick
        Qt::QuickControls2
        KF6::I18n
        KF6::CoreAddons
        KF6::DBusAddons
        KF6::WindowSystem
        KF6::ConfigGui
        KF6::Crash
        KF6::IconThemes
        KirigamiApp
        KPim6::Libkleo
        KF6::I18nQml
)

install(TARGETS merkuro-contact ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})
install(PROGRAMS org.kde.merkuro.contact.desktop DESTINATION ${KDE_INSTALL_APPDIR})
install(FILES org.kde.merkuro.contact.metainfo.xml DESTINATION ${KDE_INSTALL_METAINFODIR})
install(FILES contactconfig.kcfg DESTINATION ${KDE_INSTALL_KCFGDIR} RENAME merkuro-contact.kcfg)
