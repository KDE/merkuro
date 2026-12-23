// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#pragma once

#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QUrl>

namespace KManageSieve
{
class SieveJob;
}

class SieveClient : public QObject
{
    Q_OBJECT

public:
    enum Command {
        List,
        Get,
        Put,
        Activate,
        Deactivate,
        Delete,
        Check,
    };

    explicit SieveClient(QObject *parent = nullptr);

    void execute(const QUrl &server, Command command, const QString &name = {}, const QString &script = {});
    void close();

    /*!
     * Returns the Sieve extensions announced by the server.
     */
    [[nodiscard]] QStringList extensions() const;

Q_SIGNALS:
    void completed(Command command, const QStringList &scripts, const QString &activeScript, const QString &script, const QString &warning);
    void failed(const QString &message);

private:
    void finish(bool success, const QStringList &scripts, const QString &activeScript, const QString &script);

    QPointer<KManageSieve::SieveJob> m_job;
    QStringList m_extensions;
    Command m_command = List;
};
