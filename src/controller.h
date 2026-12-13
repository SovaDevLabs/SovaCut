// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "media.h"

#include <QElapsedTimer>
#include <QFutureWatcher>
#include <QObject>
#include <QTemporaryDir>
#include <QThreadPool>
#include <QVariantList>

#include <memory>

class Controller final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString state READ state NOTIFY stateChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(bool importError READ importError NOTIFY errorChanged)
    Q_PROPERTY(QString name READ name NOTIFY sourceChanged)
    Q_PROPERTY(QUrl source READ source NOTIFY sourceChanged)
    Q_PROPERTY(int duration READ duration NOTIFY sourceChanged)
    Q_PROPERTY(qint64 bytes READ bytes NOTIFY sourceChanged)
    Q_PROPERTY(int width READ width NOTIFY sourceChanged)
    Q_PROPERTY(int height READ height NOTIFY sourceChanged)
    Q_PROPERTY(int rotation READ rotation NOTIFY sourceChanged)
    Q_PROPERTY(bool hasAudio READ hasAudio NOTIFY sourceChanged)
    Q_PROPERTY(int start READ start NOTIFY selectionChanged)
    Q_PROPERTY(int end READ end NOTIFY selectionChanged)
    Q_PROPERTY(int limit READ limit NOTIFY selectionChanged)
    Q_PROPERTY(bool dirty READ dirty NOTIFY selectionChanged)
    Q_PROPERTY(QVariantList thumbnails READ thumbnails NOTIFY thumbnailsChanged)
    Q_PROPERTY(int progress READ progress NOTIFY progressChanged)
    Q_PROPERTY(QString stage READ stage NOTIFY progressChanged)
    Q_PROPERTY(QString resultName READ resultName NOTIFY resultChanged)
    Q_PROPERTY(QUrl resultSource READ resultSource NOTIFY resultChanged)
    Q_PROPERTY(int resultDuration READ resultDuration NOTIFY resultChanged)
    Q_PROPERTY(qint64 resultBytes READ resultBytes NOTIFY resultChanged)
    Q_PROPERTY(QUrl copiesFolder READ copiesFolder CONSTANT)
    Q_PROPERTY(bool hasCopies READ hasCopies NOTIFY copiesChanged)
    Q_PROPERTY(bool saving READ saving NOTIFY savingChanged)

public:
    explicit Controller(QObject *parent = nullptr);
    ~Controller() override;
    QString state() const { return m_state; }
    QString error() const { return m_error; }
    bool importError() const { return m_importError; }
    QString name() const { return m_input.name; }
    QUrl source() const { return m_input.source; }
    int duration() const { return m_input.duration; }
    qint64 bytes() const { return m_input.bytes; }
    int width() const { return m_input.width; }
    int height() const { return m_input.height; }
    int rotation() const { return m_input.rotation; }
    bool hasAudio() const { return m_input.audio >= 0; }
    int start() const { return m_trim.start; }
    int end() const { return m_trim.end; }
    int limit() const { return m_trim.limitMB; }
    bool dirty() const { return start() != 0 || end() != duration() || limit() != 25; }
    QVariantList thumbnails() const { return m_thumbnails; }
    int progress() const { return m_progress; }
    QString stage() const { return m_stage; }
    QString resultName() const { return m_result.name; }
    QUrl resultSource() const { return m_result.source; }
    int resultDuration() const { return m_result.duration; }
    qint64 resultBytes() const { return m_result.bytes; }
    QUrl copiesFolder() const;
    bool hasCopies() const;
    bool saving() const { return m_saving; }
    Q_INVOKABLE void saveLocalCopy();

    Q_INVOKABLE void open(const QUrl &url);
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void close();
    Q_INVOKABLE void backToTrim();
    Q_INVOKABLE void setStart(int ms);
    Q_INVOKABLE void setEnd(int ms);
    Q_INVOKABLE void setLimit(int mb);
    Q_INVOKABLE void setPreviewReady(bool ready);
    Q_INVOKABLE void startExport();
    Q_INVOKABLE void clearError() { setError({}); }

signals:
    void stateChanged();
    void sourceChanged();
    void selectionChanged();
    void thumbnailsChanged();
    void progressChanged();
    void resultChanged();
    void errorChanged();
    void savingChanged();
    void copiesChanged();
    void savedLocally(bool success);

private:
    void setState(const QString &value);
    void setError(const QString &value, bool duringImport = false);
    void setProgress(const QString &stage, int progress);
    void finish();
    void replaceInput(const Media::Clip &clip);
    void loadThumbnails();

    QString m_state = "home", m_previous, m_error, m_stage;
    int m_progress = -1;
    bool m_importError = false;
    bool m_previewReady = false;
    bool m_saving = false;
    Media::Clip m_input, m_result;
    Media::Trim m_trim{0, 0, 25};
    QVariantList m_thumbnails;
    QString m_cache;
    std::shared_ptr<QTemporaryDir> m_session, m_output, m_candidate;
    std::shared_ptr<Media::Job> m_job, m_frames;
    QFutureWatcher<Media::Outcome> m_watcher;
    QElapsedTimer m_elapsed;
    QFutureWatcher<bool> m_saveWatcher;
    QThreadPool m_pool;
};
