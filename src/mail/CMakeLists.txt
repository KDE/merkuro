# SPDX-FileCopyrightText: 2022 Carl Schwan <carl@carlschwan.eu>
# SPDX-License-Identifier: BSD-2-Clause

add_subdirectory(sieve)
add_subdirectory(settings)

set(merkuro_mail_SRCS
    agentprogressmodel.cpp
    agentprogressmodel.h
    agentutil.cpp
    agentutil.h
    entitycollectionorderproxymodel.cpp
    entitycollectionorderproxymodel.h
    calendarinvitation.cpp
    calendarinvitation.h
    invitationresponsejob.cpp
    invitationresponsejob.h
    abstractmailmodel.cpp
    abstractmailmodel.h
    mailactions.cpp
    mailactions.h
    mailapplication.cpp
    mailapplication.h
    mailmanager.cpp
    mailmanager.h
    mailmodel.cpp
    mailmodel.h
    messagelist/mailpresentationmodel.cpp
    messagelist/mailpresentationmodel.h
    searchmodel.h
    searchmodel.cpp
    progressmodel.cpp
    progressmodel.h

    messagefilter.h
    messagefilter.cpp
    messageloader.h
    messageloader.cpp

    mailkernel.h
    mailkernel.cpp

    mailheadermodel.h
    mailheadermodel.cpp

    mailclient.h
    mailclient.cpp

    mailtransportconfiguration.h
    mailtransportconfiguration.cpp

    identity/identitycryptographybackend.h
    identity/identitycryptographybackend.cpp
    identity/identitycryptographyeditorbackendfactory.h
    identity/identitycryptographyeditorbackendfactory.cpp
    identity/identitykeylistmodel.h
    identity/identitykeylistmodel.cpp

    messagehandler.cpp
    messagehandler.h

    attachmentmodel.cpp
    attachmentmodel.h
    composerattachment.h
    composerstate.cpp
    composerstate.h
    composerhelper.cpp
    composerhelper.h
    subjectutil.cpp
    subjectutil.h
    mimemessagebuilder.cpp
    mimemessagebuilder.h

    messagelist/threading.h
    messagelist/md5hash.h
    messagelist/messageitem.cpp
    messagelist/messageitem.h
    messagelist/model.cpp
    messagelist/model.h
    messagelist/model_p.h
    messagelist/parentfinder.cpp
    messagelist/parentfinder.h
    messagelist/storagemodel.cpp
    messagelist/storagemodel.h
    messagelist/threadingcache.cpp
    messagelist/threadingcache.h
)

ecm_qt_declare_logging_category(merkuro_mail_SRCS
    HEADER messagelist_debug.h
    IDENTIFIER "MESSAGELIST_LOG"
    CATEGORY_NAME org.kde.merkuro.mail.messagelist
    DESCRIPTION "merkuro mail message list"
    EXPORT merkuro
)

ecm_qt_declare_logging_category(merkuro_mail_SRCS
    HEADER merkuro_mail_debug.h
    IDENTIFIER "MERKURO_MAIL_LOG"
    CATEGORY_NAME org.kde.merkuro.mail
    DESCRIPTION "merkuro mail"
    EXPORT merkuro
)

