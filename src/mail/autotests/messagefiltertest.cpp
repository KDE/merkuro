// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "../messagefilter.h"

#include <KMime/Message>
#include <QTest>

using namespace Qt::StringLiterals;

class MessageFilterTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void properties_data();
    void properties();
};

void MessageFilterTest::properties_data()
{
    QTest::addColumn<QByteArray>("headers");
    QTest::addColumn<QString>("sender");
    QTest::addColumn<QString>("mailingList");
    QTest::addColumn<QString>("subject");

    QTest::newRow("person") << "From: Alice <alice@example.com>\nSubject: Re: Fwd: Lunch\n"_ba << u"alice@example.com"_s << QString() << u"Lunch"_s;
    QTest::newRow("list") << "From: bob@example.com\nList-Id: The \"dev\" list <dev.example.com>\nSubject: Release\n"_ba << u"bob@example.com"_s
                          << u"dev.example.com"_s << u"Release"_s;
    QTest::newRow("list without brackets") << "List-Id: dev.example.com\n"_ba << QString() << u"dev.example.com"_s << QString();
    QTest::newRow("no headers") << "X-Test: 1\n"_ba << QString() << QString() << QString();
}

void MessageFilterTest::properties()
{
    QFETCH(QByteArray, headers);
    QFETCH(QString, sender);
    QFETCH(QString, mailingList);
    QFETCH(QString, subject);

    auto message = std::make_shared<KMime::Message>();
    message->setContent(headers + "\nHello\n");
    message->parse();
    Akonadi::Item item;
    item.setMimeType(KMime::Message::mimeType());
    item.setPayload(message);

    MessageFilter filter;
    filter.setItem(item);
    QCOMPARE(filter.sender(), sender);
    QCOMPARE(filter.mailingList(), mailingList);
    QCOMPARE(filter.subject(), subject);
    QCOMPARE(filter.account(), QString());

    filter.setItem({});
    QCOMPARE(filter.sender(), QString());
}

QTEST_GUILESS_MAIN(MessageFilterTest)

#include "messagefiltertest.moc"
