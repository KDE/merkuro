// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "../composerhelper.h"

#include <QStandardPaths>
#include <QTest>

using namespace Qt::Literals::StringLiterals;

class ComposerHelperTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
    }

    void replyRecipients()
    {
        KMime::Message message;
        message.setContent(
            "From: Author <author@example.org>\n"
            "Reply-To: Replies <reply@example.org>\n"
            "To: Me <me@example.org>, Other <other@example.org>\n"
            "Cc: Other <other@example.org>, Third <third@example.org>\n"
            "Bcc: hidden@example.org\n"
            "Subject: A topic\n\nHello\n");
        message.parse();
        const auto single = ComposerHelper::reply(message, {u"me@example.org"_s}, false);
        QVERIFY(single.error.isEmpty());
        QCOMPARE(single.to, u"Replies <reply@example.org>"_s);
        QVERIFY(single.cc.isEmpty());
        QCOMPARE(single.subject, u"Re: A topic"_s);
        QVERIFY(single.body.contains(u"> Hello"_s));

        const auto all = ComposerHelper::reply(message, {u"ME@example.org"_s}, true);
        QCOMPARE(all.to, single.to);
        QCOMPARE(all.cc, u"Other <other@example.org>, Third <third@example.org>"_s);
        QVERIFY(!all.body.contains(u"hidden@example.org"_s));
    }

    void replyToSentMessage()
    {
        KMime::Message message;
        message.setContent("From: me@example.org\nTo: other@example.org\nSubject: Re: A topic\n\nHello\n");
        message.parse();
        const auto reply = ComposerHelper::reply(message, {u"me@example.org"_s}, false);
        QCOMPARE(reply.to, u"other@example.org"_s);
        QCOMPARE(reply.subject, u"Re: A topic"_s);
    }

    void multipartAlternative()
    {
        KMime::Message message;
        message.setContent(
            "From: author@example.org\nSubject: Alternative\n"
            "Content-Type: multipart/mixed; boundary=mixed\n\n"
            "--mixed\nContent-Type: multipart/alternative; boundary=alternative\n\n"
            "--alternative\nContent-Type: text/plain; charset=utf-8\n\nPlain body\n"
            "--alternative\nContent-Type: text/html; charset=utf-8\n\n<p>HTML body</p>\n"
            "--alternative--\n"
            "--mixed\nContent-Type: text/plain\nContent-Disposition: attachment; filename=secret.txt\n\nAttachment text\n"
            "--mixed--\n");
        message.parse();
        const auto reply = ComposerHelper::reply(message, {}, false);
        QVERIFY(reply.error.isEmpty());
        QVERIFY(reply.body.contains(u"> Plain body"_s));
        QVERIFY(!reply.body.contains(u"HTML body"_s));
        QVERIFY(!reply.body.contains(u"Attachment text"_s));
    }

    void htmlBodyText()
    {
        KMime::Message message;
        message.setContent(
            "From: author@example.org\nSubject: HTML\n"
            "Content-Type: text/html; charset=utf-8\n\n<p>Hello <b>world</b></p>\n");
        message.parse();

        QString error;
        QCOMPARE(ComposerHelper::bodyText(message, error).trimmed(), u"Hello world"_s);
        QVERIFY(error.isEmpty());
    }

    void htmlForward()
    {
        KMime::Message message;
        message.setContent(
            "From: author@example.org\nTo: reader@example.org\n"
            "Cc: copied@example.org\nBcc: hidden@example.org\nSubject: HTML\n"
            "Content-Type: text/html; charset=utf-8\n\n<p>Hello <b>world</b></p>\n");
        message.parse();
        const auto forward = ComposerHelper::forward(message);
        QVERIFY(forward.error.isEmpty());
        QVERIFY(forward.to.isEmpty());
        QVERIFY(forward.cc.isEmpty());
        QCOMPARE(forward.subject, u"Fwd: HTML"_s);
        QVERIFY(forward.body.contains(u"Hello world"_s));
        QVERIFY(forward.body.contains(u"author@example.org"_s));
        QVERIFY(forward.body.contains(u"copied@example.org"_s));
        QVERIFY(!forward.body.contains(u"hidden@example.org"_s));
        QVERIFY(!forward.body.contains(u"<b>"_s));
    }
};

QTEST_MAIN(ComposerHelperTest)
#include "composerhelpertest.moc"
