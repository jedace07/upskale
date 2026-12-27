#include "common/exif.hpp"
#include "common/protocol.hpp"

#include <QImage>
#include <QObject>
#include <QTest>

using namespace Qt::StringLiterals;

namespace Upskale
{
class CommonTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void requestRoundTrip()
    {
        UpscaleRequest request;
        request.images = {u"/tmp/first.png"_s, u"/tmp/second.jpg"_s};
        request.outputDir = u"/tmp/out"_s;
        request.outputScale = 2.5;
        request.tileSize = 256;
        request.padding = 32;
        request.allowGpu = false;

        const auto decoded = decodeRequest(encodeRequest(request));
        QVERIFY2(decoded.has_value(), qPrintable(decoded.error_or(QString())));
        QCOMPARE(decoded->images, request.images);
        QCOMPARE(decoded->outputDir, request.outputDir);
        QCOMPARE(decoded->outputScale, request.outputScale);
        QCOMPARE(decoded->tileSize, request.tileSize);
        QCOMPARE(decoded->padding, request.padding);
        QCOMPARE(decoded->allowGpu, request.allowGpu);
        QCOMPARE(decoded->jobId, request.jobId);
    }

    void requestValidationRejectsBadInput()
    {
        QVERIFY(!decodeRequest(R"({"images":[],"output_dir":"/tmp"})"_ba).has_value());
        QVERIFY(!decodeRequest(R"({"images":["a.png"],"output_dir":"/tmp","output_scale":9.0})"_ba).has_value());
        QVERIFY(!decodeRequest(R"({"images":["a.png"],"output_dir":"/tmp","unknown":1})"_ba).has_value());
    }

    void eventRoundTrip()
    {
        const WorkerEvent original = Events::Saved{
            .index = 2,
            .source = u"/tmp/in.png"_s,
            .output = u"/tmp/out.png"_s,
            .outputScale = 4.0,
        };
        const auto decoded = decodeEvent(encodeEvent(original));
        QVERIFY(decoded.has_value());
        QVERIFY(decoded->has_value());
        const auto *saved = std::get_if<Events::Saved>(&**decoded);
        QVERIFY(saved != nullptr);
        QCOMPARE(saved->index, 2);
        QCOMPARE(saved->source, u"/tmp/in.png"_s);
        QCOMPARE(saved->output, u"/tmp/out.png"_s);
        QCOMPARE(saved->outputScale, 4.0);

        // Plain stdout lines without the prefix are diagnostics, not events
        const auto diagnostic = decodeEvent("Vulkan device info"_ba);
        QVERIFY(diagnostic.has_value());
        QVERIFY(!diagnostic->has_value());
    }

    void orientationTransformsSize()
    {
        QImage image(4, 2, QImage::Format_RGB888);
        image.fill(Qt::gray);

        const QImage rotated = applyOrientation(image, QImageIOHandler::TransformationRotate90);
        QCOMPARE(rotated.size(), QSize(2, 4));
    }
};
}

QTEST_APPLESS_MAIN(Upskale::CommonTest)

#include "common_test.moc"
