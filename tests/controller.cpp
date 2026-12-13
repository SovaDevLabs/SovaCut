// SPDX-License-Identifier: GPL-3.0-or-later
#include "controller.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDebug>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QThread>

#define CHECK(condition) do { \
    if (!(condition)) qFatal("Line %d: %s", __LINE__, #condition); \
} while (false)

namespace {
template<typename Predicate>
void await(Predicate predicate, int timeout = 30000)
{
    QElapsedTimer clock;
    clock.start();
    while (!predicate()) {
        QCoreApplication::processEvents();
        CHECK(clock.elapsed() < timeout);
        QThread::msleep(5);
    }
}

QByteArray hash(const QString &path)
{
    QFile file(path);
    CHECK(file.open(QIODevice::ReadOnly));
    return QCryptographicHash::hash(file.readAll(), QCryptographicHash::Sha256);
}

QJsonObject inspect(const QUrl &video)
{
    QProcess probe;
    probe.start(QCoreApplication::applicationDirPath() + "/ffprobe",
                {"-v", "error", "-show_format", "-show_streams", "-of", "json", video.toLocalFile()});
    CHECK(probe.waitForFinished() && probe.exitCode() == 0);
    return QJsonDocument::fromJson(probe.readAllStandardOutput()).object();
}

bool partialExists()
{
    QDirIterator iterator(qEnvironmentVariable("XDG_CACHE_HOME"), {"*.part"},
                          QDir::Files, QDirIterator::Subdirectories);
    return iterator.hasNext();
}
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    CHECK(argc == 2 && !qEnvironmentVariableIsEmpty("REAL_FFMPEG"));
    const QDir fixtures(app.arguments().at(1));
    const auto source = [&](const QString &name) { return QUrl::fromLocalFile(fixtures.filePath(name)); };
    Controller c;
    CHECK(c.state() == "home");
    const auto open = [&](const QString &name, const QString &error = {}) {
        c.open(source(name));
        CHECK(c.state() == "import");
        await([&] { return c.state() != "import"; });
        if (c.error() != error)
            qCritical() << name << "expected" << error << "actual" << c.error();
        CHECK(c.error() == error);
        CHECK(c.importError() == !error.isEmpty());
    };
    open("short.mp4", "short");
    open("long.mp4", "tooLong");
    open("hevc.mp4", "format");
    open("matroska.mkv", "format");
    open("quicktime.mov", "format");
    open("fast.mp4", "video");
    open("deep.mp4", "video");
    open("hdr.mp4", "video");
    open("square.mp4", "resolution");
    open("surround.mp4", "audio");
    open("damaged.mp4", "read");
    open("missing.mp4", "read");
    CHECK(c.state() == "home");
    qInfo() << "Validation OK";

    const QString name = QStringLiteral("Тест ролика.mp4");
    const QByteArray before = hash(fixtures.filePath(name));
    open(name);
    CHECK(c.state() == "editor" && !c.dirty() && c.limit() == 25);
    CHECK(c.width() == 180 && c.height() == 320 && c.rotation() == 90 && c.hasAudio());
    CHECK(c.name() == name && c.duration() == 22000 && c.source() != source(name));
    await([&] {
        const auto frames = c.thumbnails();
        for (const auto &frame : frames)
            if (QFileInfo(frame.toUrl().toLocalFile()).size() <= 0)
                return false;
        return frames.size() == 6;
    });
    c.setStart(999999);
    CHECK(c.start() == c.end() - 1000);
    c.setStart(8217);
    c.setEnd(20);
    CHECK(c.start() == 8200 && c.end() == 9200);
    c.setEnd(20600);
    c.setLimit(10);
    c.setLimit(99);
    CHECK(c.dirty() && c.limit() == 10);
    c.startExport();
    CHECK(c.state() == "editor");
    c.setPreviewReady(true);

