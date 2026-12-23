// SPDX-FileCopyrightText: 2009 Tobias Koenig <tokoe@kde.org>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "contactmetadata.h"

#include "attributes/contactmetadataattribute_p.h"

#include <Akonadi/Item>

using namespace Akonadi;
using namespace Qt::Literals::StringLiterals;
ContactMetaData::ContactMetaData() = default;

ContactMetaData::~ContactMetaData() = default;

void ContactMetaData::load(const Akonadi::Item &contact)
{
    ContactMetaDataAttribute metadataAttribute;
    // Akonadi Contacts can provide its own implementation of this attribute.
    if (const auto *attribute = contact.attribute(metadataAttribute.type())) {
        metadataAttribute.deserialize(attribute->serialized());
    }
    loadMetaData(metadataAttribute.metaData());
}

void ContactMetaData::store(Akonadi::Item &contact)
{
    auto attribute = new ContactMetaDataAttribute;
    attribute->setMetaData(storeMetaData());
    contact.addAttribute(attribute);
}

void ContactMetaData::loadMetaData(const QVariantMap &metaData)
{
    m_displayNameMode = metaData.value(u"DisplayNameMode"_s, -1).toInt();

    m_customFieldDescriptions = metaData.value(u"CustomFieldDescriptions"_s).toList();
}

QVariantMap ContactMetaData::storeMetaData() const
{
    QVariantMap metaData;
    if (m_displayNameMode != -1) {
        metaData.insert(u"DisplayNameMode"_s, QVariant(m_displayNameMode));
    }

    if (!m_customFieldDescriptions.isEmpty()) {
        metaData.insert(u"CustomFieldDescriptions"_s, m_customFieldDescriptions);
    }
    return metaData;
}

void ContactMetaData::setDisplayNameMode(int mode)
{
    m_displayNameMode = mode;
}

int ContactMetaData::displayNameMode() const
{
    return m_displayNameMode;
}

void ContactMetaData::setCustomFieldDescriptions(const QVariantList &descriptions)
{
    m_customFieldDescriptions = descriptions;
}

QVariantList ContactMetaData::customFieldDescriptions() const
{
    return m_customFieldDescriptions;
}
