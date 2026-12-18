#include "common/protocol.hpp"

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>

#include <QSet>

#include <cmath>
#include <limits>
#include <tuple>
#include <type_traits>
#include <utility>

using namespace Qt::StringLiterals;

namespace Upskale
{
namespace
{
// Reads typed fields from one JSON object and keeps the first problem it finds, so a
// message is checked field by field and rejected once at the end. Every key it reads
// is allowed, and any other key in the object is an unknown field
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
        const QJsonValue value = lookup(key);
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

    // The first problem found, counting any field that was never read
    [[nodiscard]] std::optional<QString> error() const
    {
        if (m_error) {
            return m_error;
        }
        for (auto it = m_object.constBegin(); it != m_object.constEnd(); ++it) {
            if (!m_read.contains(it.key())) {
                return u"Unknown field \"%1\""_s.arg(it.key());
            }
        }
        return std::nullopt;
    }

private:
    QJsonValue lookup(QLatin1StringView key)
    {
        m_read.insert(key);
        return m_object.value(key);
    }

    QJsonValue required(QLatin1StringView key)
    {
        const QJsonValue value = lookup(key);
        if (value.isUndefined()) {
            reject(u"Missing field \"%1\""_s.arg(key));
        }
        return value;
    }

    QJsonValue withFallback(QLatin1StringView key, bool hasFallback)
    {
        return hasFallback ? lookup(key) : required(key);
    }

    template<typename T>
    T fail(QLatin1StringView key, QLatin1StringView expected)
    {
        reject(u"Field \"%1\" must be %2"_s.arg(key, expected));
        return T{};
    }

