#include "common/protocol.hpp"

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <limits>
#include <type_traits>

using namespace Qt::StringLiterals;

namespace Upskale
{
namespace
{
// Reads typed fields from one JSON object and keeps the first problem it finds, so a
// message is checked field by field and rejected once at the end
class FieldReader
{
public:
    explicit FieldReader(QJsonObject object)
        : m_object(std::move(object))
    {
    }

    QString string(QLatin1StringView key)
    {
        const QJsonValue value = required(key);
        if (!value.isString()) {
            return fail<QString>(key, "a string"_L1);
        }
        return value.toString();
    }

    // A string that may also be null or absent
    std::optional<QString> optionalString(QLatin1StringView key)
    {
        const QJsonValue value = m_object.value(key);
        if (value.isUndefined() || value.isNull()) {
            return std::nullopt;
        }
        if (!value.isString()) {
            return fail<std::optional<QString>>(key, "a string or null"_L1);
        }
        return value.toString();
    }

    double number(QLatin1StringView key, std::optional<double> fallback = std::nullopt)
    {
        const QJsonValue value = withFallback(key, fallback.has_value());
        if (value.isUndefined()) {
            return fallback.value_or(0.0);
        }
        if (!value.isDouble() || !std::isfinite(value.toDouble())) {
            return fail<double>(key, "a finite number"_L1);
        }
        return value.toDouble();
    }

    int integer(QLatin1StringView key, std::optional<int> fallback = std::nullopt)
    {
        const QJsonValue value = withFallback(key, fallback.has_value());
        if (value.isUndefined()) {
            return fallback.value_or(0);
        }

        // JSON has one number type, so an integer is any whole number in range
        const double number = value.toDouble();
        if (!value.isDouble() || std::trunc(number) != number || number < std::numeric_limits<int>::min() || number > std::numeric_limits<int>::max()) {
            return fail<int>(key, "an integer"_L1);
        }
        return static_cast<int>(number);
    }

    bool boolean(QLatin1StringView key, std::optional<bool> fallback = std::nullopt)
    {
        const QJsonValue value = withFallback(key, fallback.has_value());
        if (value.isUndefined()) {
            return fallback.value_or(false);
        }
        if (!value.isBool()) {
            return fail<bool>(key, "a boolean"_L1);
        }
        return value.toBool();
    }

    QStringList strings(QLatin1StringView key, const std::optional<QStringList> &fallback = std::nullopt)
    {
        const QJsonValue value = withFallback(key, fallback.has_value());
        if (value.isUndefined()) {
            return fallback.value_or(QStringList());
        }
        if (!value.isArray()) {
            return fail<QStringList>(key, "a list of strings"_L1);
        }

        QStringList result;
        const QJsonArray array = value.toArray();
        for (const auto &item : array) {
            if (!item.isString()) {
                return fail<QStringList>(key, "a list of strings"_L1);
            }
            result.append(item.toString());
        }
        return result;
    }

    // Record a problem found outside the reader, such as a value out of range
    void reject(const QString &message)
    {
        if (!m_error) {
            m_error = message;
        }
    }

    // The first problem found while reading fields
    [[nodiscard]] const std::optional<QString> &firstError() const
    {
        return m_error;
    }

    // The first problem found, counting any field outside the ones the message may have
    [[nodiscard]] std::optional<QString> error(std::initializer_list<QLatin1StringView> fields) const
    {
        if (m_error) {
            return m_error;
        }
        for (auto it = m_object.constBegin(); it != m_object.constEnd(); ++it) {
            if (std::ranges::find(fields, it.key()) == fields.end()) {
                return u"Unknown field \"%1\""_s.arg(it.key());
            }
        }
        return std::nullopt;
    }

private:
    QJsonValue required(QLatin1StringView key)
    {
        const QJsonValue value = m_object.value(key);
        if (value.isUndefined()) {
            reject(u"Missing field \"%1\""_s.arg(key));
        }
        return value;
    }

    QJsonValue withFallback(QLatin1StringView key, bool hasFallback)
    {
        return hasFallback ? m_object.value(key) : required(key);
    }

    template<typename T>
    T fail(QLatin1StringView key, QLatin1StringView expected)
    {
        reject(u"Field \"%1\" must be %2"_s.arg(key, expected));
        return T{};
    }

