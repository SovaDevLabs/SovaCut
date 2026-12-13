// SPDX-License-Identifier: GPL-3.0-or-later
#include "controller.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QtConcurrentRun>

Controller::Controller(QObject *parent) : QObject(parent)
{
    m_pool.setMaxThreadCount(2);
    connect(&m_watcher, &QFutureWatcherBase::finished, this, &Controller::finish);
    connect(&m_saveWatcher, &QFutureWatcherBase::finished, this, [this] {
        m_saving = false;
        emit savingChanged();
        emit copiesChanged();
        emit savedLocally(m_saveWatcher.result());
    });
    const QString cache = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    if (!cache.isEmpty()) {
        QDir root(cache + "/media");
        if (root.mkpath(".")) {
            // Only our session directories, never Content Hub's transfer cache.
            for (const auto &entry : root.entryList({"clip-*"}, QDir::Dirs | QDir::NoSymLinks))
                QDir(root.filePath(entry)).removeRecursively();
            m_cache = root.absolutePath();
        }
    }
}

QUrl Controller::copiesFolder() const
{
    const auto base = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    return base.isEmpty() ? QUrl() : QUrl::fromLocalFile(base + "/Clips");
}

bool Controller::hasCopies() const
{
    const auto folder = copiesFolder().toLocalFile();
    return !folder.isEmpty() && !QDir(folder).entryList({"*.mp4"}, QDir::Files).isEmpty();
}

// Only on an explicit request after the system handoff failed. Keep the
// permanent copy separate from the session and never overwrite an older clip.
void Controller::saveLocalCopy()
{
    if (m_state != "result" || m_saving || m_job)
        return;
    m_saving = true;
    emit savingChanged();
    const auto folder = copiesFolder().toLocalFile();
    m_saveWatcher.setFuture(QtConcurrent::run(&m_pool, [folder, clip = m_result, session = m_session,
                                                       output = m_output] {
        if (folder.isEmpty() || !QDir().mkpath(folder))
            return false;
        const QDir dir(folder);
        const auto temporary = output->filePath("copy.part");
        QFile::remove(temporary);
        if (!QFile::copy(clip.source.toLocalFile(), temporary))
            return false;
        QString target = dir.filePath(clip.name);
        const QString base = QFileInfo(clip.name).completeBaseName();
        for (int i = 2; QFileInfo::exists(target); ++i)
            target = dir.filePath(base + " (" + QString::number(i) + ").mp4");
        if (QFileInfo(temporary).size() == clip.bytes && QFile::rename(temporary, target))
            return true;
        QFile::remove(temporary);
        return false;
    }));
}

Controller::~Controller()
{
    cancel();
    if (m_frames)
        m_frames->canceled = true;
    m_pool.waitForDone();
}

void Controller::setState(const QString &value)
{
    if (m_state == value)
        return;
    m_state = value;
    emit stateChanged();
}

void Controller::setError(const QString &value, bool duringImport)
{
    if (m_error == value && m_importError == duringImport)
        return;
    m_error = value;
    m_importError = duringImport;
    emit errorChanged();
}

void Controller::setProgress(const QString &stage, int progress)
{
    if (m_stage == stage && m_progress == progress)
        return;
    m_stage = stage;
    m_progress = progress;
    emit progressChanged();
}

void Controller::open(const QUrl &url)
{
    if (m_job || m_saving) {
        setError("busy");
        return;
    }
    clearError();
    m_previous = m_state;
    m_job = std::make_shared<Media::Job>();
    if (!m_cache.isEmpty())
        m_candidate = std::make_shared<QTemporaryDir>(m_cache + "/clip-XXXXXX");
    const auto dir = m_candidate ? m_candidate->path() : QString();
    m_elapsed.start();
    setState("import");
    m_watcher.setFuture(QtConcurrent::run(&m_pool, [job = m_job, dir, url] {
        return Media::importVideo(*job, url, dir);
    }));
}

void Controller::cancel()
{
    if (m_job)
        m_job->canceled = true;
}

void Controller::close()
{
    if (m_job || m_saving)
        return;
    clearError();
    replaceInput({});
    setState("home");
}

