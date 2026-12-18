#pragma once

#include <QCoreApplication>
#include <QString>

namespace Upskale
{
// Translate user-facing text outside a QObject, in the one context the app shares
[[nodiscard]] inline QString translate(const char *source)
{
    return QCoreApplication::translate("Upskale", source);
}
}
