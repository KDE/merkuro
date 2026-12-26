// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "../sieveclient.h"

#include <KLocalizedString>
#include <QHostAddress>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>
#include <QUrl>

using namespace Qt::Literals::StringLiterals;

class SieveClientTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void scriptLifecycle();
    void tlsRequired();
    void missingScript();
};

void SieveClientTest::initTestCase()
{
    KLocalizedString::setApplicationDomain("merkuro");
}

void SieveClientTest::scriptLifecycle()
{
    QTcpServer server;
    QVERIFY2(server.listen(QHostAddress::LocalHost), qPrintable(server.errorString()));
    QUrl address(u"sieve://test:password@127.0.0.1?x-allow-unencrypted=true&x-mech=PLAIN"_s);
    address.setPort(server.serverPort());

    SieveClient client;
    QStringList names;
    QString active;
    QString contents;
    int completions = 0;
    connect(&client, &SieveClient::completed, this, [&](SieveClient::Command, const QStringList &scripts, const QString &activeName, const QString &script) {
        ++completions;
        names = scripts;
        active = activeName;
        contents = script;
    });
    QSignalSpy failure(&client, &SieveClient::failed);

    QTcpSocket *socket = nullptr;
    QList<QByteArray> requests;
    QByteArray stored = "keep;\r\n";
    qsizetype literalLength = 0;
    bool saving = false;
    connect(&server, &QTcpServer::newConnection, this, [&] {
        socket = server.nextPendingConnection();
        socket->write("\"IMPLEMENTATION\" \"Test\"\r\n\"VERSION\" \"1.0\"\r\n\"SASL\" \"PLAIN\"\r\n\"SIEVE\" \"\"\r\nOK\r\n");
        connect(socket, &QTcpSocket::readyRead, this, [&] {
            while (true) {
                if (literalLength > 0) {
                    if (socket->bytesAvailable() < literalLength + 2) {
                        return;
                    }
                    const auto script = socket->read(literalLength);
                    QCOMPARE(socket->read(2), QByteArray("\r\n"));
                    if (saving) {
                        stored = script;
                    }
                    literalLength = 0;
                    socket->write("OK\r\n");
                }
                if (!socket->canReadLine()) {
                    return;
                }
                const auto line = socket->readLine().trimmed();
                requests.append(line);
                if (line.startsWith("AUTHENTICATE \"PLAIN\"")) {
                    socket->write("OK\r\n");
                } else if (line == "LISTSCRIPTS") {
                    socket->write("{7}\r\nfilters ACTIVE\r\n\"other\\\" name\"\r\nOK\r\n");
                } else if (line == "GETSCRIPT \"filters\"") {
                    socket->write('{' + QByteArray::number(stored.size()) + "}\r\n" + stored + "\r\nOK\r\n");
                } else if (line.startsWith("CHECKSCRIPT {") || line.startsWith("PUTSCRIPT \"filters\" {")) {
                    saving = line.startsWith("PUTSCRIPT");
                    literalLength = line.mid(line.indexOf('{') + 1).chopped(2).toLongLong();
                    QVERIFY(literalLength > 0);
                } else {
                    socket->write("NO \"Unexpected command\"\r\n");
                }
            }
        });
    });

    client.execute(address, SieveClient::List);
    QTRY_COMPARE_WITH_TIMEOUT(completions, 1, 5000);
    QCOMPARE(names, QStringList({u"filters"_s, u"other\" name"_s}));
    QCOMPARE(active, u"filters"_s);

    client.execute(address, SieveClient::Get, u"filters"_s);
    QTRY_COMPARE(completions, 2);
    QCOMPARE(contents, u"keep;\n"_s);

    client.execute(address, SieveClient::Check, {}, u"discard;\n"_s);
    QTRY_COMPARE(completions, 3);
    QCOMPARE(stored, QByteArray("keep;\r\n"));

    client.execute(address, SieveClient::Put, u"filters"_s, u"discard;\n"_s);
    QTRY_COMPARE(completions, 4);
    QCOMPARE(stored, QByteArray("discard;\r\n"));
    QCOMPARE(requests.sliced(1),
             (QList<QByteArray>{"LISTSCRIPTS", "LISTSCRIPTS", "GETSCRIPT \"filters\"", "CHECKSCRIPT {10+}", "PUTSCRIPT \"filters\" {10+}"}));
    QCOMPARE(failure.size(), 0);
}

void SieveClientTest::tlsRequired()
{
    QTcpServer server;
    QVERIFY2(server.listen(QHostAddress::LocalHost), qPrintable(server.errorString()));
    QUrl address(u"sieve://test:password@127.0.0.1"_s);
    address.setPort(server.serverPort());
    QByteArray requests;
    connect(&server, &QTcpServer::newConnection, this, [&] {
        const auto socket = server.nextPendingConnection();
        connect(socket, &QTcpSocket::readyRead, this, [&, socket] {
            requests += socket->readAll();
        });
        socket->write("\"SASL\" \"PLAIN\"\r\nOK\r\n");
    });
    SieveClient client;
    QSignalSpy failure(&client, &SieveClient::failed);
    client.execute(address, SieveClient::List);
    QTRY_COMPARE_WITH_TIMEOUT(failure.size(), 1, 5000);
    QVERIFY(failure.first().first().toString().contains(u"TLS"_s));
    // The credentials must not be sent.
    QTRY_COMPARE(requests, "LOGOUT\r\n");
}

void SieveClientTest::missingScript()
{
    QTcpServer server;
    QVERIFY2(server.listen(QHostAddress::LocalHost), qPrintable(server.errorString()));
    QUrl address(u"sieve://test:password@127.0.0.1?x-allow-unencrypted=true&x-mech=PLAIN"_s);
    address.setPort(server.serverPort());
    connect(&server, &QTcpServer::newConnection, this, [&] {
        const auto socket = server.nextPendingConnection();
        connect(socket, &QTcpSocket::readyRead, this, [socket] {
            while (socket->canReadLine()) {
                socket->readLine();
                socket->write("OK\r\n");
            }
        });
        socket->write("\"SASL\" \"PLAIN\"\r\nOK\r\n");
    });
    SieveClient client;
    QSignalSpy completed(&client, &SieveClient::completed);
    QSignalSpy failure(&client, &SieveClient::failed);
    client.execute(address, SieveClient::Get, u"filters"_s);
    QTRY_COMPARE_WITH_TIMEOUT(failure.size(), 1, 5000);
    QCOMPARE(completed.size(), 0);
}

QTEST_GUILESS_MAIN(SieveClientTest)

#include "sieveclienttest.moc"
