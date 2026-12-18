#pragma once

#include <QLatin1StringView>
#include <QString>
#include <QStringList>

// Recovers files dropped into the Flatpak through the file transfer portal. Inside a
// sandbox Qt asks the portal for the files behind a drop's transfer key, and when that
// fails, as it does with Dolphin, Qt replaces the dropped URLs with the bare key
namespace Upskale
{
// Where a drop carries the portal's transfer key, readable from QML
inline constexpr QLatin1StringView transferFormat{"application/vnd.portal.filetransfer"};

// Ask the document portal for the files behind a transfer key, or return none. Call
// this from the drop handler itself, since the transfer is invalid afterwards
[[nodiscard]] QStringList retrieveFiles(const QString &key);
}
