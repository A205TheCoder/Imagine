#pragma once

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QObject>
#include <QFile>

namespace Imagine {

struct LocalModelEntry {
    QString relativeId;   // e.g. "checkpoints/DreamShaper_8_pruned.safetensors"
    QString displayName;
    QString category;     // checkpoints, diffusion_models, vae, clip_vision, ipadapter, loras, upscalers
    QString absolutePath;
    qint64 sizeBytes = 0;
    QString recipeId;     // inferred recipe e.g. "sd1-checkpoint", "sdxl-checkpoint"
};

struct CuratedModelDownload {
    QString id;
    QString title;
    QString category;     // target subfolder under models/
    QString filename;
    QString url;
    QString sizeLabel;
    QString recommendedFor;
    bool rtx3050Safe = true;
};

/**
 * Scans local model folders under C:\Imagine\models (plus custom paths)
 * and provides a streaming, cancellable Hugging Face model downloader.
 */
class ModelCatalog : public QObject {
    Q_OBJECT
public:
    explicit ModelCatalog(const QString& modelsRootDir, QObject* parent = nullptr);

    void ensureModelDirectories();
    void scanLocalModels();

    QString modelsRootDir() const { return m_modelsRootDir; }
    QList<LocalModelEntry> checkpoints() const { return m_checkpoints; }
    QList<LocalModelEntry> loras() const { return m_loras; }
    QList<LocalModelEntry> ipAdapters() const { return m_ipAdapters; }
    QList<LocalModelEntry> clipVisions() const { return m_clipVisions; }
    QList<LocalModelEntry> vaes() const { return m_vaes; }
    QList<LocalModelEntry> upscalers() const { return m_upscalers; }

    bool hasAnyCheckpoint() const { return !m_checkpoints.isEmpty(); }
    bool hasIpAdapterReady() const { return !m_ipAdapters.isEmpty() && !m_clipVisions.isEmpty(); }

    static QList<CuratedModelDownload> curatedDownloads();
    static QString inferRecipeForFilename(const QString& fileName);

    bool isDownloading() const { return m_activeReply != nullptr; }
    void startDownload(const CuratedModelDownload& item);
    void cancelDownload();

signals:
    void catalogUpdated();
    void downloadStarted(const QString& title);
    void downloadProgress(qint64 receivedBytes, qint64 totalBytes, const QString& speedText);
    void downloadFinished(bool success, const QString& message, const QString& savedPath);

private:
    void scanCategory(const QString& subdir, QList<LocalModelEntry>& outList);

    QString m_modelsRootDir;
    QList<LocalModelEntry> m_checkpoints;
    QList<LocalModelEntry> m_loras;
    QList<LocalModelEntry> m_ipAdapters;
    QList<LocalModelEntry> m_clipVisions;
    QList<LocalModelEntry> m_vaes;
    QList<LocalModelEntry> m_upscalers;

    QNetworkAccessManager m_nam;
    QNetworkReply* m_activeReply = nullptr;
    QFile* m_downloadFile = nullptr;
    QString m_downloadFinalPath;
    QString m_downloadTempPath;
    qint64 m_downloadStartMs = 0;
};

} // namespace Imagine
