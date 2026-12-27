#include "file_transfer.hpp"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QLoggingCategory>
#include <QVariantMap>

using namespace Qt::StringLiterals;

namespace Upskale
{
namespace
{
Q_LOGGING_CATEGORY(lcFileTransfer, "upskale.file_transfer")

// The source ends the transfer once the drop returns, so the answer cannot wait long
constexpr int retrieveTimeoutMs = 5000;
}

QStringList retrieveFiles(const QString &key)
{
    if (key.isEmpty()) {
        return {};
    }

    QDBusMessage message = QDBusMessage::createMethodCall(u"org.freedesktop.portal.Documents"_s,
                                                          u"/org/freedesktop/portal/documents"_s,
                                                          u"org.freedesktop.portal.FileTransfer"_s,
                                                          u"RetrieveFiles"_s);
    message << key << QVariantMap();
    const QDBusMessage reply = QDBusConnection::sessionBus().call(message, QDBus::Block, retrieveTimeoutMs);

    if (reply.type() == QDBusMessage::ErrorMessage) {
        qCWarning(lcFileTransfer).noquote() << "Could not retrieve dropped files:" << reply.errorMessage();
        return {};
    }
    return reply.arguments().isEmpty() ? QStringList() : reply.arguments().constFirst().toStringList();
}
}
