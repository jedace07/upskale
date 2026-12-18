#pragma once

#include <QByteArray>
#include <QByteArrayView>
#include <QString>
#include <QStringList>
#include <QUuid>

#include <expected>
#include <optional>
#include <variant>

// The protocol between the desktop app and the inference worker. The app writes one
// request as JSON to the worker's stdin, and the worker writes one JSON event per line
// to stdout. Native code may write to the same stream, so each event line starts with
// eventPrefix and every other line is diagnostic output
namespace Upskale
{
inline constexpr QByteArrayView eventPrefix{"@upskale@"};

// Limits on a request, which the interface's choices stay within
inline constexpr double minOutputScale = 0.1;
inline constexpr double maxOutputScale = 4.0;
inline constexpr int minTileSize = 16;
inline constexpr int maxTileSize = 1024;
inline constexpr int maxPadding = 128;

// An immutable batch request crossing the process boundary
struct UpscaleRequest {
    QStringList images;
    QString outputDir;
    double outputScale = 4.0;
    int tileSize = 128;
    int padding = 16;
    bool allowGpu = true;
    QUuid jobId = QUuid::createUuid();
    QStringList sandboxBookmarks;

    // The single scratch output owned by this batch
    [[nodiscard]] QString stagingPath() const;
};

[[nodiscard]] QByteArray encodeRequest(const UpscaleRequest &request);

// Parse and validate a request, rejecting unknown fields and out-of-range values
[[nodiscard]] std::expected<UpscaleRequest, QString> decodeRequest(const QByteArray &json);

namespace Events
{
// The default model is installed and verified
struct ModelReady { };

// Result of probing the runtime: the backend batches will start on
struct RuntimeReady {
    QString backend;
    bool gpu = false;
    std::optional<QString> runtimePath;
};

// A batch loaded the model on this backend, sent again if it moves to the CPU
struct EngineReady {
    QString backend;
    bool gpu = false;
};

// A user-facing status message
struct Status {
    QString message;
};

// Processing of one queued image has begun
struct Started {
    int index = 0;
    QString source;
};

// Tile progress within one image
struct Progress {
    int index = 0;
    int done = 0;
    int total = 0;
};

// One image was written to the output folder
struct Saved {
    int index = 0;
    QString source;
    QString output;
    double outputScale = 0.0;
};

// One image failed; the rest of the batch continues
struct ImageError {
    int index = 0;
    QString message;
};

// The worker failed as a whole
struct Error {
    QString message;
};

// The batch finished
struct Complete {
    int succeeded = 0;
    int failed = 0;
};
}

using WorkerEvent = std::variant<Events::ModelReady,
                                 Events::RuntimeReady,
                                 Events::EngineReady,
                                 Events::Status,
                                 Events::Started,
                                 Events::Progress,
                                 Events::Saved,
                                 Events::ImageError,
                                 Events::Error,
                                 Events::Complete>;

// Serialize an event as one protocol line, without the trailing newline
[[nodiscard]] QByteArray encodeEvent(const WorkerEvent &event);

// Parse a protocol line: no event for ordinary output, or an error for a line that
// carries the prefix but is not a valid event
[[nodiscard]] std::expected<std::optional<WorkerEvent>, QString> decodeEvent(QByteArrayView line);
}
