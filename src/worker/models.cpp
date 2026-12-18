#include "models.hpp"

#include "model_info.hpp"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QtEnvironmentVariables>

using namespace Qt::StringLiterals;

namespace Upskale
{
namespace
{
enum class FileCheck {
    Valid,
    Invalid,
    Unreadable,
};

// Where this build keeps the model, relative to the worker unless the environment says
QString modelDirectory()
{
    if (const QString configured = qEnvironmentVariable("UPSKALE_MODEL_DIR"); !configured.isEmpty()) {
        return configured;
    }

    const QDir executable(QCoreApplication::applicationDirPath());
#ifdef Q_OS_MACOS
    return executable.filePath(u"../Resources/models"_s);
#elifdef Q_OS_WIN
    return executable.filePath(u"models"_s);
#else
    return executable.filePath(u"../share/upskale/models"_s);
#endif
}

// Check a file's size, which is free and catches most damage, then its digest
FileCheck checkFile(const QString &path, std::int64_t size, QLatin1StringView sha256)
{
    QFile file(path);
    if (!file.exists() || file.size() != size) {
        return FileCheck::Invalid;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        return FileCheck::Unreadable;
    }

    QCryptographicHash digest(QCryptographicHash::Sha256);
    if (!digest.addData(&file)) {
        return FileCheck::Unreadable;
    }
    return QLatin1StringView(digest.result().toHex()) == sha256 ? FileCheck::Valid : FileCheck::Invalid;
}
}

std::expected<ModelPaths, QString> bundledModel()
{
    const QDir directory(modelDirectory());
    ModelPaths paths{
        .param = directory.filePath(ModelInfo::stem + u".param"_s),
        .weights = directory.filePath(ModelInfo::stem + u".bin"_s),
    };

    const FileCheck param = checkFile(paths.param, ModelInfo::paramSize, ModelInfo::paramSha256);
    const FileCheck weights = checkFile(paths.weights, ModelInfo::weightsSize, ModelInfo::weightsSha256);

    if (param == FileCheck::Unreadable || weights == FileCheck::Unreadable) {
        return std::unexpected(QCoreApplication::translate("Upskale", "Could not read the bundled enhancement model."));
    }
    if (param != FileCheck::Valid || weights != FileCheck::Valid) {
        return std::unexpected(QCoreApplication::translate("Upskale", "The bundled enhancement model is damaged. Reinstall Upskale."));
    }
    return paths;
}
}
