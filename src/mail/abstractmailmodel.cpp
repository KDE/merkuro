// SPDX-FileCopyrightText: 2024 Carl Schwan <carlschwan@kde.org>
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "abstractmailmodel.h"

#include <Akonadi/DispatchModeAttribute>
#include <Akonadi/EntityTreeModel>
#include <Akonadi/Item>
#include <Akonadi/MessageStatus>
#include <KFormat>
#include <KLocalizedString>
#include <KMime/Message>
#include <QDate>
#include <QHash>
#include <QMap>
using namespace Qt::Literals::StringLiterals;
QString AbstractMailModel::formatDate(const QDateTime &dateTime)
{
    // The message list asks for the section of every message, and many share the same date
    static thread_local QHash<QDate, QString> cache;
    static thread_local QDate cacheDay;
    if (const auto today = QDate::currentDate(); cacheDay != today) {
        cache.clear();
        cacheDay = today;
    }

    const auto date = dateTime.date();
    auto it = cache.constFind(date);
    if (it == cache.cend()) {
        it = cache.insert(date, KFormat().formatRelativeDate(date, QLocale::LongFormat));
    }
    return *it;
}

QVariant AbstractMailModel::dataFromItem(const Akonadi::Item &item, int role) const
{
    if (role == Akonadi::EntityTreeModel::ItemRole) {
        return QVariant::fromValue(item);
    }
    if (!item.hasPayload<std::shared_ptr<KMime::Message>>()) {
        return {};
    }
    const std::shared_ptr<KMime::Message> mail = item.payload<std::shared_ptr<KMime::Message>>();

    // Static for speed reasons
    static const QString noSubject = i18nc("displayed as subject when the subject of a mail is empty", "No Subject");
    static const QString unknown(i18nc("displayed when a mail has unknown sender, receiver or date", "Unknown"));

    // NOTE: remember to update AkonadiBrowserSortModel::lessThan if you insert/move columns
    switch (role) {
    case TitleRole: {
        const auto subject = mail->subject(KMime::CreatePolicy::DontCreate);
        const auto title = subject ? subject->asUnicodeString() : QString();
        return title.isEmpty() ? noSubject : title;
    }
    case FromRole:
        if (mail->from()) {
            return mail->from()->asUnicodeString();
        } else {
            return QString();
        }
    case SenderRole:
        if (mail->sender()) {
            return mail->sender()->asUnicodeString();
        } else {
            return QString();
        }
    case ToRole:
        if (mail->to()) {
            return mail->to()->asUnicodeString();
        } else {
            return unknown;
        }
    case DateRole:
        if (mail->date()) {
            return formatDate(mail->date()->dateTime());
        } else {
            return QString();
        }
    case DateTimeRole:
        if (mail->date()) {
            return mail->date()->dateTime();
        } else {
            return QString();
        }
    case StatusRole: {
        Akonadi::MessageStatus status;
        status.setStatusFromFlags(item.flags());
        return QVariant::fromValue(status);
    }
    case ItemRole:
        return QVariant::fromValue(item);
    case DispatchModeRole:
        if (const auto attr = item.attribute<Akonadi::DispatchModeAttribute>()) {
            return QVariantMap{
                {u"automatic"_s, attr->dispatchMode() == Akonadi::DispatchModeAttribute::Automatic},
                {u"sendAfter"_s, attr->sendAfter()},
            };
        } else {
            return {};
        }
    case ThreadSectionDateRole:
        // Flat models, such as the search model, use the message date as their
        // section date. Threaded models replace this with the latest thread date.
        return dataFromItem(item, DateRole);
    case UnreadDescendantCountRole:
        return 0;
    case IsThreadRootRole:
        return true;
    case ThreadSendersRole:
        return QStringList{dataFromItem(item, FromRole).toString()};
    }

    return {};
}

QHash<int, QByteArray> AbstractMailModel::roleNames() const
{
    return {
        {TitleRole, "title"_ba},
        {DateRole, "date"_ba},
        {DateTimeRole, "datetime"_ba},
        {SenderRole, "sender"_ba},
        {FromRole, "from"_ba},
        {ToRole, "to"_ba},
        {StatusRole, "status"_ba},
        {FavoriteRole, "favorite"_ba},
        {TextColorRole, "textColor"_ba},
        {BackgroundColorRole, "backgroudColor"_ba},
        {ItemRole, "item"_ba},
        {DispatchModeRole, "dispatchMode"_ba},
        {ThreadSectionDateRole, "threadSectionDate"_ba},
        {UnreadDescendantCountRole, "unreadDescendantCount"_ba},
        {IsThreadRootRole, "isThreadRoot"_ba},
        {ThreadSendersRole, "threadSenders"_ba},
    };
}
