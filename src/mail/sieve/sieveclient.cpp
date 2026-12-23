// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "sieveclient.h"

#include <KLocalizedString>
#include <KManageSieve/SieveJob>

using namespace Qt::Literals::StringLiterals;
using KManageSieve::SieveJob;

SieveClient::SieveClient(QObject *parent)
    : QObject(parent)
{
}

void SieveClient::execute(const QUrl &server, Command command, const QString &name, const QString &script)
{
    Q_ASSERT(!m_job);
    const auto url = SieveJob::scriptUrl(server, name);
    m_command = command;
    switch (command) {
    case List:
        m_job = SieveJob::list(url);
        break;
    case Get:
        m_job = SieveJob::get(url);
        break;
    case Put:
        m_job = SieveJob::put(url, script, false, false);
        break;
    case Activate:
        m_job = SieveJob::activate(url);
        break;
    case Deactivate:
        m_job = SieveJob::deactivate(url);
        break;
    case Delete:
        m_job = SieveJob::del(url);
        break;
    case Check:
        m_job = SieveJob::check(url, script);
        break;
    }
    connect(m_job, &SieveJob::gotList, this, [this](SieveJob *, bool success, const QStringList &scripts, const QString &activeScript) {
        finish(success, scripts, activeScript, {});
    });
    connect(m_job, &SieveJob::gotScript, this, [this](SieveJob *, bool success, const QString &script) {
        finish(success, {}, {}, script);
    });
}

void SieveClient::close()
{
    if (m_job) {
        m_job->disconnect(this);
        m_job->kill();
        m_job = nullptr;
    }
}

QStringList SieveClient::extensions() const
{
    return m_extensions;
}

void SieveClient::finish(bool success, const QStringList &scripts, const QString &activeScript, const QString &script)
{
    const auto job = std::exchange(m_job, nullptr);
    if (success) {
        m_extensions = job->sieveCapabilities();
    }
    if (!success) {
        const auto message = job->errorString();
        Q_EMIT failed(message.isEmpty() ? i18n("The ManageSieve server rejected the command.") : message);
    } else if (m_command == Get && !job->fileExists()) {
        Q_EMIT failed(i18n("The script does not exist on the server anymore."));
    } else {
        Q_EMIT completed(m_command, scripts, activeScript, QString(script).replace(u"\r\n"_s, u"\n"_s), job->warningString());
    }
}

#include "moc_sieveclient.cpp"
