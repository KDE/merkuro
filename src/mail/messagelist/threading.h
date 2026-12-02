/******************************************************************************
 *
 *  SPDX-FileCopyrightText: 2008 Szymon Tomasz Stefanek <pragma@kvirc.net>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *******************************************************************************/

#pragma once

namespace MessageList
{
/*!
 * \value NoThreading
 * \value PerfectReferencesAndSubject By In-Reply-To, then References, then subject
 */
enum class Threading {
    NoThreading,
    PerfectReferencesAndSubject,
};
} // namespace MessageList