    QJsonObject m_object;
    QSet<QString> m_read;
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

// One field of an event: its JSON key and the member that holds it
template<typename Event, typename Value>
struct Field {
    QLatin1StringView key;
    Value Event::*member;
};

// Each event's name on the wire and its fields, from which it is read and written
template<typename Event>
struct EventTraits;

template<>
struct EventTraits<Events::ModelReady> {
    static constexpr auto name = "model_ready"_L1;
    static constexpr std::tuple<> fields{};
};

template<>
struct EventTraits<Events::RuntimeReady> {
    static constexpr auto name = "runtime_ready"_L1;
    static constexpr std::tuple fields{
        Field{.key = "backend"_L1, .member = &Events::RuntimeReady::backend},
        Field{.key = "gpu"_L1, .member = &Events::RuntimeReady::gpu},
        Field{.key = "runtime_path"_L1, .member = &Events::RuntimeReady::runtimePath},
    };
};

template<>
struct EventTraits<Events::EngineReady> {
    static constexpr auto name = "engine_ready"_L1;
    static constexpr std::tuple fields{
        Field{.key = "backend"_L1, .member = &Events::EngineReady::backend},
        Field{.key = "gpu"_L1, .member = &Events::EngineReady::gpu},
    };
};

template<>
struct EventTraits<Events::Status> {
    static constexpr auto name = "status"_L1;
    static constexpr std::tuple fields{
        Field{.key = "message"_L1, .member = &Events::Status::message},
    };
};

template<>
struct EventTraits<Events::Started> {
    static constexpr auto name = "started"_L1;
    static constexpr std::tuple fields{
        Field{.key = "index"_L1, .member = &Events::Started::index},
        Field{.key = "source"_L1, .member = &Events::Started::source},
    };
};

template<>
struct EventTraits<Events::Progress> {
    static constexpr auto name = "progress"_L1;
    static constexpr std::tuple fields{
        Field{.key = "index"_L1, .member = &Events::Progress::index},
        Field{.key = "done"_L1, .member = &Events::Progress::done},
        Field{.key = "total"_L1, .member = &Events::Progress::total},
    };
};

template<>
struct EventTraits<Events::Saved> {
    static constexpr auto name = "saved"_L1;
    static constexpr std::tuple fields{
        Field{.key = "index"_L1, .member = &Events::Saved::index},
        Field{.key = "source"_L1, .member = &Events::Saved::source},
        Field{.key = "output"_L1, .member = &Events::Saved::output},
        Field{.key = "output_scale"_L1, .member = &Events::Saved::outputScale},
    };
};

template<>
struct EventTraits<Events::ImageError> {
    static constexpr auto name = "image_error"_L1;
    static constexpr std::tuple fields{
        Field{.key = "index"_L1, .member = &Events::ImageError::index},
        Field{.key = "message"_L1, .member = &Events::ImageError::message},
    };
};

template<>
struct EventTraits<Events::Error> {
    static constexpr auto name = "error"_L1;
    static constexpr std::tuple fields{
        Field{.key = "message"_L1, .member = &Events::Error::message},
    };
};

template<>
struct EventTraits<Events::Complete> {
    static constexpr auto name = "complete"_L1;
    static constexpr std::tuple fields{
        Field{.key = "succeeded"_L1, .member = &Events::Complete::succeeded},
        Field{.key = "failed"_L1, .member = &Events::Complete::failed},
    };
};

// Read one field with the reader method for its type
void readField(FieldReader &reader, QLatin1StringView key, QString &value)
{
    value = reader.string(key);
}

void readField(FieldReader &reader, QLatin1StringView key, std::optional<QString> &value)
{
    value = reader.optionalString(key);
}

void readField(FieldReader &reader, QLatin1StringView key, int &value)
{
    value = reader.integer(key);
}

void readField(FieldReader &reader, QLatin1StringView key, double &value)
{
    value = reader.number(key);
}

void readField(FieldReader &reader, QLatin1StringView key, bool &value)
{
    value = reader.boolean(key);
}

// An absent optional string is written as null
template<typename Value>
QJsonValue toJsonValue(const Value &value)
{
    return QJsonValue(value);
}

QJsonValue toJsonValue(const std::optional<QString> &value)
{
    return value ? QJsonValue(*value) : QJsonValue(QJsonValue::Null);
}

template<typename Event>
QJsonObject toJson(const Event &event)
{
    QJsonObject object{{u"event"_s, EventTraits<Event>::name}};
    std::apply(
        [&](const auto &...field) {
            (object.insert(field.key, toJsonValue(event.*field.member)), ...);
        },
        EventTraits<Event>::fields);
    return object;
}

// Read the fields of one event type in order, rejecting it if any are missing, wrong
// or unknown
template<typename Event>
std::expected<WorkerEvent, QString> readEvent(FieldReader &reader)
{
    Event event{};
    std::apply(
        [&](const auto &...field) {
            (readField(reader, field.key, event.*field.member), ...);
        },
        EventTraits<Event>::fields);
    if (const auto error = reader.error()) {
        return std::unexpected(*error);
    }
    return WorkerEvent{std::move(event)};
}

// Read the event whose name matches, searching the variant's alternatives in order
template<std::size_t... Index>
std::optional<std::expected<WorkerEvent, QString>> readNamedEvent(FieldReader &reader, const QString &name, std::index_sequence<Index...> /*alternatives*/)
{
    std::optional<std::expected<WorkerEvent, QString>> result;
    const auto tryEvent = [&]<typename Event>(std::type_identity<Event> /*type*/) {
        if (name == EventTraits<Event>::name) {
            result = readEvent<Event>(reader);
            return true;
        }
        return false;
    };
    (tryEvent(std::type_identity<std::variant_alternative_t<Index, WorkerEvent>>{}) || ...);
    return result;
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

    if (const auto error = reader.error()) {
        return std::unexpected(*error);
    }
    return request;
}

QByteArray encodeEvent(const WorkerEvent &event)
{
    const QJsonObject object = std::visit(
        [](const auto &value) {
            return toJson(value);
        },
        event);
    return eventPrefix.toByteArray() + QJsonDocument(object).toJson(QJsonDocument::Compact);
}

std::expected<std::optional<WorkerEvent>, QString> decodeEvent(QByteArrayView line)
{
    if (!line.startsWith(eventPrefix)) {
        return std::nullopt;
    }

    const auto object = parseObject(line.sliced(eventPrefix.size()));
    if (!object) {
        return std::unexpected(object.error());
    }

    FieldReader reader(*object);
    const QString name = reader.string("event"_L1);
    if (auto event = readNamedEvent(reader, name, std::make_index_sequence<std::variant_size_v<WorkerEvent>>())) {
        if (!*event) {
            return std::unexpected(event->error());
        }
        return std::move(**event);
    }

    if (const auto &error = reader.firstError()) {
        return std::unexpected(*error);
    }
    return std::unexpected(u"Unknown event \"%1\""_s.arg(name));
}
}