void Controller::backToTrim()
{
    if (m_state == "result" && !m_saving) {
        clearError();
        setState("editor");
    }
}

void Controller::setStart(int ms)
{
    if (m_state != "editor")
        return;
    const int value = qMin(((qBound(0, ms, duration()) + 50) / 100) * 100, end() - 1000);
    if (start() != value) {
        m_trim.start = value;
        emit selectionChanged();
    }
}

void Controller::setEnd(int ms)
{
    if (m_state != "editor")
        return;
    const int rounded = ((qBound(0, ms, duration()) + 50) / 100) * 100;
    const int value = ms >= duration() ? duration() : qBound(start() + 1000, rounded, duration());
    if (end() != value) {
        m_trim.end = value;
        emit selectionChanged();
    }
}

void Controller::setLimit(int mb)
{
    if (m_state == "editor" && (mb == 10 || mb == 25) && limit() != mb) {
        m_trim.limitMB = mb;
        emit selectionChanged();
    }
}

void Controller::setPreviewReady(bool ready)
{
    if (m_state == "editor")
        m_previewReady = ready;
}

void Controller::startExport()
{
    if (m_job || m_state != "editor" || !m_previewReady)
        return;
    clearError();
    m_previous = m_state;
    m_candidate = std::make_shared<QTemporaryDir>(m_session->filePath("export-XXXXXX"));
    m_job = std::make_shared<Media::Job>();
    const std::weak_ptr<Media::Job> handle(m_job);
    m_job->report = [this, handle](const QString &stage, int percent) {
        QMetaObject::invokeMethod(this, [this, handle, stage, percent] {
            if (m_job && m_job == handle.lock() && !m_job->canceled)
                setProgress(stage, percent);
        }, Qt::QueuedConnection);
    };
    setProgress("preparing", -1);
    m_elapsed.start();
    setState("export");
    m_watcher.setFuture(QtConcurrent::run(&m_pool, [job = m_job, input = m_input, trim = m_trim,
                                                  dir = m_candidate->path()] {
        return Media::exportVideo(*job, input, trim, dir);
    }));
}

void Controller::finish()
{
    const auto outcome = m_watcher.result();
    const bool canceled = m_job->canceled;
    const bool importing = m_state == "import";
    m_job.reset();
    if (canceled || !outcome.error.isEmpty()) {
        if (!canceled)
            qWarning() << "SovaCut" << QCoreApplication::applicationVersion()
                       << (m_state == "import" ? m_state : m_stage)
                       << outcome.error << m_elapsed.elapsed() << "ms";
        m_candidate.reset();
        setState(m_previous);
        if (!canceled)
            setError(outcome.error, importing);
        return;
    }
    if (importing) {
        replaceInput(outcome.clip);
        loadThumbnails();
        setState("editor");
    } else {
        m_output = std::move(m_candidate);
        m_result = outcome.clip;
        emit resultChanged();
        setProgress("checking", 100);
        setState("result");
    }
}

void Controller::replaceInput(const Media::Clip &clip)
{
    if (m_frames)
        m_frames->canceled = true;
    m_frames.reset();
    m_output.reset();
    m_session = std::move(m_candidate);
    m_previewReady = false;
    m_input = clip;
    m_result = {};
    m_trim = {0, duration(), 25};
    m_thumbnails.clear();
    for (int i = 0; i < 6; ++i)
        m_thumbnails.append(QUrl());
    emit sourceChanged();
    emit selectionChanged();
    emit thumbnailsChanged();
    emit resultChanged();
}

void Controller::loadThumbnails()
{
    m_frames = std::make_shared<Media::Job>();
    // Keep the old directory alive until its last child process has exited.
    QtConcurrent::run(&m_pool, [this, frames = m_frames, clip = m_input, dir = m_session] {
        Media::makeThumbnails(*frames, clip, dir->path(), [this, frames](int i, const QUrl &url) {
            QMetaObject::invokeMethod(this, [this, frames, i, url] {
                if (frames == m_frames) {
                    m_thumbnails[i] = url;
                    emit thumbnailsChanged();
                }
            }, Qt::QueuedConnection);
        });
    });
}
