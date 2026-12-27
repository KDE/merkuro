# SPDX-FileCopyrightText: 2026 Carl Schwan <carlschwan@kde.org>
# SPDX-License-Identifier: BSD-2-Clause

set(GNUPGHOME "${CMAKE_CURRENT_BINARY_DIR}/gnupg_home")
file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/gnupg_home/" DESTINATION "${GNUPGHOME}")
include(${LIBKLEO_TEST_MODULE_PATH}/KleoAddGpgCryptoTest.cmake)

ecm_add_test(composerhelpertest.cpp ../composerhelper.cpp ../subjectutil.cpp
    TEST_NAME composerhelpertest
    LINK_LIBRARIES KPim6::MimeTreeParserCore KF6::Mime KF6::I18n Qt::Gui Qt::Test
    NAME_PREFIX "merkuro-mail-"
)
set_tests_properties(merkuro-mail-composerhelpertest PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(mimemessagebuildertest mimemessagebuildertest.cpp ../mimemessagebuilder.cpp)
target_link_libraries(mimemessagebuildertest PRIVATE
    KF6::Mime KF6::Codecs KF6::CoreAddons KF6::I18n KPim6::Libkleo QGpgmeQt6 Qt::Test Qt::Qml
)
add_gpg_crypto_test(mimemessagebuildertest merkuro-mail-mimemessagebuildertest)

ecm_add_test(composerstatetest.cpp ../composerstate.cpp ../attachmentmodel.cpp ../mailheadermodel.cpp ../subjectutil.cpp
    TEST_NAME composerstatetest
    LINK_LIBRARIES KF6::Mime KF6::I18n Qt::Test Qt::Qml
    NAME_PREFIX "merkuro-mail-"
)

ecm_add_test(subjectutiltest.cpp ../subjectutil.cpp
    TEST_NAME subjectutiltest
    LINK_LIBRARIES KF6::Mime Qt::Test
    NAME_PREFIX "merkuro-mail-"
)

ecm_add_test(mailactionstest.cpp
    TEST_NAME mailactionstest
    LINK_LIBRARIES merkuro_mail_static Qt::Test
    NAME_PREFIX "merkuro-mail-"
)

ecm_add_test(mailapplicationtest.cpp
    TEST_NAME mailapplicationtest
    LINK_LIBRARIES merkuro_mail_static Qt::Test
    NAME_PREFIX "merkuro-mail-"
)

ecm_add_test(mailclientsignaturetest.cpp
    TEST_NAME mailclientsignaturetest
    LINK_LIBRARIES merkuro_mail_static Qt::Test
    NAME_PREFIX "merkuro-mail-"
)

ecm_add_test(mailclienttest.cpp
    TEST_NAME mailclienttest
    LINK_LIBRARIES merkuro_mail_static Qt::Test
    NAME_PREFIX "merkuro-mail-"
)

ecm_add_test(messagefiltertest.cpp
    TEST_NAME messagefiltertest
    LINK_LIBRARIES merkuro_mail_static Qt::Test
    NAME_PREFIX "merkuro-mail-"
)

ecm_add_test(messagethreadingtest.cpp
    TEST_NAME messagethreadingtest
    LINK_LIBRARIES merkuro_mail_static Qt::Test
    NAME_PREFIX "merkuro-mail-"
)

ecm_add_test(parentfindertest.cpp
    TEST_NAME parentfindertest
    LINK_LIBRARIES merkuro_mail_static Qt::Test
    NAME_PREFIX "merkuro-mail-"
)

ecm_add_test(progressmodeltest.cpp ../progressmodel.cpp
    TEST_NAME progressmodeltest
    LINK_LIBRARIES KF6::I18n Qt::Test Qt::Qml
    NAME_PREFIX "merkuro-mail-"
)
