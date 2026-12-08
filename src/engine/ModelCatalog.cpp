#include "ModelCatalog.h"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QNetworkRequest>

namespace Imagine {

ModelCatalog::ModelCatalog(const QString& modelsRootDir, QObject* parent)
    : QObject(parent), m_modelsRootDir(modelsRootDir) {
    ensureModelDirectories();
}

void ModelCatalog::ensureModelDirectories() {
    const QStringList subdirs = {
        QStringLiteral("checkpoints"),
        QStringLiteral("diffusion_models"),
        QStringLiteral("text_encoders"),
        QStringLiteral("vae"),
        QStringLiteral("clip_vision"),
        QStringLiteral("ipadapter"),
        QStringLiteral("loras"),
        QStringLiteral("upscalers"),
        QStringLiteral("controlnet")
    };
    for (const QString& sub : subdirs) {
        QDir().mkpath(QDir(m_modelsRootDir).filePath(sub));
    }
}

void ModelCatalog::scanLocalModels() {
    ensureModelDirectories();
    m_checkpoints.clear();
    m_loras.clear();
    m_ipAdapters.clear();
    m_clipVisions.clear();
    m_vaes.clear();
    m_upscalers.clear();

    scanCategory(QStringLiteral("checkpoints"), m_checkpoints);
    scanCategory(QStringLiteral("diffusion_models"), m_checkpoints);
    scanCategory(QStringLiteral("loras"), m_loras);
    scanCategory(QStringLiteral("ipadapter"), m_ipAdapters);
    scanCategory(QStringLiteral("clip_vision"), m_clipVisions);
    scanCategory(QStringLiteral("vae"), m_vaes);
    scanCategory(QStringLiteral("upscalers"), m_upscalers);

    emit catalogUpdated();
}

void ModelCatalog::scanCategory(const QString& subdir, QList<LocalModelEntry>& outList) {
    const QString dirPath = QDir(m_modelsRootDir).filePath(subdir);
    const QStringList filters = {
        QStringLiteral("*.safetensors"),
        QStringLiteral("*.gguf"),
        QStringLiteral("*.ckpt"),
        QStringLiteral("*.sft"),
        QStringLiteral("*.pt"),
        QStringLiteral("*.pth"),
        QStringLiteral("*.bin")
    };

    QDirIterator it(dirPath, filters, QDir::Files, QDirIterator::Subdirectories);
    const QDir rootDir(m_modelsRootDir);
    while (it.hasNext()) {
        const QString absPath = it.next();
        const QFileInfo fi(absPath);
        if (fi.size() < 1024) continue; // Ignore tiny broken/empty stubs

        LocalModelEntry entry;
        entry.absolutePath = absPath;
        entry.relativeId = QDir::fromNativeSeparators(rootDir.relativeFilePath(absPath));
        entry.displayName = fi.completeBaseName();
        entry.category = subdir;
        entry.sizeBytes = fi.size();
        entry.recipeId = inferRecipeForFilename(fi.fileName());
        outList.append(entry);
    }
}

QString ModelCatalog::inferRecipeForFilename(const QString& fileName) {
    const QString lower = fileName.toLower();
    if (lower.contains(QStringLiteral("sdxl-turbo")) || lower.contains(QStringLiteral("sdxl_turbo"))) {
        return QStringLiteral("sdxl-turbo");
    }
    if (lower.contains(QStringLiteral("sdxl")) || lower.contains(QStringLiteral("xl"))) {
        return QStringLiteral("sdxl-checkpoint");
    }
    if (lower.contains(QStringLiteral("sd-turbo")) || lower.contains(QStringLiteral("sd_turbo"))) {
        return QStringLiteral("sd-turbo");
    }
    if (lower.contains(QStringLiteral("sd2")) || lower.contains(QStringLiteral("v2-1")) || lower.contains(QStringLiteral("2.1"))) {
        return QStringLiteral("sd2-512-checkpoint");
    }
    return QStringLiteral("sd1-checkpoint");
}

QList<CuratedModelDownload> ModelCatalog::curatedDownloads() {
    return {
        {QStringLiteral("dreamshaper8"),
         QStringLiteral("DreamShaper 8 Pruned (FP16)"),
         QStringLiteral("checkpoints"),
         QStringLiteral("DreamShaper_8_pruned.safetensors"),
         QStringLiteral("https://huggingface.co/Lykon/DreamShaper/resolve/main/DreamShaper_8_pruned.safetensors"),
         QStringLiteral("~2.13 GB"),
         QStringLiteral("Image & Western Comic (Fastest & Safest on RTX 3050 4GB)"),
         true},
        {QStringLiteral("counterfeit25"),
         QStringLiteral("Counterfeit V2.5 (FP16)"),
         QStringLiteral("checkpoints"),
         QStringLiteral("Counterfeit-V2.5_fp16.safetensors"),
         QStringLiteral("https://huggingface.co/gsdf/Counterfeit-V2.5/resolve/main/Counterfeit-V2.5_fp16.safetensors"),
         QStringLiteral("~2.13 GB"),
         QStringLiteral("Manga & Anime Characters (Sharp Lineart, 4GB Safe)"),
         true},
        {QStringLiteral("comicdiffusion2"),
         QStringLiteral("Comic-Diffusion V2"),
         QStringLiteral("checkpoints"),
         QStringLiteral("comic-diffusion-V2.ckpt"),
         QStringLiteral("https://huggingface.co/ogkalu/Comic-Diffusion/resolve/main/comic-diffusion-V2.ckpt"),
         QStringLiteral("~2.13 GB"),
         QStringLiteral("Classic Western Comic Book Ink & Halftone"),
         true},
        {QStringLiteral("sd15base"),
         QStringLiteral("Stable Diffusion v1.5 Pruned EMA"),
         QStringLiteral("checkpoints"),
         QStringLiteral("v1-5-pruned-emaonly.safetensors"),
         QStringLiteral("https://huggingface.co/stable-diffusion-v1-5/stable-diffusion-v1-5/resolve/main/v1-5-pruned-emaonly.safetensors"),
         QStringLiteral("~4.27 GB"),
         QStringLiteral("General Base Model (Use with CPU Offload on 4GB)"),
         true},
        {QStringLiteral("ipadapter_plus_sd15"),
         QStringLiteral("IP-Adapter Plus SD1.5 (Character Lock)"),
         QStringLiteral("ipadapter"),
         QStringLiteral("ip-adapter-plus_sd15.safetensors"),
         QStringLiteral("https://huggingface.co/h94/IP-Adapter/resolve/main/models/ip-adapter-plus_sd15.safetensors"),
         QStringLiteral("~98 MB"),
         QStringLiteral("Constant Character Face/Outfit Conditioning (Requires CLIP Vision H)"),
         true},
        {QStringLiteral("clip_vision_h"),
         QStringLiteral("CLIP Vision ViT-H/14 (For IP-Adapter)"),
         QStringLiteral("clip_vision"),
         QStringLiteral("clip_vision_h.safetensors"),
         QStringLiteral("https://huggingface.co/h94/IP-Adapter/resolve/main/models/image_encoder/model.safetensors"),
         QStringLiteral("~2.53 GB"),
         QStringLiteral("Visual Encoder Required by IP-Adapter Character Lock"),
         true}
    };
}

void ModelCatalog::startDownload(const CuratedModelDownload& item) {
    if (m_activeReply) return;
    ensureModelDirectories();

    const QString destDir = QDir(m_modelsRootDir).filePath(item.category);
    QDir().mkpath(destDir);
    m_downloadFinalPath = QDir(destDir).filePath(item.filename);
    m_downloadTempPath = m_downloadFinalPath + QStringLiteral(".part");

    QFile::remove(m_downloadTempPath);
    m_downloadFile = new QFile(m_downloadTempPath, this);
    if (!m_downloadFile->open(QIODevice::WriteOnly)) {
        const QString err = m_downloadFile->errorString();
        delete m_downloadFile;
        m_downloadFile = nullptr;
        emit downloadFinished(false, QStringLiteral("Cannot open file for writing: %1").arg(err), QString());
        return;
    }

    QNetworkRequest req(QUrl(item.url));
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setRawHeader("User-Agent", "ImagineStudio/1.0");

    m_downloadStartMs = QDateTime::currentMSecsSinceEpoch();
    m_activeReply = m_nam.get(req);
    emit downloadStarted(item.title);

    connect(m_activeReply, &QNetworkReply::readyRead, this, [this]() {
        if (m_downloadFile && m_activeReply) {
            m_downloadFile->write(m_activeReply->readAll());
        }
    });

    connect(m_activeReply, &QNetworkReply::downloadProgress, this, [this](qint64 received, qint64 total) {
        const qint64 elapsedMs = qMax<qint64>(1, QDateTime::currentMSecsSinceEpoch() - m_downloadStartMs);
        const double mbPerSec = (static_cast<double>(received) / (1024.0 * 1024.0)) / (elapsedMs / 1000.0);
        const QString speed = QStringLiteral("%1 MB/s").arg(mbPerSec, 0, 'f', 2);
        emit downloadProgress(received, total, speed);
    });

    connect(m_activeReply, &QNetworkReply::finished, this, [this]() {
        QNetworkReply* reply = m_activeReply;
        m_activeReply = nullptr;

        if (m_downloadFile) {
            if (reply->bytesAvailable() > 0) {
                m_downloadFile->write(reply->readAll());
            }
            m_downloadFile->flush();
            m_downloadFile->close();
        }

        const bool ok = (reply->error() == QNetworkReply::NoError);
        const QString errStr = reply->errorString();
        reply->deleteLater();

        if (ok) {
            QFile::remove(m_downloadFinalPath);
            if (m_downloadFile && m_downloadFile->rename(m_downloadFinalPath)) {
                delete m_downloadFile;
                m_downloadFile = nullptr;
                scanLocalModels();
                emit downloadFinished(true, QStringLiteral("Downloaded successfully."), m_downloadFinalPath);
                return;
            }
        }

        if (m_downloadFile) {
            m_downloadFile->remove();
            delete m_downloadFile;
            m_downloadFile = nullptr;
        }
        emit downloadFinished(false, ok ? QStringLiteral("Failed to rename downloaded file.") : errStr, QString());
    });
}

void ModelCatalog::cancelDownload() {
    if (m_activeReply) {
        m_activeReply->abort();
    }
}

} // namespace Imagine
