#include "GenerationQueue.h"

#include "core/MangaPostProcessor.h"
#include "core/PromptComposer.h"

#include <QDateTime>
#include <QDir>
#include <QFutureWatcher>
#include <QUuid>
#include <QtConcurrent/QtConcurrentRun>

namespace Imagine {

GenerationQueue::GenerationQueue(SdCppServerClient* client,
                                 ModelCatalog* catalog,
                                 CharacterManager* characters,
                                 GpuSafetyMonitor* safetyMonitor,
                                 const QString& outputsDir,
                                 QObject* parent)
    : QObject(parent)
    , m_client(client)
    , m_catalog(catalog)
    , m_characters(characters)
    , m_safetyMonitor(safetyMonitor)
    , m_outputsDir(outputsDir) {
    QDir().mkpath(m_outputsDir);
    m_cooldownTimer.setSingleShot(true);
    connect(&m_cooldownTimer, &QTimer::timeout, this, &GenerationQueue::tryStartNext);

    connect(m_client, &SdCppServerClient::jobProgress, this, &GenerationQueue::jobProgress);
    connect(m_client, &SdCppServerClient::jobCompleted, this, &GenerationQueue::onBackendCompleted);
    connect(m_client, &SdCppServerClient::jobFailed, this, &GenerationQueue::onBackendFailed);
    connect(m_client, &SdCppServerClient::jobCancelled, this, &GenerationQueue::onBackendCancelled);
}

void GenerationQueue::enqueue(const GenerationRequest& request) {
    if (request.endlessLoop) {
        m_endlessEnabled = true;
        m_endlessTemplate = request;
        m_endlessTemplate.batchCount = 1;
        m_endlessIteration = 0;
    }

    // Split arbitrarily large batches (>8) into safe chunks so there are NO batch limits
    const int totalBatch = qMax(1, request.batchCount);
    int remaining = totalBatch;
    int chunkIdx = 0;
    while (remaining > 0) {
        const int chunkSize = qMin(8, remaining);
        GenerationRequest chunk = request;
        chunk.jobId = QUuid::createUuid().toString(QUuid::WithoutBraces);
        chunk.batchCount = chunkSize;
        chunk.endlessLoop = false;
        if (chunk.seed >= 0 && chunkIdx > 0) {
            chunk.seed += chunkIdx * 8;
        }
        m_queue.enqueue(chunk);
        remaining -= chunkSize;
        ++chunkIdx;
    }

    emit queueChanged(m_queue.size(), isRunning(), m_endlessEnabled);
    if (!m_hasActiveJob && !m_cooldownTimer.isActive()) {
        tryStartNext();
    }
}

void GenerationQueue::enqueueMany(const QList<GenerationRequest>& requests) {
    for (const GenerationRequest& r : requests) {
        enqueue(r);
    }
}

void GenerationQueue::stopAfterCurrent() {
    m_endlessEnabled = false;
    m_queue.clear();
    m_cooldownTimer.stop();
    emit queueChanged(0, m_hasActiveJob, false);
}

void GenerationQueue::cancelAll() {
    m_endlessEnabled = false;
    m_queue.clear();
    m_cooldownTimer.stop();
    if (m_hasActiveJob) {
        m_client->cancelCurrentJob();
    }
    emit queueChanged(0, m_hasActiveJob, false);
}

void GenerationQueue::tryStartNext() {
    if (m_hasActiveJob) return;

    if (m_queue.isEmpty()) {
        if (m_endlessEnabled) {
            GenerationRequest nextEndless = m_endlessTemplate;
            nextEndless.jobId = QUuid::createUuid().toString(QUuid::WithoutBraces);
            nextEndless.batchCount = 1;
            if (nextEndless.seed >= 0) {
                nextEndless.seed += (++m_endlessIteration);
            } else {
                ++m_endlessIteration;
            }
            nextEndless.label = QStringLiteral("Unlimited Stream #%1").arg(m_endlessIteration);
            m_queue.enqueue(nextEndless);
        } else {
            emit queueChanged(0, false, false);
            emit queueIdle();
            return;
        }
    }

    QString pauseReason;
    if (m_safetyMonitor && !m_safetyMonitor->isSafeToGenerate(m_safety, &pauseReason)) {
        emit safetyCooldownPause(pauseReason);
        m_cooldownTimer.start(1500);
        return;
    }

    m_activeRequest = m_queue.dequeue();
    m_hasActiveJob = true;
    emit queueChanged(m_queue.size(), true, m_endlessEnabled);

    // Resolve model selection
    QString ckptRelId = m_activeRequest.modelId;
    QString ckptAbsPath;
    for (const LocalModelEntry& e : m_catalog->checkpoints()) {
        if (ckptRelId.isEmpty() || e.relativeId == ckptRelId || e.absolutePath == ckptRelId) {
            ckptRelId = e.relativeId;
            ckptAbsPath = e.absolutePath;
            break;
        }
    }
    if (ckptRelId.isEmpty()) {
        m_hasActiveJob = false;
        m_endlessEnabled = false;
        emit errorOccurred(QStringLiteral("No local model checkpoint found in models/checkpoints/. Open Model Manager to download or add one."));
        emit queueChanged(m_queue.size(), false, false);
        return;
    }

    const QList<CharacterProfile> chars = m_characters
                                              ? m_characters->findByIds(m_activeRequest.characterIds)
                                              : QList<CharacterProfile>{};
    const bool ipReady = m_catalog->hasIpAdapterReady();
    const ComposedPrompt composed = PromptComposer::compose(m_activeRequest, chars, ipReady, 0);

    const SafeDimensionPlan plan = GpuSafetyMonitor::planSafeDimensions(
        m_activeRequest.width, m_activeRequest.height, m_safety);

    const QString ipAbs = ipReady ? m_catalog->ipAdapters().first().absolutePath : QString();
    const QString clipVisAbs = ipReady ? m_catalog->clipVisions().first().absolutePath : QString();

    emit jobStarted(m_activeRequest, plan.notice);
    m_client->submitImageJob(m_activeRequest,
                             composed,
                             ckptRelId,
                             ckptAbsPath,
                             ipAbs,
                             clipVisAbs,
                             plan.width,
                             plan.height,
                             plan.useVaeTiling,
                             plan.vaeTileSize,
                             plan.enableHiresPass,
                             plan.hiresScale);
}

void GenerationQueue::onBackendCompleted(const QList<QImage>& rawImages, qint64 resolvedSeed) {
    const GenerationRequest req = m_activeRequest;
    if (req.enableMangaBwFilter || req.enableComicInkFilter) {
        auto* watcher = new QFutureWatcher<QList<QImage>>(this);
        connect(watcher, &QFutureWatcher<QList<QImage>>::finished, this, [this, watcher, resolvedSeed]() {
            const QList<QImage> processed = watcher->result();
            watcher->deleteLater();
            finalizeAndSaveImages(processed, resolvedSeed);
        });
        watcher->setFuture(QtConcurrent::run([rawImages, req]() {
            QList<QImage> out;
            out.reserve(rawImages.size());
            for (const QImage& img : rawImages) {
                if (req.enableMangaBwFilter) {
                    MangaPostProcessor::MangaOptions opts;
                    opts.screentoneStrength = req.mangaScreentoneStrength;
                    out.append(MangaPostProcessor::toMangaScreentone(img, opts));
                } else {
                    out.append(MangaPostProcessor::toComicInkEnhance(img, 0.22));
                }
            }
            return out;
        }));
    } else {
        finalizeAndSaveImages(rawImages, resolvedSeed);
    }
}

void GenerationQueue::finalizeAndSaveImages(const QList<QImage>& processedImages, qint64 resolvedSeed) {
    const QString modeFolder = modeToString(m_activeRequest.mode);
    const QString outDir = QDir(m_outputsDir).filePath(modeFolder);
    QDir().mkpath(outDir);

    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss_zzz"));

    for (int i = 0; i < processedImages.size(); ++i) {
        const QImage& img = processedImages[i];
        const QString fileName = QStringLiteral("%1_%2_%3.png").arg(modeFolder, stamp).arg(i + 1);
        const QString fullPath = QDir(outDir).filePath(fileName);
        if (img.save(fullPath, "PNG")) {
            ++m_completedCount;
            GeneratedArtifact art;
            art.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
            art.filePath = fullPath;
            art.mode = m_activeRequest.mode;
            art.prompt = m_activeRequest.prompt;
            art.characterIds = m_activeRequest.characterIds;
            art.seed = resolvedSeed + i;
            art.width = img.width();
            art.height = img.height();
            art.createdAtIso = QDateTime::currentDateTime().toString(Qt::ISODate);
            emit artifactProduced(art, m_activeRequest);
        }
    }

    m_hasActiveJob = false;
    emit queueChanged(m_queue.size(), isRunning(), m_endlessEnabled);

    if (!m_queue.isEmpty() || m_endlessEnabled) {
        m_cooldownTimer.start(qMax(50, m_safety.batchCooldownMs));
    } else {
        emit queueIdle();
    }
}

void GenerationQueue::onBackendFailed(const QString& msg) {
    m_hasActiveJob = false;
    m_endlessEnabled = false;
    emit errorOccurred(msg);
    emit queueChanged(m_queue.size(), !m_queue.isEmpty(), false);
    if (!m_queue.isEmpty()) {
        m_cooldownTimer.start(qMax(250, m_safety.batchCooldownMs));
    } else {
        emit queueIdle();
    }
}

void GenerationQueue::onBackendCancelled() {
    m_hasActiveJob = false;
    emit queueChanged(m_queue.size(), !m_queue.isEmpty() || m_endlessEnabled, m_endlessEnabled);
    if (!m_queue.isEmpty() || m_endlessEnabled) {
        m_cooldownTimer.start(200);
    } else {
        emit queueIdle();
    }
}

} // namespace Imagine
