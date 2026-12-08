#pragma once

#include "ModelCatalog.h"
#include "SdCppServerClient.h"
#include "core/CharacterManager.h"
#include "core/GpuSafetyMonitor.h"
#include "core/Types.h"

#include <QFutureWatcher>
#include <QObject>
#include <QQueue>
#include <QTimer>

namespace Imagine {

/**
 * Unbounded local generation queue with Endless Loop mode, chunked unlimited
 * batch execution, RTX 3050 thermal/VRAM gating, and async Manga/Comic post-processing.
 */
class GenerationQueue : public QObject {
    Q_OBJECT
public:
    explicit GenerationQueue(SdCppServerClient* client,
                             ModelCatalog* catalog,
                             CharacterManager* characters,
                             GpuSafetyMonitor* safetyMonitor,
                             const QString& outputsDir,
                             QObject* parent = nullptr);

    void setSafetySettings(const SafetySettings& settings) { m_safety = settings; }
    SafetySettings safetySettings() const { return m_safety; }

    void enqueue(const GenerationRequest& request);
    void enqueueMany(const QList<GenerationRequest>& requests);
    void stopAfterCurrent();
    void cancelAll();

    bool isRunning() const { return m_hasActiveJob || !m_queue.isEmpty() || m_endlessEnabled; }
    bool isEndlessMode() const { return m_endlessEnabled; }
    int pendingCount() const { return m_queue.size(); }
    int completedTotalCount() const { return m_completedCount; }

signals:
    void queueChanged(int pendingCount, bool running, bool endlessMode);
    void jobStarted(const Imagine::GenerationRequest& req, const QString& safetyNotice);
    void jobProgress(const QString& stage, int step, int totalSteps, const QImage& preview);
    void safetyCooldownPause(const QString& reason);
    void artifactProduced(const Imagine::GeneratedArtifact& artifact,
                          const Imagine::GenerationRequest& sourceRequest);
    void queueIdle();
    void errorOccurred(const QString& message);

private slots:
    void tryStartNext();
    void onBackendCompleted(const QList<QImage>& rawImages, qint64 resolvedSeed);
    void onBackendFailed(const QString& msg);
    void onBackendCancelled();

private:
    void finalizeAndSaveImages(const QList<QImage>& processedImages, qint64 resolvedSeed);

    SdCppServerClient* m_client;
    ModelCatalog* m_catalog;
    CharacterManager* m_characters;
    GpuSafetyMonitor* m_safetyMonitor;
    QString m_outputsDir;
    SafetySettings m_safety;

    QQueue<GenerationRequest> m_queue;
    GenerationRequest m_activeRequest;
    bool m_hasActiveJob = false;
    bool m_endlessEnabled = false;
    GenerationRequest m_endlessTemplate;
    int m_endlessIteration = 0;
    int m_completedCount = 0;
    QTimer m_cooldownTimer;
};

} // namespace Imagine
