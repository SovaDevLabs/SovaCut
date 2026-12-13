// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QUrl>

#include <atomic>
#include <functional>

namespace Media {

struct Clip {
    QString name;
    QUrl source;
    qint64 bytes = 0;
    int width = 0;
    int height = 0;
    int rotation = 0;
    int duration = 0;
    int video = -1;
    int audio = -1;
    int channels = 0;
    QString frameRate;
};

struct Outcome {
    Clip clip;
    QString error;
};

struct Job {
    std::atomic_bool canceled{false};
    std::function<void(QString, int)> report;
};

struct Trim {
    int start;
    int end;
    int limitMB;
};

// Run on a worker thread. `directory` is a private, empty directory per task.
Outcome importVideo(Job &job, const QUrl &url, const QString &directory);
Outcome exportVideo(Job &job, const Clip &input, const Trim &trim, const QString &directory);
void makeThumbnails(Job &job, const Clip &input, const QString &directory,
                    const std::function<void(int, QUrl)> &ready);

} // namespace Media
