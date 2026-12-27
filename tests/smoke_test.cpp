#include "common/protocol.hpp"

#include <QDir>
#include <QImage>
#include <QImageReader>
#include <QObject>
#include <QProcess>
#include <QProcessEnvironment>
#include <QTemporaryDir>
#include <QTest>

#include <vector>

using namespace Qt::StringLiterals;

namespace Upskale
{
namespace
{
// A 16 by 12 test image, whose output size shows the requested scale was applied
constexpr QSize sourceSize(16, 12);
constexpr int startupTimeoutMs = 60'000;
constexpr int workerTimeoutMs = 300'000;

QString binDir()
{
    const QString configured = qEnvironmentVariable("UPSKALE_TEST_BIN_DIR");
    return configured.isEmpty() ? u"" UPSKALE_TEST_DEFAULT_BIN_DIR ""_s : configured;
}

QString appExecutable()
{
    return QDir(binDir()).filePath(u"upskale"_s);
}

QString workerExecutable()
{
    return QDir(binDir()).filePath(u"upskale-worker"_s);
}

struct WorkerOutput {
    int exitCode = -1;
    QProcess::ExitStatus exitStatus = QProcess::CrashExit;
    std::vector<WorkerEvent> events = {};
    QString rawStdout = {};
    QString rawStderr = {};
};

WorkerOutput runWorker(const QString &mode, const std::optional<UpscaleRequest> &request = std::nullopt)
{
    QProcess process;
    process.start(workerExecutable(), {mode});
    if (!process.waitForStarted(startupTimeoutMs)) {
        return WorkerOutput{.rawStderr = process.errorString()};
    }

    if (request) {
        process.write(encodeRequest(*request));
    }
    process.closeWriteChannel();

    if (!process.waitForFinished(workerTimeoutMs)) {
        process.kill();
        process.waitForFinished();
        return WorkerOutput{.rawStderr = u"Worker timed out"_s};
    }

    const QByteArray stdoutBytes = process.readAllStandardOutput();
    const QByteArray stderrBytes = process.readAllStandardError();

    WorkerOutput output{
        .exitCode = process.exitCode(),
        .exitStatus = process.exitStatus(),
        .events = {},
        .rawStdout = QString::fromUtf8(stdoutBytes),
        .rawStderr = QString::fromUtf8(stderrBytes),
    };

    for (const QByteArray &line : stdoutBytes.split('\n')) {
        const auto decoded = decodeEvent(line);
        if (decoded && decoded->has_value()) {
            output.events.push_back(std::move(**decoded));
        }
    }
    return output;
}

bool writeTestPng(const QString &path)
{
    QImage image(sourceSize, QImage::Format_RGB888);
    image.fill(QColor(128, 128, 128));
    return image.save(path, "PNG");
}
}

class SmokeTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void qmlStartup()
    {
        QProcess process;
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        env.insert(u"UPSKALE_STARTUP_CHECK"_s, u"1"_s);
        env.insert(u"QT_QPA_PLATFORM"_s, u"offscreen"_s);
        env.insert(u"QT_QUICK_BACKEND"_s, u"software"_s);
        process.setProcessEnvironment(env);

        process.start(appExecutable(), {});
        QVERIFY2(process.waitForStarted(startupTimeoutMs), qPrintable(process.errorString()));
        QVERIFY2(process.waitForFinished(startupTimeoutMs), "App timed out during startup check");

        const QString stderrText = QString::fromUtf8(process.readAllStandardError());
        QCOMPARE(process.exitStatus(), QProcess::NormalExit);
        QVERIFY2(process.exitCode() == 0, qPrintable(stderrText));
    }

    void workerPrepareCpu()
    {
        const WorkerOutput result = runWorker(u"--prepare-cpu"_s);
        QCOMPARE(result.exitStatus, QProcess::NormalExit);
        QVERIFY2(result.exitCode == 0, qPrintable(result.rawStderr));
        QCOMPARE(result.events.size(), 2U);
        QVERIFY(std::holds_alternative<Events::ModelReady>(result.events[0]));

        const auto *runtime = std::get_if<Events::RuntimeReady>(&result.events[1]);
        QVERIFY(runtime != nullptr);
        QVERIFY(!runtime->gpu);
    }

    void workerResizeJob()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        const QString source = tempDir.filePath(u"smoke.png"_s);
        QVERIFY(writeTestPng(source));

        UpscaleRequest request;
        request.images = {source};
        request.outputDir = tempDir.filePath(u"output-resize"_s);
        request.outputScale = 0.5;
        request.allowGpu = false;

        const WorkerOutput result = runWorker(u"--job"_s, request);
        QCOMPARE(result.exitStatus, QProcess::NormalExit);
        QVERIFY2(result.exitCode == 0, qPrintable(result.rawStderr));
        QVERIFY(!result.events.empty());

        const auto *complete = std::get_if<Events::Complete>(&result.events.back());
        QVERIFY(complete != nullptr);
        QCOMPARE(complete->succeeded, 1);
        QCOMPARE(complete->failed, 0);

        QString outputPath;
        for (const WorkerEvent &event : result.events) {
            if (const auto *saved = std::get_if<Events::Saved>(&event)) {
                outputPath = saved->output;
            }
        }
        QVERIFY(!outputPath.isEmpty());
        QCOMPARE(QImageReader(outputPath).size(), QSize(8, 6));
    }

    void workerUpscaleCpuJob()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        const QString source = tempDir.filePath(u"smoke.png"_s);
        QVERIFY(writeTestPng(source));

        UpscaleRequest request;
        request.images = {source};
        request.outputDir = tempDir.filePath(u"output-cpu"_s);
        request.outputScale = 2.0;
        request.allowGpu = false;

        const WorkerOutput result = runWorker(u"--job"_s, request);
        QCOMPARE(result.exitStatus, QProcess::NormalExit);
        QVERIFY2(result.exitCode == 0, qPrintable(result.rawStderr));
        QVERIFY(!result.events.empty());

        const auto *complete = std::get_if<Events::Complete>(&result.events.back());
        QVERIFY(complete != nullptr);
        QCOMPARE(complete->succeeded, 1);
        QCOMPARE(complete->failed, 0);

        int engineEvents = 0;
        QString outputPath;
        for (const WorkerEvent &event : result.events) {
            if (const auto *engine = std::get_if<Events::EngineReady>(&event)) {
                QVERIFY(!engine->gpu);
                ++engineEvents;
            } else if (const auto *saved = std::get_if<Events::Saved>(&event)) {
                outputPath = saved->output;
            }
        }
        QCOMPARE(engineEvents, 1);
        QVERIFY(!outputPath.isEmpty());
        QCOMPARE(QImageReader(outputPath).size(), QSize(32, 24));
    }
};
}

QTEST_GUILESS_MAIN(Upskale::SmokeTest)

#include "smoke_test.moc"
