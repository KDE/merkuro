// SPDX-FileCopyrightText: 2026 Till Adam <till.adam@kdab.com>
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "../contactmetadata.h"

#include <Akonadi/Item>
#include <QTest>

using namespace Qt::Literals::StringLiterals;

class ContactMetaDataTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void keepsCustomFieldDescriptions()
    {
        const QVariantList descriptions{QVariantMap{{u"key"_s, u"nickname"_s}, {u"title"_s, u"Nickname"_s}, {u"type"_s, u"text"_s}}};

        ContactMetaData metaData;
        metaData.loadMetaData({{u"CustomFieldDescriptions"_s, descriptions}});

        QCOMPARE(metaData.storeMetaData().value(u"CustomFieldDescriptions"_s).toList(), descriptions);
    }

    void loadForgetsThePreviousContact()
    {
        const QVariantList descriptions{QVariantMap{{u"key"_s, u"nickname"_s}}};
        Akonadi::Item contact;
        ContactMetaData stored;
        stored.setDisplayNameMode(2);
        stored.setCustomFieldDescriptions(descriptions);
        stored.store(contact);

        ContactMetaData metaData;
        metaData.load(contact);
        QCOMPARE(metaData.displayNameMode(), 2);
        QCOMPARE(metaData.customFieldDescriptions(), descriptions);

        metaData.load(Akonadi::Item());
        QCOMPARE(metaData.displayNameMode(), -1);
        QVERIFY(metaData.customFieldDescriptions().isEmpty());
    }

    void storesNoEmptyCustomFieldDescriptions()
    {
        const ContactMetaData metaData;

        QVERIFY(!metaData.storeMetaData().contains(u"CustomFieldDescriptions"_s));
    }
};

QTEST_GUILESS_MAIN(ContactMetaDataTest)
#include "contactmetadatatest.moc"