add_library(merkuro_mail_static STATIC ${merkuro_mail_SRCS})
target_include_directories(merkuro_mail_static PUBLIC identity)
kconfig_add_kcfg_files(merkuro_mail_static GENERATE_MOC mailconfig.kcfgc)
set_target_properties(merkuro_mail_static PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(merkuro_mail_static
    PUBLIC
        KPim6::MailTransport
        KPim6::AkonadiMime
        KPim6::AkonadiCalendar
        KPim6::IdentityManagementCore
        KPim6::AkonadiSearchPIM
        KPim6::IdentityManagementQuick
        KPim6::Mbox
        KF6::Mime
        KPim6::Libkleo
        QGpgmeQt6
        KF6::CalendarCore
        KF6::ItemModels
        KPim6::MimeTreeParserCore
        KF6::XmlGui
        KF6::Codecs
        KF6::Crash
        KF6::IconThemes
        KF6::Notifications
        KF6::WindowSystem
        Qt::DBus
        MerkuroComponents
        MerkuroContactImageProvider
        KF6::I18nQml
)

ecm_add_qml_module(merkuro_mail_static
    URI "org.kde.merkuro.mail"
    GENERATE_PLUGIN_SOURCE
    DEPENDENCIES
        QtQuick
        org.kde.kirigamiaddons.components
        org.kde.kirigamiaddons.formcard
        org.kde.kirigamiaddons.delegates
        org.kde.kirigamiaddons.statefulapp
        org.kde.kirigamiaddons.actions
        org.kde.kirigamiaddons.actions.labs
        org.kde.ki18n
        org.kde.akonadi
        org.kde.merkuro.components
        org.kde.kidentitymanagement
        org.kde.pim.mimetreeparser
        org.kde.pim.accountwizard
        org.kde.mailtransport
)

if(COMPILE_WITH_UNITY_CMAKE_SUPPORT)
    set_target_properties(merkuro_mail_static PROPERTIES UNITY_BUILD ON UNITY_BUILD_MODE BATCH)
endif()

ecm_target_qml_sources(merkuro_mail_static SOURCES
    qml/app/Main.qml
    qml/app/MenuBar.qml
    qml/app/GlobalMenuBar.qml
    qml/desktopactions/OpenMbox.qml

    qml/MailSidebar.qml
    qml/FolderView.qml
    qml/AccountWizardLoader.qml
    qml/MailComposer.qml
    qml/ConversationViewer.qml
    qml/ProgressStatusBar.qml
)
ecm_target_qml_sources(merkuro_mail_static
    PRIVATE PATH private SOURCES
    qml/private/MailDelegate.qml
)

ecm_target_qml_sources(merkuro_mail_static
    PRIVATE PATH actions SOURCES
    qml/actions/NewFolderAction.qml
    qml/actions/DeleteFolderAction.qml
    qml/actions/DeleteMailAction.qml
    qml/actions/MailItemMenu.qml
)

ecm_target_qml_sources(merkuro_mail_static
    PRIVATE PATH mailboxselector SOURCES
    qml/mailboxselector/MailBoxList.qml
    qml/mailboxselector/MailBoxListPage.qml
)

ecm_target_qml_sources(merkuro_mail_static
    PRIVATE PATH mailpartview SOURCES
    qml/mailpartview/ICalPart.qml
)

#### Binary

add_executable(merkuro-mail
    main.cpp
)
if(APPLE)
    set_target_properties(merkuro-mail PROPERTIES
        MACOSX_BUNDLE_BUNDLE_NAME "Merkuro Mail"
        MACOSX_BUNDLE_GUI_IDENTIFIER "org.kde.merkuro.mail"
    )
endif()

target_link_libraries(merkuro-mail
    PRIVATE
        Qt::Widgets
        Qt::Quick
        Qt::QuickControls2
        KF6::CoreAddons
        KF6::DBusAddons
        KF6::WindowSystem
        KF6::ConfigGui
        KirigamiApp
        mail_settingsplugin
        merkuro_mail_staticplugin
        merkuro_mail_static
        KF6::I18nQml
)
install(TARGETS merkuro-mail ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})
install(PROGRAMS org.kde.merkuro.mail.desktop DESTINATION ${KDE_INSTALL_APPDIR})
install(FILES org.kde.merkuro.mail.metainfo.xml DESTINATION ${KDE_INSTALL_METAINFODIR})
install(FILES merkuro.mail.notifyrc DESTINATION ${KDE_INSTALL_KNOTIFYRCDIR})
install(FILES mailconfig.kcfg DESTINATION ${KDE_INSTALL_KCFGDIR} RENAME merkuro-mail.kcfg)

if(BUILD_TESTING)
    add_subdirectory(autotests)
endif()
