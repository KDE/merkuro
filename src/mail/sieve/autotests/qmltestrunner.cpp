// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include <KLocalizedQmlContext>
#include <KLocalizedString>
#include <QQmlEngine>
#include <QtQml/QQmlExtensionPlugin>
#include <QtQuickTest/quicktest.h>

Q_IMPORT_QML_PLUGIN(org_kde_merkuro_mail_sievePlugin)
Q_IMPORT_QML_PLUGIN(org_kde_merkuro_mail_settingsPlugin)
Q_IMPORT_QML_PLUGIN(org_kde_merkuro_mailPlugin)

class SieveQmlTestSetup : public QObject
{
    Q_OBJECT

public Q_SLOTS:
    void applicationAvailable()
    {
        qputenv("AKONADI_INSTANCE", "merkuro-sieve-qml-test");
        KLocalizedString::setApplicationDomain("merkuro");
    }

    void qmlEngineAvailable(QQmlEngine *engine)
    {
        KLocalization::setupLocalizedContext(engine);
    }
};

QUICK_TEST_MAIN_WITH_SETUP(SieveQmlTest, SieveQmlTestSetup)

#include "qmltestrunner.moc"