    QJsonObject m_object;
    std::optional<QString> m_error;
};

std::expected<QJsonObject, QString> parseObject(QByteArrayView json)
{
    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(json.toByteArray(), &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        return std::unexpected(u"Invalid JSON: %1"_s.arg(parseError.errorString()));
    }
    if (!document.isObject()) {
        return std::unexpected(u"Expected a JSON object"_s);
    }
    return document.object();
}

QJsonObject toJson(const WorkerEvent &event)
{
    using namespace Events;

    // Field names match the Python worker, so either side can talk to the other
    return std::visit(
        [](const auto &value) -> QJsonObject {
            using T = std::decay_t<decltype(value)>;
            if constexpr (std::is_same_v<T, ModelReady>) {
                return {{u"event"_s, u"model_ready"_s}};
            } else if constexpr (std::is_same_v<T, RuntimeReady>) {
                return {
                    {u"event"_s, u"runtime_ready"_s},
                    {u"backend"_s, value.backend},
                    {u"gpu"_s, value.gpu},
                    {u"runtime_path"_s, value.runtimePath ? QJsonValue(*value.runtimePath) : QJsonValue(QJsonValue::Null)},
                };
            } else if constexpr (std::is_same_v<T, EngineReady>) {
                return {{u"event"_s, u"engine_ready"_s}, {u"backend"_s, value.backend}, {u"gpu"_s, value.gpu}};
            } else if constexpr (std::is_same_v<T, Status>) {
                return {{u"event"_s, u"status"_s}, {u"message"_s, value.message}};
            } else if constexpr (std::is_same_v<T, Started>) {
                return {{u"event"_s, u"started"_s}, {u"index"_s, value.index}, {u"source"_s, value.source}};
            } else if constexpr (std::is_same_v<T, Progress>) {
                return {{u"event"_s, u"progress"_s}, {u"index"_s, value.index}, {u"done"_s, value.done}, {u"total"_s, value.total}};
            } else if constexpr (std::is_same_v<T, Saved>) {
                return {
                    {u"event"_s, u"saved"_s},
                    {u"index"_s, value.index},
                    {u"source"_s, value.source},
                    {u"output"_s, value.output},
                    {u"output_scale"_s, value.outputScale},
                };
            } else if constexpr (std::is_same_v<T, ImageError>) {
                return {{u"event"_s, u"image_error"_s}, {u"index"_s, value.index}, {u"message"_s, value.message}};
            } else if constexpr (std::is_same_v<T, Error>) {
                return {{u"event"_s, u"error"_s}, {u"message"_s, value.message}};
            } else {
                static_assert(std::is_same_v<T, Complete>);
                return {{u"event"_s, u"complete"_s}, {u"succeeded"_s, value.succeeded}, {u"failed"_s, value.failed}};
            }
        },
        event);
}

// Read the fields of one event type, rejecting it if any are missing, wrong or unknown
template<typename Event>
std::expected<std::optional<WorkerEvent>, QString> readEvent(FieldReader &reader, std::initializer_list<QLatin1StringView> fields, Event (*read)(FieldReader &))
{
    Event event = read(reader);
    if (const auto error = reader.error(fields)) {
        return std::unexpected(*error);
    }
    return WorkerEvent{std::move(event)};
}
}

QString UpscaleRequest::stagingPath() const
{
    return QDir(outputDir).filePath(u".upskale-%1.tmp"_s.arg(jobId.toString(QUuid::WithoutBraces)));
}

QByteArray encodeRequest(const UpscaleRequest &request)
{
    const QJsonObject object{
        {u"images"_s, QJsonArray::fromStringList(request.images)},
        {u"output_dir"_s, request.outputDir},
        {u"output_scale"_s, request.outputScale},
        {u"tile_size"_s, request.tileSize},
        {u"padding"_s, request.padding},
        {u"allow_gpu"_s, request.allowGpu},
        {u"job_id"_s, request.jobId.toString(QUuid::WithoutBraces)},
        {u"sandbox_bookmarks"_s, QJsonArray::fromStringList(request.sandboxBookmarks)},
    };
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

std::expected<UpscaleRequest, QString> decodeRequest(const QByteArray &json)
{
    const auto object = parseObject(json);
    if (!object) {
        return std::unexpected(object.error());
    }

    FieldReader reader(*object);
    UpscaleRequest request;
    request.images = reader.strings("images"_L1);
    request.outputDir = reader.string("output_dir"_L1);
    request.outputScale = reader.number("output_scale"_L1, request.outputScale);
    request.tileSize = reader.integer("tile_size"_L1, request.tileSize);
    request.padding = reader.integer("padding"_L1, request.padding);
    request.allowGpu = reader.boolean("allow_gpu"_L1, request.allowGpu);
    request.sandboxBookmarks = reader.strings("sandbox_bookmarks"_L1, QStringList());

    if (const auto id = reader.optionalString("job_id"_L1)) {
        request.jobId = QUuid::fromString(*id);
        if (request.jobId.isNull()) {
            reader.reject(u"Field \"job_id\" must be a UUID"_s);
        }
    }

    if (request.images.isEmpty()) {
        reader.reject(u"A request needs at least one image"_s);
    }
    if (request.outputScale < minOutputScale || request.outputScale > maxOutputScale) {
        reader.reject(u"The output scale must be between %1 and %2"_s.arg(minOutputScale).arg(maxOutputScale));
    }
    if (request.tileSize < minTileSize || request.tileSize > maxTileSize) {
        reader.reject(u"The tile size must be between %1 and %2"_s.arg(minTileSize).arg(maxTileSize));
    }
    if (request.padding < 0 || request.padding > maxPadding) {
        reader.reject(u"The padding must be between 0 and %1"_s.arg(maxPadding));
    }

    const auto error =
        reader.error({"images"_L1, "output_dir"_L1, "output_scale"_L1, "tile_size"_L1, "padding"_L1, "allow_gpu"_L1, "job_id"_L1, "sandbox_bookmarks"_L1});
    if (error) {
        return std::unexpected(*error);
    }
    return request;
}

QByteArray encodeEvent(const WorkerEvent &event)
{
    return eventPrefix.toByteArray() + QJsonDocument(toJson(event)).toJson(QJsonDocument::Compact);
}

std::expected<std::optional<WorkerEvent>, QString> decodeEvent(QByteArrayView line)
{
    using namespace Events;

    if (!line.startsWith(eventPrefix)) {
        return std::nullopt;
    }

    const auto object = parseObject(line.sliced(eventPrefix.size()));
    if (!object) {
        return std::unexpected(object.error());
    }

    FieldReader reader(*object);
    const QString name = reader.string("event"_L1);

    if (name == "model_ready"_L1) {
        return readEvent<ModelReady>(reader, {"event"_L1}, [](FieldReader &) {
            return ModelReady{};
        });
    }
    if (name == "runtime_ready"_L1) {
        return readEvent<RuntimeReady>(reader, {"event"_L1, "backend"_L1, "gpu"_L1, "runtime_path"_L1}, [](FieldReader &r) {
            return RuntimeReady{.backend = r.string("backend"_L1), .gpu = r.boolean("gpu"_L1), .runtimePath = r.optionalString("runtime_path"_L1)};
        });
    }
    if (name == "engine_ready"_L1) {
        return readEvent<EngineReady>(reader, {"event"_L1, "backend"_L1, "gpu"_L1}, [](FieldReader &r) {
            return EngineReady{.backend = r.string("backend"_L1), .gpu = r.boolean("gpu"_L1)};
        });
    }
    if (name == "status"_L1) {
        return readEvent<Status>(reader, {"event"_L1, "message"_L1}, [](FieldReader &r) {
            return Status{.message = r.string("message"_L1)};
        });
    }
    if (name == "started"_L1) {
        return readEvent<Started>(reader, {"event"_L1, "index"_L1, "source"_L1}, [](FieldReader &r) {
            return Started{.index = r.integer("index"_L1), .source = r.string("source"_L1)};
        });
    }
    if (name == "progress"_L1) {
        return readEvent<Progress>(reader, {"event"_L1, "index"_L1, "done"_L1, "total"_L1}, [](FieldReader &r) {
            return Progress{.index = r.integer("index"_L1), .done = r.integer("done"_L1), .total = r.integer("total"_L1)};
        });
    }
    if (name == "saved"_L1) {
        return readEvent<Saved>(reader, {"event"_L1, "index"_L1, "source"_L1, "output"_L1, "output_scale"_L1}, [](FieldReader &r) {
            return Saved{
                .index = r.integer("index"_L1),
                .source = r.string("source"_L1),
                .output = r.string("output"_L1),
                .outputScale = r.number("output_scale"_L1),
            };
        });
    }
    if (name == "image_error"_L1) {
        return readEvent<ImageError>(reader, {"event"_L1, "index"_L1, "message"_L1}, [](FieldReader &r) {
            return ImageError{.index = r.integer("index"_L1), .message = r.string("message"_L1)};
        });
    }
    if (name == "error"_L1) {
        return readEvent<Error>(reader, {"event"_L1, "message"_L1}, [](FieldReader &r) {
            return Error{.message = r.string("message"_L1)};
        });
    }
    if (name == "complete"_L1) {
        return readEvent<Complete>(reader, {"event"_L1, "succeeded"_L1, "failed"_L1}, [](FieldReader &r) {
            return Complete{.succeeded = r.integer("succeeded"_L1), .failed = r.integer("failed"_L1)};
        });
    }

    if (const auto &error = reader.firstError()) {
        return std::unexpected(*error);
    }
    return std::unexpected(u"Unknown event \"%1\""_s.arg(name));
}
}
