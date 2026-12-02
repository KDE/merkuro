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
/**
 * How messages are threaded in the Model.
 */
enum class Threading {
    NoThreading, ///< Perform no threading at all
    PerfectReferencesAndSubject, ///< Thread by "In-Reply-To", then "References", then by matching subjects
};
} // namespace MessageList
