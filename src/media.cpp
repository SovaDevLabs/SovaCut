// SPDX-License-Identifier: GPL-3.0-or-later
#include "media.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>

#ifdef Q_OS_LINUX
#include <csignal>
#include <sys/prctl.h>
#include <sys/statvfs.h>
#include <unistd.h>
#else
#include <QStorageInfo>
#endif

namespace Media {
namespace {

constexpr qint64 MB = 1000000;
constexpr int MinBitrate = 250000;
constexpr int MaxBitrate = 2500000;
constexpr int HDThreshold = 800000;

bool spaceAvailable(const QString &dir, qint64 required)
{
    if (dir.isEmpty())
        return false;
#ifdef Q_OS_LINUX
    // Click confinement allows statvfs on private paths, but not mountinfo.
    struct statvfs disk {};
    if (statvfs(QFile::encodeName(dir).constData(), &disk) || (disk.f_flag & ST_RDONLY))
        return false;
    return quint64(disk.f_bavail) * disk.f_frsize >= quint64(required + 64 * MB);
#else
    const QStorageInfo disk(dir);
    return disk.isValid() && disk.isReady() && !disk.isReadOnly()
        && disk.bytesAvailable() >= required + 64 * MB;
#endif
}

QString seconds(int ms)
{
    return QString::number(ms / 1000., 'f', 3);
}

class ChildProcess : public QProcess
{
#ifdef Q_OS_LINUX
    const pid_t parentPid = getpid();
    void setupChildProcess() override
    {
        // Avoid orphan encoders after Lomiri terminates the application.
        if (prctl(PR_SET_PDEATHSIG, SIGKILL) < 0 || getppid() != parentPid)
            _exit(1);
    }
#endif
};

// All process I/O stays on the calling worker. Never forward diagnostics
// containing media names or paths to the application's log.
QString run(Job &job, const QString &program, QStringList args, QByteArray *json = nullptr,
            const std::function<void(int)> &progress = {})
{
    if (job.canceled)
        return "interrupted";
    ChildProcess process;
    auto env = QProcessEnvironment::systemEnvironment();
    env.insert("LC_ALL", "C");
    process.setProcessEnvironment(env);
    process.start(QCoreApplication::applicationDirPath() + "/" + program, args);
    if (!process.waitForStarted(5000))
        return "interrupted";
    QByteArray lines;
    QElapsedTimer silence;
    silence.start();
    bool noSpace = false;
    do {
        process.waitForFinished(100);
        const QByteArray output = process.readAllStandardOutput();
        const QByteArray errors = process.readAllStandardError();
        noSpace |= errors.contains("No space left") || errors.contains("Disk quota exceeded");
        if (json)
            json->append(output);
        if (!output.isEmpty()) {
            silence.restart();
            if (progress) {
                lines.append(output);
                int newline;
                while ((newline = lines.indexOf('\n')) >= 0) {
                    const QByteArray line = lines.left(newline);
                    lines.remove(0, newline + 1);
                    if (line.startsWith("out_time_us="))
                        progress(int(line.mid(12).toLongLong() / 1000));
                }
            }
        }
        if (job.canceled || silence.elapsed() > 90000 || (json && json->size() > 1024 * 1024)) {
            if (process.state() != QProcess::NotRunning) {
                process.terminate();
                if (!process.waitForFinished(600)) {
                    process.kill();
                    process.waitForFinished(-1);
                }
            }
            return "interrupted";
        }
    } while (process.state() != QProcess::NotRunning);
    if (noSpace)
        return "space";
    if (process.exitStatus() != QProcess::NormalExit)
        return "interrupted";
    return process.exitCode() == 0 ? QString() : QStringLiteral("export");
}

double rate(const QString &rational)
{
    const auto parts = rational.split('/');
    const double denominator = parts.value(1).toDouble();
    return denominator > 0 ? parts.value(0).toDouble() / denominator : 0.;
}

QString validateVideo(const QJsonObject &video, Clip &clip, bool output)
{
    if (video["codec_name"] != "h264")
        return "format";
    clip.video = video["index"].toInt(-1);
    clip.width = video["width"].toInt();
    clip.height = video["height"].toInt();
    if (clip.video < 0 || clip.width < 2 || clip.height < 2)
        return "read";
    clip.rotation = video["tags"].toObject()["rotate"].toString().toInt();
    for (const auto side : video["side_data_list"].toArray()) {
        const auto data = side.toObject();
        if (data.contains("rotation"))
            clip.rotation = data["rotation"].toInt();
        const auto type = data["side_data_type"].toString();
        if (type.contains("Mastering display") || type.contains("Content light level")
            || type.contains("DOVI") || type.contains("HDR"))
            return "video";
    }
    if (clip.rotation % 180 != 0)
        qSwap(clip.width, clip.height);
    if (qMax(clip.width, clip.height) > 1920 || qMin(clip.width, clip.height) > 1080)
        return "resolution";

    clip.frameRate = video["avg_frame_rate"].toString();
    if (rate(clip.frameRate) <= 0)
        clip.frameRate = video["r_frame_rate"].toString();
    const auto transfer = video["color_transfer"].toString();
    if ((video["pix_fmt"] != "yuv420p" && video["pix_fmt"] != "yuvj420p")
        || transfer == "smpte2084" || transfer == "arib-std-b67"
        || rate(clip.frameRate) > (output ? 30. : 60.))
        return "video";
    if (rate(clip.frameRate) <= 0 || rate(clip.frameRate) > 30.)
        clip.frameRate = "30/1";
    return {};
}

Outcome probe(Job &job, const QString &path, bool output = false)
{
    QByteArray json;
    const QString error = run(job, "ffprobe", {
        "-v", "error", "-protocol_whitelist", "file", "-show_entries",
        "format=duration,format_name:format_tags=major_brand:"
        "stream=index,codec_type,codec_name,duration,width,height,pix_fmt,color_transfer,"
        "channels,r_frame_rate,avg_frame_rate:stream_disposition=default,attached_pic:"
        "stream_side_data=rotation,side_data_type:stream_tags=rotate",
        "-of", "json", "-i", path
    }, &json);
    if (!error.isEmpty())
        return {{}, "read"};

    const auto info = QJsonDocument::fromJson(json).object();
    const auto format = info["format"].toObject();
    const auto brand = format["tags"].toObject()["major_brand"].toString().trimmed().toLower();
    // The MOV demuxer reports the same format_name for MP4, QuickTime and 3GP.
    if (!format["format_name"].toString().split(',').contains("mp4") || brand.isEmpty()
        || brand == "qt" || brand.startsWith("3g") || brand == "mjp2")
        return {{}, "format"};

    QList<QJsonObject> videos;
    QJsonObject audio;
    for (const auto item : info["streams"].toArray()) {
        const auto stream = item.toObject();
        const auto flags = stream["disposition"].toObject();
        const bool preferred = flags["default"].toInt() != 0;
        if (stream["codec_type"] == "video" && !flags["attached_pic"].toInt()) {
            if (preferred)
                videos.prepend(stream);
            else
                videos.append(stream);
        }
        if (stream["codec_type"] == "audio" && (audio.isEmpty() || preferred))
            audio = stream;
    }

    Clip clip;
    QString rejection = "format";
    double duration = 0;
    for (const auto &video : videos) {
        const auto reason = validateVideo(video, clip, output);
        if (reason.isEmpty()) {
            duration = video["duration"].toString().toDouble();
            rejection.clear();
            break;
        }
        if (rejection == "format")
            rejection = reason;
    }
    if (!rejection.isEmpty())
        return {{}, rejection};

    const auto containerSeconds = format["duration"].toString().toDouble();
    if (duration <= 0)
        duration = containerSeconds;
    if (duration <= 0)
        return {{}, "read"};
    if (!output && (duration > 600 || containerSeconds > 600))
        return {{}, "tooLong"};
    if (!output && duration < 1.)
        return {{}, "short"};
    if (!audio.isEmpty()) {
        clip.audio = audio["index"].toInt(-1);
        clip.channels = audio["channels"].toInt();
        if (clip.audio < 0 || audio["codec_name"] != "aac" || clip.channels < 1 || clip.channels > 2)
            return {{}, "audio"};
    }
    clip.duration = qRound(duration * 1000.);
    clip.bytes = QFileInfo(path).size();
    clip.source = QUrl::fromLocalFile(path);
    return {clip, {}};
}

QString outputName(const QString &name)
{
    QString base = QFileInfo(name).completeBaseName().trimmed();
    base.remove(QRegularExpression(R"([/\\:*?"<>|\p{Cc}\p{Cf}])"));
    base.remove(QRegularExpression(R"(^[.\s]+)"));
    // Restrict UTF-8 bytes without cutting a multi-byte code point.
    const auto points = base.toUcs4();
    base.clear();
    for (const uint point : points) {
        const auto next = base + QString::fromUcs4(&point, 1);
        if (next.toUtf8().size() > 160)
            break;
        base = next;
    }
    return (base.isEmpty() ? QStringLiteral("clip") : base.trimmed()) + "-sovacut.mp4";
}

QStringList inputArgs(const Clip &clip, int start)
{
    return {"-v", "error", "-nostdin", "-nostats", "-y", "-protocol_whitelist", "file",
            "-threads", "2", "-ss", seconds(start), "-i", clip.source.toLocalFile(),
            "-map", "0:" + QString::number(clip.video)};
}

QString scale(const Clip &clip, int longer, int shorter)
{
    const double ratio = qMin(1., qMin(double(longer) / qMax(clip.width, clip.height),
                                       double(shorter) / qMin(clip.width, clip.height)));
    const auto even = [ratio](int size) { return qMax(2, qRound(size * ratio / 2.) * 2); };
    // swscale adjusts SAR to preserve the input display aspect ratio.
    return QString("scale=%1:%2").arg(even(clip.width)).arg(even(clip.height));
}

QString encode(Job &job, const Clip &clip, const Trim &trim, const QString &path, int videoRate,
               int audioRate, bool retry)
{
    const int duration = trim.end - trim.start;
    const auto filter = "fps=" + clip.frameRate + "," +
        (videoRate >= HDThreshold ? scale(clip, 1280, 720) : scale(clip, 854, 480));
    auto args = inputArgs(clip, trim.start);
    if (clip.audio >= 0)
        args << "-map" << "0:" + QString::number(clip.audio)
             << "-c:a" << "aac" << "-b:a" << QString::number(audioRate);
    args << "-t" << seconds(duration) << "-map_metadata" << "-1" << "-map_metadata:s" << "-1"
         << "-map_chapters" << "-1" << "-vf" << filter << "-pix_fmt" << "yuv420p"
         << "-c:v" << "libx264" << "-preset" << "veryfast" << "-threads" << "3"
         << "-b:v" << QString::number(videoRate) << "-movflags" << "+faststart"
         << "-progress" << "pipe:1" << "-xerror" << "-f" << "mp4" << path;
    const QString stage = retry ? "retry" : "encoding";
    int last = retry ? 90 : -1;
    job.report(stage, last);
    return run(job, "ffmpeg", args, nullptr, [&](int ms) {
        const double fraction = qBound(0., double(ms) / duration, 1.);
        const int percent = retry ? 90 + int(fraction * 8) : 1 + int(fraction * 88);
        if (percent > last) {
            last = percent;
            job.report(stage, last);
        }
    });
}

} // namespace

Outcome importVideo(Job &job, const QUrl &url, const QString &directory)
{
    const QFileInfo original(url.toLocalFile());
    if (!url.isLocalFile() || original.isRelative() || !original.isFile() || original.size() <= 0)
        return {{}, "read"};
    const qint64 bytes = original.size();
    if (bytes > 500 * MB)
        return {{}, "tooLong"};
    if (!spaceAvailable(directory, bytes + 2 * 25 * MB))
        return {{}, "space"};

    const QString path = QDir(directory).filePath("input.mp4");
    QFile from(original.absoluteFilePath()), to(path);
    if (!from.open(QIODevice::ReadOnly))
        return {{}, "read"};
    if (!to.open(QIODevice::WriteOnly | QIODevice::NewOnly))
        return {{}, "space"};
    QByteArray buffer(1024 * 1024, Qt::Uninitialized);
    qint64 copied = 0;
    while (copied < bytes) {
        if (job.canceled)
            return {{}, "interrupted"};
        const auto n = from.read(buffer.data(), qMin<qint64>(buffer.size(), bytes - copied));
        if (n <= 0)
            return {{}, "read"};
        if (to.write(buffer.constData(), n) != n)
            return {{}, "space"};
        copied += n;
    }
    if (!to.flush())
        return {{}, "space"};
    to.close();
    auto outcome = probe(job, path);
    outcome.clip.name = original.fileName();
    return outcome;
}

Outcome exportVideo(Job &job, const Clip &input, const Trim &trim, const QString &directory)
{
    const int duration = trim.end - trim.start;
    if (trim.start < 0 || trim.end > input.duration || duration < 1000
        || (trim.limitMB != 25 && trim.limitMB != 10))
        return {{}, "limit"};
    const qint64 limit = trim.limitMB * MB;
    // The cached original is already charged against free space.
    if (!spaceAvailable(directory, 2 * limit))
        return {{}, "space"};

    const int audio = input.channels == 2 ? 80000 : input.channels == 1 ? 48000 : 0;
    int video = int(qMin<qint64>(MaxBitrate, (limit * 7200) / duration - audio));
    const auto path = QDir(directory).filePath("pending.part");
    for (int attempt = 0; attempt < 2; ++attempt) {
        if (video < MinBitrate)
            return {{}, "limit"};
        const auto error = encode(job, input, trim, path, video, audio, attempt == 1);
        if (!error.isEmpty())
            return {{}, error};
        job.report("checking", attempt ? 99 : 90);
        const auto bytes = QFileInfo(path).size();
        if (bytes <= 0)
            return {{}, "export"};
        if (bytes > limit) {
            QFile::remove(path);
            video = int((video + audio) * 0.9 * double(limit) / bytes) - audio;
            continue;
        }
        auto checked = probe(job, path, true);
        if (job.canceled)
            return {{}, "interrupted"};
        auto &clip = checked.clip;
        const bool hd = video >= HDThreshold;
        if (!checked.error.isEmpty() || clip.bytes != bytes || clip.channels != input.channels
            || clip.rotation != 0 || qMax(clip.width, clip.height) > (hd ? 1280 : 854)
            || qMin(clip.width, clip.height) > (hd ? 720 : 480)
            || qAbs(clip.duration - duration) > qMax(100., 1000. / rate(input.frameRate)))
            return {{}, "export"};
        clip.name = outputName(input.name);
        const auto destination = QDir(directory).filePath(clip.name);
        if (!QFile::rename(path, destination))
            return {{}, "space"};
        clip.source = QUrl::fromLocalFile(destination);
        return checked;
    }
    return {{}, "limit"};
}

void makeThumbnails(Job &job, const Clip &input, const QString &directory,
                    const std::function<void(int, QUrl)> &ready)
{
    for (int i = 0; i < 6 && !job.canceled; ++i) {
        const auto path = QDir(directory).filePath(QString("frame-%1.jpg").arg(i));
        auto args = inputArgs(input, (2 * i + 1) * input.duration / 12);
        args << "-frames:v" << "1" << "-vf" << scale(input, 160, 160)
             << "-threads" << "1" << "-c:v" << "mjpeg" << "-f" << "image2" << path;
        if (run(job, "ffmpeg", args).isEmpty() && QFileInfo(path).size() > 0)
            ready(i, QUrl::fromLocalFile(path));
    }
}

} // namespace Media
