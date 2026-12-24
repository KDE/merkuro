# SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
# SPDX-License-Identifier: BSD-2-Clause

qt_add_library(mail_sieve STATIC)
qt_add_qml_module(mail_sieve
    URI org.kde.merkuro.mail.sieve
    DEPENDENCIES
        QtQuick
        org.kde.akonadi
        org.kde.ki18n
        org.kde.kirigami
        org.kde.kirigamiaddons.delegates
        org.kde.kirigamiaddons.formcard
        org.kde.kitemmodels
    SOURCES
        sieveclient.cpp
        sieveclient.h
        sievemanager.cpp
        sievemanager.h
        sieveruledraft.cpp
        sieveruledraft.h
        sievescriptmodel.cpp
        sievescriptmodel.h
    QML_FILES
        SieveEditor.qml
        SieveMessageRulePage.qml
        SieveMessages.qml
        SieveOutOfOfficePage.qml
        SieveRuleDelegate.qml
        SieveRuleEditor.qml
        SieveRulePage.qml
        SieveScriptDelegate.qml
        SieveSettingsPage.qml
)
target_link_libraries(mail_sieve PRIVATE
    KPim6::AkonadiCore
    KPim6::MailTransport
    KPim6::KManageSieve
    KPim6::KSieve
    KF6::I18n
    KF6::SyntaxHighlighting
    Qt::DBus
    Qt::Quick
    qt6keychain
)

if(BUILD_TESTING)
    ecm_add_test(autotests/sieveclienttest.cpp sieveclient.cpp
        TEST_NAME sieveclienttest
        LINK_LIBRARIES KPim6::KManageSieve KF6::I18n Qt::Network Qt::Test
        NAME_PREFIX "merkuro-mail-"
    )
    ecm_add_test(autotests/sievemanagertest.cpp
        TEST_NAME sievemanagertest
        LINK_LIBRARIES mail_sieve KPim6::AkonadiCore KPim6::KSieve KF6::I18n Qt::Network Qt::Quick Qt::Test
        NAME_PREFIX "merkuro-mail-"
    )
    set_tests_properties(merkuro-mail-sievemanagertest PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    ecm_add_test(autotests/qmltestrunner.cpp
        TEST_NAME sieveqmltest
        LINK_LIBRARIES mail_settingsplugin merkuro_mail_staticplugin KF6::I18nQml Qt::Qml Qt::QuickTest
        NAME_PREFIX "merkuro-mail-"
    )
    target_compile_definitions(sieveqmltest PRIVATE QUICK_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/autotests/qml")
    set_tests_properties(merkuro-mail-sieveqmltest PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
endif()
