#pragma once

#include "core/Types.h"
#include "core/PromptComposer.h"
#include <QImage>
#include <QNetworkAccessManager>
#include <QObject>
#include <QProcess>
#include <QTimer>

namespace Imagine {

/**
 * Manages the local stable-diffusion.cpp server (`sd-server.exe`) with RTX 3050
 * memory-safety arguments, submits async `/sdcpp/v1/img_gen` jobs, polls progress/previews,
 * and falls back to `sd-cli.exe -M dgl` for true IP-Adapter character-reference locking.
 */
class SdCppServerClient : public QObject {
    Q_OBJECT
public:
    explicit SdCppServerClient(const QString& runtimeDir,
                               const QString& modelsDir,
                               const QString& workDir,
                               QObject* parent = nullptr);
    ~SdCppServerClient() override;

    void setSafetySettings(const SafetySettings& settings);
    SafetySettings safetySettings() const { return m_safety; }

    bool isRuntimeAvailable() const;
    QString sdServerPath() const;
    QString sdCliPath() const;

    bool isServerRunning() const;
    bool startServer();
    void stopServer();
    bool restartServer();

    bool isBusy() const { return !m_activeJobId.isEmpty() || (m_dglProcess && m_dglProcess->state() != QProcess::NotRunning); }

    void submitImageJob(const GenerationRequest& req,
                        const ComposedPrompt& composed,
                        const QString& checkpointRelativeId,
                        const QString& checkpointAbsPath,
                        const QString& ipAdapterAbsPath,
                        const QString& clipVisionAbsPath,
                        int safeWidth,
                        int safeHeight,
                        bool useVaeTiling,
                        int vaeTileSize,
                        bool enableHires,
                        double hiresScale);

    void cancelCurrentJob();

signals:
    void serverStateChanged(bool running, const QString& statusText);
    void serverLogLine(const QString& line);
    void jobProgress(const QString& stage, int step, int totalSteps, const QImage& previewFrame);
    void jobCompleted(const QList<QImage>& images, qint64 resolvedSeed);
    void jobFailed(const QString& errorMessage);
    void jobCancelled();

private slots:
    void pollActiveJob();

private:
    QString serverBaseUrl() const;
    void submitViaHttpServer(const GenerationRequest& req,
                             const ComposedPrompt& composed,
                             const QString& checkpointRelativeId,
                             int safeWidth,
                             int safeHeight,
                             bool useVaeTiling,
                             int vaeTileSize,
                             bool enableHires,
                             double hiresScale);
    void submitViaIpAdapterDgl(const GenerationRequest& req,
                               const ComposedPrompt& composed,
                               const QString& checkpointAbsPath,
                               const QString& ipAdapterAbsPath,
                               const QString& clipVisionAbsPath,
                               int safeWidth,
                               int safeHeight,
                               bool useVaeTiling);
    static QString imageFileToBase64Png(const QString& path);

    QString m_runtimeDir;
    QString m_modelsDir;
    QString m_workDir;
    quint16 m_port = 18432;
    SafetySettings m_safety;

    QProcess* m_serverProcess = nullptr;
    QProcess* m_dglProcess = nullptr;
    QNetworkAccessManager m_nam;
    QTimer m_pollTimer;

    QString m_activeJobId;
    qint64 m_activeSeed = -1;
    QString m_dglOutputPath;
    bool m_dglCancelRequested = false;
    bool m_pendingResubmit = false;
    int m_serverStartWaitTries = 0;
};

} // namespace Imagine
