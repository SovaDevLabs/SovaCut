// SPDX-License-Identifier: GPL-3.0-or-later
// Optional emulator QA helper. Never include in a distribution build.
#pragma once

#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QEvent>
#include <QFile>
#include <QImage>
#include <QQuickWindow>
#include <QRunnable>
#include <QStandardPaths>
#include <QThreadPool>
#include <QTimer>

namespace Demo {
constexpr int durationMs = 20000;

class Recorder final : public QObject
{
public:
    explicit Recorder(QQuickWindow *window)
        : QObject(window), m_window(window)
    {
        m_writer.setMaxThreadCount(1);
        m_timer.setTimerType(Qt::PreciseTimer);
        m_timer.setInterval(100);
        connect(&m_timer, &QTimer::timeout, this, &Recorder::sample);
    }

    void begin()
    {
        if (m_clock.isValid())
            return;
        const auto cache = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
        const auto stamp = QDateTime::currentDateTimeUtc().toString("yyyyMMdd-HHmmss-zzz");
        m_directory = cache + "/demo/" + stamp;
        if (cache.isEmpty() || !QDir().mkpath(m_directory)) {
            deleteLater();
            return;
        }
        m_clock.start();
        m_timer.start();
        QTimer::singleShot(0, this, &Recorder::sample);
    }

    bool eventFilter(QObject *, QEvent *event) override
    {
        if (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::TouchBegin) {
            m_window->removeEventFilter(this);
            begin();
        }
        return false;
    }

private:
    void sample()
    {
        const auto ms = m_clock.elapsed();
        if (ms >= durationMs) {
            m_timer.stop();
            m_writer.start(QRunnable::create([dir = m_directory] {
                QFile done(dir + "/done");
                if (done.open(QIODevice::WriteOnly))
                    done.write(QByteArray::number(durationMs));
            }));
            deleteLater();
            return;
        }

        // Do not queue raw screenshots while the encoder is busy.
        if (m_writer.activeThreadCount() || !m_window->isExposed())
            return;
        const auto frame = m_window->grabWindow();
        if (frame.isNull())
            return;
        const auto path = m_directory + QString("/%1.jpg").arg(ms, 5, 10, QChar('0'));
        m_writer.start(QRunnable::create([frame, path] {
            if (!frame.save(path, "JPEG", 93))
                QFile::remove(path);
        }));
    }

    QQuickWindow *m_window;
    QTimer m_timer;
    QElapsedTimer m_clock;
    QString m_directory;
    QThreadPool m_writer;
};
} // namespace Demo

inline void armRecording(QQuickWindow *window)
{
    if (window)
        window->installEventFilter(new Demo::Recorder(window));
}

inline void startRecording(QQuickWindow *window)
{
    if (window)
        (new Demo::Recorder(window))->begin();
}