    bool sawRetry = false;
    QObject::connect(&c, &Controller::progressChanged, [&] {
        if (c.stage() == "retry")
            sawRetry = true;
        CHECK(c.progress() >= -1 && c.progress() <= 100);
    });
    const auto run = [&](QByteArray fault = {}, QString error = {}) {
        sawRetry = false;
        qputenv("FAULT", fault);
        c.startExport();
        c.startExport();
        CHECK(c.state() == "export");
        if (fault == "cancel") {
            await(partialExists, 5000);
            c.cancel();
        }
        await([&] { return c.state() != "export"; }, fault == "cancel" ? 3000 : 30000);
        if (c.error() != error)
            qCritical() << "fault" << fault << "expected" << error << "actual" << c.error();
        CHECK(c.error() == error);
        CHECK(!partialExists());
        if (!error.isEmpty() || fault == "cancel")
            CHECK(c.state() == "editor");
        else {
            CHECK(c.state() == "result" && c.progress() == 100);
            CHECK(c.resultBytes() > 0 && c.resultBytes() <= c.limit() * 1000000);
            CHECK(c.resultBytes() == QFileInfo(c.resultSource().toLocalFile()).size());
        }
    };
    run("cancel");
    CHECK(c.start() == 8200 && c.end() == 20600 && c.limit() == 10);
    run("write", "space");
    run("crash", "interrupted");
    run("retry");
    CHECK(sawRetry && c.resultName() == QStringLiteral("Тест ролика-sovacut.mp4"));
    CHECK(qAbs(c.resultDuration() - 12400) <= 100);
    auto info = inspect(c.resultSource());
    CHECK(!info["format"].toObject()["tags"].toObject().contains("location"));
    CHECK(!info["format"].toObject()["tags"].toObject().contains("comment"));
    auto streams = info["streams"].toArray();
    CHECK(streams.size() == 2 && streams.at(1).toObject()["channels"] == 2);
    CHECK(streams.at(0).toObject()["width"] == 180 && streams.at(0).toObject()["height"] == 320);
    if (!qEnvironmentVariableIsEmpty("SOVACUT_TEST_CLIP"))
        CHECK(QFile::copy(c.resultSource().toLocalFile(), qEnvironmentVariable("SOVACUT_TEST_CLIP")));
    qInfo() << "Rotated export" << c.resultDuration() << "ms," << c.resultBytes() << "bytes";

    const auto previous = c.resultSource();
    CHECK(!c.hasCopies());
    for (int i = 0; i < 2; ++i) {
        c.saveLocalCopy();
        await([&] { return !c.saving(); });
    }
    const QDir copies(c.copiesFolder().toLocalFile());
    const auto files = copies.entryList({"*.mp4"}, QDir::Files);
    CHECK(files.size() == 2);
    const auto expected = hash(previous.toLocalFile());
    for (const auto &file : files)
        CHECK(hash(copies.filePath(file)) == expected);
    c.open(source("silent.mp4"));
    c.cancel();
    await([&] { return c.state() != "import"; });
    CHECK(c.state() == "result" && c.resultSource() == previous);
    open("hevc.mp4", "format");
    CHECK(c.state() == "result" && c.resultSource() == previous);
    CHECK(QFile::exists(previous.toLocalFile()));
    c.backToTrim();
    run("oversize", "limit");
    CHECK(sawRetry);
    c.setLimit(25);
    run();
    CHECK(c.resultSource() != previous);
    CHECK(hash(fixtures.filePath(name)) == before);
    qInfo() << "Cancel, disk failure, retry, repeated oversize and source integrity OK";

    open("odd.mp4");
    CHECK(c.duration() == 1033);
    c.setEnd(c.duration());
    CHECK(c.end() == 1033);
    open("silent.mp4");
    CHECK(c.duration() == 1000 && !c.hasAudio());
    c.setPreviewReady(true);
    run();
    CHECK(inspect(c.resultSource())["streams"].toArray().size() == 1);
    open("sixty.mp4");
    c.setPreviewReady(true);
    run();
    CHECK(inspect(c.resultSource())["streams"].toArray().first().toObject()["avg_frame_rate"] == "30/1");
    open("fit.mp4");
    c.setPreviewReady(true);
    run();
    const auto video = inspect(c.resultSource())["streams"].toArray().first().toObject();
    CHECK(video["width"] == 1280 && video["height"] == 720);
    open("low.mp4");
    c.setLimit(10);
    c.setPreviewReady(true);
    run();
    const auto low = inspect(c.resultSource())["streams"].toArray().first().toObject();
    CHECK(low["width"] == 854 && low["height"] == 480);
    open("budget.mp4");
    c.setPreviewReady(true);
    c.setLimit(10);
    run({}, "limit");
    const auto cached = c.source().toLocalFile();
    c.close();
    CHECK(c.state() == "home" && !c.dirty());
    await([&] { return !QFile::exists(cached); });
    CHECK(c.hasCopies() && hash(copies.filePath(files.first())) == expected);
    qInfo() << "Local copy, no overwrite and persistence OK";
    qInfo() << "Silent 1 s, 60 fps, scaling, insufficient bitrate and cleanup OK";
}
