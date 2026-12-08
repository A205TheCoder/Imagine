#include "SdCppServerClient.h"
#include "ModelCatalog.h"

#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QUuid>

namespace Imagine {

SdCppServerClient::SdCppServerClient(const QString& runtimeDir,
                                     const QString& modelsDir,
                                     const QString& workDir,
                                     QObject* parent)
    : QObject(parent)
    , m_runtimeDir(runtimeDir)
    , m_modelsDir(modelsDir)
    , m_workDir(workDir) {
    m_pollTimer.setInterval(350);
    connect(&m_pollTimer, &QTimer::timeout, this, &SdCppServerClient::pollActiveJob);
}

SdCppServerClient::~SdCppServerClient() {
    m_pollTimer.stop();
    if (m_dglProcess) {
        m_dglProcess->blockSignals(true);
        if (m_dglProcess->state() != QProcess::NotRunning) {
            m_dglProcess->kill();
            m_dglProcess->waitForFinished(1000);
        }
    }
    if (m_serverProcess) {
        m_serverProcess->blockSignals(true);
    }
    stopServer();
}

QString SdCppServerClient::sdServerPath() const {
    return QDir(m_runtimeDir).filePath(QStringLiteral("sd-server.exe"));
}

QString SdCppServerClient::sdCliPath() const {
    return QDir(m_runtimeDir).filePath(QStringLiteral("sd-cli.exe"));
}

bool SdCppServerClient::isRuntimeAvailable() const {
    return QFileInfo::exists(sdServerPath()) && QFileInfo::exists(sdCliPath());
}

void SdCppServerClient::setSafetySettings(const SafetySettings& settings) {
    const bool needsRestart = isServerRunning()
                              && (m_safety.backendDevice != settings.backendDevice
                                  || qAbs(m_safety.maxVramGiB - settings.maxVramGiB) > 0.05
                                  || qAbs(m_safety.maxRamGiB - settings.maxRamGiB) > 0.1
                                  || m_safety.offloadToCpu != settings.offloadToCpu
                                  || m_safety.flashAttention != settings.flashAttention);
    m_safety = settings;
    if (needsRestart && !isBusy()) {
        restartServer();
    }
}

bool SdCppServerClient::isServerRunning() const {
    return m_serverProcess && m_serverProcess->state() == QProcess::Running;
}

QString SdCppServerClient::serverBaseUrl() const {
    return QStringLiteral("http://127.0.0.1:%1").arg(m_port);
}

bool SdCppServerClient::startServer() {
    if (isServerRunning()) return true;
    if (!QFileInfo::exists(sdServerPath())) {
        emit serverStateChanged(false, QStringLiteral("sd-server.exe missing in runtime/sdcpp"));
        return false;
    }

    if (!m_serverProcess) {
        m_serverProcess = new QProcess(this);
        m_serverProcess->setWorkingDirectory(m_workDir);
        connect(m_serverProcess, &QProcess::readyReadStandardOutput, this, [this]() {
            const QString txt = QString::fromUtf8(m_serverProcess->readAllStandardOutput()).trimmed();
            if (!txt.isEmpty()) emit serverLogLine(txt);
        });
        connect(m_serverProcess, &QProcess::readyReadStandardError, this, [this]() {
            const QString txt = QString::fromUtf8(m_serverProcess->readAllStandardError()).trimmed();
            if (!txt.isEmpty()) emit serverLogLine(txt);
        });
        connect(m_serverProcess, &QProcess::finished, this, [this](int code, QProcess::ExitStatus) {
            emit serverStateChanged(false, QStringLiteral("Inference server stopped (code %1)").arg(code));
        });
    }

    QStringList args;
    args << QStringLiteral("--listen-ip") << QStringLiteral("127.0.0.1")
         << QStringLiteral("--listen-port") << QString::number(m_port)
         << QStringLiteral("--model-dir") << m_modelsDir
         << QStringLiteral("--lora-model-dir") << QDir(m_modelsDir).filePath(QStringLiteral("loras"))
         << QStringLiteral("--hires-upscalers-dir") << QDir(m_modelsDir).filePath(QStringLiteral("upscalers"))
         << QStringLiteral("--output-dir") << QDir(m_workDir).filePath(QStringLiteral("outputs"))
         << QStringLiteral("--max-pending-jobs") << QStringLiteral("64");

    if (!m_safety.backendDevice.isEmpty()) {
        args << QStringLiteral("--backend") << m_safety.backendDevice;
    }
    if (m_safety.maxVramGiB > 0.1) {
        args << QStringLiteral("--max-vram") << QString::number(m_safety.maxVramGiB, 'f', 2);
    }
    if (m_safety.maxRamGiB > 0.5) {
        args << QStringLiteral("--max-ram") << QString::number(m_safety.maxRamGiB, 'f', 1);
    }
    if (m_safety.offloadToCpu) {
        args << QStringLiteral("--offload-to-cpu");
    }
    args << QStringLiteral("--flash-attn") << (m_safety.flashAttention ? QStringLiteral("on") : QStringLiteral("off"));

    m_serverProcess->start(sdServerPath(), args);
    if (!m_serverProcess->waitForStarted(3000)) {
        emit serverStateChanged(false, QStringLiteral("Failed to launch sd-server.exe"));
        return false;
    }

    emit serverStateChanged(
        true,
        QStringLiteral("Inference Server Ready (%1 | VRAM Cap %2 GiB)")
            .arg(m_safety.backendDevice.isEmpty() ? QStringLiteral("auto") : m_safety.backendDevice)
            .arg(m_safety.maxVramGiB, 0, 'f', 2));
    return true;
}

void SdCppServerClient::stopServer() {
    m_pollTimer.stop();
    if (m_serverProcess && m_serverProcess->state() != QProcess::NotRunning) {
        m_serverProcess->terminate();
        if (!m_serverProcess->waitForFinished(1500)) {
            m_serverProcess->kill();
            m_serverProcess->waitForFinished(1000);
        }
    }
}

bool SdCppServerClient::restartServer() {
    stopServer();
    return startServer();
}

void SdCppServerClient::submitImageJob(const GenerationRequest& req,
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
                                       double hiresScale) {
    if (!isRuntimeAvailable()) {
        emit jobFailed(QStringLiteral("stable-diffusion.cpp runtime not found in runtime/sdcpp."));
        return;
    }

    m_activeSeed = composed.resolvedSeed >= 0
                       ? composed.resolvedSeed
                       : static_cast<qint64>(QRandomGenerator::global()->bounded(1, 2147483640));

    // Use native DGL pipeline when a Character Reference Portrait + IP-Adapter weights are present.
    if (!composed.ipAdapterImagePath.isEmpty()
        && QFileInfo::exists(composed.ipAdapterImagePath)
        && !ipAdapterAbsPath.isEmpty()
        && !clipVisionAbsPath.isEmpty()
        && QFileInfo::exists(checkpointAbsPath)) {
        // Stop warm HTTP server first so RTX 3050 4 GB VRAM isn't shared across two engines simultaneously
        if (isServerRunning()) {
            stopServer();
        }
        submitViaIpAdapterDgl(req,
                              composed,
                              checkpointAbsPath,
                              ipAdapterAbsPath,
                              clipVisionAbsPath,
                              safeWidth,
                              safeHeight,
                              useVaeTiling);
        return;
    }

    if (!isServerRunning()) {
        if (!startServer()) {
            emit jobFailed(QStringLiteral("Could not start local inference server."));
            return;
        }
        // Brief startup settle before posting first HTTP job
        QTimer::singleShot(900, this, [this, req, composed, checkpointRelativeId, safeWidth, safeHeight,
                                       useVaeTiling, vaeTileSize, enableHires, hiresScale]() {
            submitViaHttpServer(req, composed, checkpointRelativeId, safeWidth, safeHeight,
                                useVaeTiling, vaeTileSize, enableHires, hiresScale);
        });
        return;
    }

    submitViaHttpServer(req, composed, checkpointRelativeId, safeWidth, safeHeight,
                        useVaeTiling, vaeTileSize, enableHires, hiresScale);
}

void SdCppServerClient::submitViaHttpServer(const GenerationRequest& req,
                                            const ComposedPrompt& composed,
                                            const QString& checkpointRelativeId,
                                            int safeWidth,
                                            int safeHeight,
                                            bool useVaeTiling,
                                            int vaeTileSize,
                                            bool enableHires,
                                            double hiresScale) {
    QJsonObject body;
    body.insert(QStringLiteral("prompt"), composed.positivePrompt);
    body.insert(QStringLiteral("negative_prompt"), composed.negativePrompt);
    body.insert(QStringLiteral("width"), safeWidth);
    body.insert(QStringLiteral("height"), safeHeight);
    body.insert(QStringLiteral("seed"), static_cast<qint64>(m_activeSeed));
    body.insert(QStringLiteral("batch_count"), qBound(1, req.batchCount, 8));
    body.insert(QStringLiteral("embed_image_metadata"), true);
    body.insert(QStringLiteral("preview"), QStringLiteral("proj"));
    body.insert(QStringLiteral("preview_interval"), 2);
    body.insert(QStringLiteral("output_format"), QStringLiteral("png"));

    if (!checkpointRelativeId.isEmpty()) {
        QJsonObject modelsObj;
        modelsObj.insert(QStringLiteral("model"), checkpointRelativeId);
        QJsonObject modelSel;
        const QString recipe = req.recipeId.isEmpty()
                                   ? ModelCatalog::inferRecipeForFilename(checkpointRelativeId)
                                   : req.recipeId;
        modelSel.insert(QStringLiteral("recipe"), recipe);
        modelSel.insert(QStringLiteral("models"), modelsObj);
        body.insert(QStringLiteral("model"), modelSel);
    }

    if (!composed.initImagePath.isEmpty() && QFileInfo::exists(composed.initImagePath)) {
        const QString b64 = imageFileToBase64Png(composed.initImagePath);
        if (!b64.isEmpty()) {
            body.insert(QStringLiteral("init_image"), b64);
            body.insert(QStringLiteral("strength"), qBound(0.15, composed.initStrength, 0.95));
        }
    }

    if (!composed.loraName.isEmpty()) {
        QJsonArray loras;
        QJsonObject l;
        l.insert(QStringLiteral("path"), composed.loraName);
        l.insert(QStringLiteral("multiplier"), composed.loraWeight);
        l.insert(QStringLiteral("is_high_noise"), false);
        loras.append(l);
        body.insert(QStringLiteral("lora"), loras);
    }

    QJsonObject guidance;
    guidance.insert(QStringLiteral("txt_cfg"), req.cfgScale);

    QJsonObject sampleParams;
    sampleParams.insert(QStringLiteral("sample_method"), req.sampler);
    sampleParams.insert(QStringLiteral("scheduler"), req.scheduler);
    sampleParams.insert(QStringLiteral("sample_steps"), qBound(1, req.steps, 100));
    sampleParams.insert(QStringLiteral("guidance"), guidance);
    body.insert(QStringLiteral("sample_params"), sampleParams);

    QJsonObject tiling;
    tiling.insert(QStringLiteral("enabled"), useVaeTiling);
    tiling.insert(QStringLiteral("tile_size_w"), vaeTileSize);
    tiling.insert(QStringLiteral("tile_size_h"), vaeTileSize);
    tiling.insert(QStringLiteral("target_overlap"), 0.5);
    body.insert(QStringLiteral("vae_tiling_params"), tiling);

    if (enableHires && hiresScale > 1.05) {
        QJsonObject hires;
        hires.insert(QStringLiteral("enabled"), true);
        hires.insert(QStringLiteral("upscaler"), QStringLiteral("Latent (bicubic)"));
        hires.insert(QStringLiteral("scale"), hiresScale);
        hires.insert(QStringLiteral("steps"), qMax(8, req.steps / 2));
        hires.insert(QStringLiteral("denoising_strength"), 0.52);
        body.insert(QStringLiteral("hires"), hires);
    }

    QNetworkRequest netReq(QUrl(serverBaseUrl() + QStringLiteral("/sdcpp/v1/img_gen")));
    netReq.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));

    QNetworkReply* reply = m_nam.post(netReq, QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        const QByteArray payload = reply->readAll();
        const auto err = reply->error();
        const QString errMsg = reply->errorString();
        reply->deleteLater();

        if (err != QNetworkReply::NoError && payload.isEmpty()) {
            emit jobFailed(QStringLiteral("Server connection error: %1").arg(errMsg));
            return;
        }
        const QJsonDocument doc = QJsonDocument::fromJson(payload);
        const QJsonObject obj = doc.object();
        if (obj.contains(QStringLiteral("id"))) {
            m_activeJobId = obj.value(QStringLiteral("id")).toString();
            emit jobProgress(QStringLiteral("queued"), 0, 0, QImage());
            m_pollTimer.start();
        } else {
            const QString apiErr = obj.value(QStringLiteral("error")).toString(
                obj.value(QStringLiteral("message")).toString(QString::fromUtf8(payload)));
            emit jobFailed(QStringLiteral("Generation rejected: %1").arg(apiErr));
        }
    });
}

void SdCppServerClient::pollActiveJob() {
    if (m_activeJobId.isEmpty()) {
        m_pollTimer.stop();
        return;
    }

    QNetworkRequest req(QUrl(serverBaseUrl() + QStringLiteral("/sdcpp/v1/jobs/") + m_activeJobId));
    QNetworkReply* reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        const QByteArray data = reply->readAll();
        const auto err = reply->error();
        reply->deleteLater();

        if (err != QNetworkReply::NoError && data.isEmpty()) {
            return; // transient poll error; next tick will recover or user can cancel
        }

        const QJsonObject obj = QJsonDocument::fromJson(data).object();
        const QString status = obj.value(QStringLiteral("status")).toString();

        const QJsonObject prog = obj.value(QStringLiteral("progress")).toObject();
        const QString stage = prog.value(QStringLiteral("stage")).toString(status);
        const int completed = prog.value(QStringLiteral("completed")).toInt(0);
        const int total = prog.value(QStringLiteral("total")).toInt(0);

        QImage previewImg;
        const QJsonObject prevObj = obj.value(QStringLiteral("preview")).toObject();
        if (!prevObj.isEmpty()) {
            const QString b64 = prevObj.value(QStringLiteral("b64_json")).toString();
            if (!b64.isEmpty()) {
                previewImg.loadFromData(QByteArray::fromBase64(b64.toLatin1()), "PNG");
            }
        }

        emit jobProgress(stage, completed, total, previewImg);

        if (status == QLatin1String("completed")) {
            m_pollTimer.stop();
            m_activeJobId.clear();

            QList<QImage> outImages;
            const QJsonArray arr = obj.value(QStringLiteral("result")).toObject()
                                       .value(QStringLiteral("images")).toArray();
            for (const QJsonValue& v : arr) {
                const QString b64 = v.toObject().value(QStringLiteral("b64_json")).toString();
                if (!b64.isEmpty()) {
                    QImage img;
                    if (img.loadFromData(QByteArray::fromBase64(b64.toLatin1()), "PNG")) {
                        outImages.append(img);
                    }
                }
            }
            if (outImages.isEmpty()) {
                emit jobFailed(QStringLiteral("Job completed but returned no images."));
            } else {
                emit jobCompleted(outImages, m_activeSeed);
            }
        } else if (status == QLatin1String("failed")) {
            m_pollTimer.stop();
            m_activeJobId.clear();
            const QJsonObject errObj = obj.value(QStringLiteral("error")).toObject();
            emit jobFailed(errObj.value(QStringLiteral("message")).toString(QStringLiteral("Unknown generation error")));
        } else if (status == QLatin1String("cancelled")) {
            m_pollTimer.stop();
            m_activeJobId.clear();
            emit jobCancelled();
        }
    });
}

void SdCppServerClient::submitViaIpAdapterDgl(const GenerationRequest& req,
                                              const ComposedPrompt& composed,
                                              const QString& checkpointAbsPath,
                                              const QString& ipAdapterAbsPath,
                                              const QString& clipVisionAbsPath,
                                              int safeWidth,
                                              int safeHeight,
                                              bool useVaeTiling) {
    const QString tmpDir = QDir(m_workDir).filePath(QStringLiteral("runtime/tmp"));
    QDir().mkpath(tmpDir);
    const QString dglPath = QDir(tmpDir).filePath(QStringLiteral("ip_adapter_run.dgl"));
    m_dglOutputPath = QDir(tmpDir).filePath(QStringLiteral("ip_out_%1.png").arg(QUuid::createUuid().toString(QUuid::Id128)));

    const bool isPlus = QFileInfo(ipAdapterAbsPath).fileName().contains(QStringLiteral("plus"), Qt::CaseInsensitive);
    const bool isSdxl = ModelCatalog::inferRecipeForFilename(QFileInfo(checkpointAbsPath).fileName()).contains(QStringLiteral("sdxl"));

    // Build safe DGL script using dynamic args (--dgl-arg) for prompts & paths
    QString script = QStringLiteral(
        "# version: 0.0.0\n"
        "var {\n"
        "    weights = \"\"\n"
        "    vision_encoder_path = \"\"\n"
        "    ip_adapter_path = \"\"\n"
        "    input_path = \"\"\n"
        "    output_path = \"output.png\"\n"
        "    prompt = \"\"\n"
        "    negative_prompt = \"\"\n"
        "    seed = 42\n"
        "    width = 512\n"
        "    height = 512\n"
        "    steps = 20\n"
        "    cfg_scale = 7.0\n"
        "    ip_strength = 0.65\n"
        "    method = \"euler_a\"\n"
        "    scheduler = \"karras\"\n"
        "}\n"
        "fn main() {\n"
        "    unet = load_unet(weights)\n"
        "    text = load_text_encoder(weights)\n"
        "    vae = load_vae(weights)\n"
        "    vision = load_vision_encoder(vision_encoder_path)\n"
        "    adapter = ip_adapter::load(ip_adapter_path, family = \"%1\")\n"
        "    reference = image::load(input_path)\n"
    ).arg(isSdxl ? QStringLiteral("sdxl") : QStringLiteral("sd1"));

    if (isPlus) {
        script += QStringLiteral(
            "    embedding = encode_vision(vision, reference)\n"
            "    positive_image = ip_adapter::project(adapter, embedding)\n"
            "    negative_embedding = encode_vision(vision, reference, zero_input = true)\n"
            "    negative_image = ip_adapter::project(adapter, negative_embedding)\n"
        );
    } else {
        script += QStringLiteral(
            "    embedding = encode_vision(vision, reference, pooled = true)\n"
            "    positive_image = ip_adapter::project(adapter, embedding)\n"
            "    negative_image = ip_adapter::project(adapter, tensor::zeros_like(embedding))\n"
        );
    }

    script += QStringLiteral(
        "    positive = ip_adapter::apply(encode_prompt(text, prompt, width = width, height = height), adapter, positive_image, strength = ip_strength)\n"
        "    negative = ip_adapter::apply(encode_prompt(text, negative_prompt, width = width, height = height), adapter, negative_image, strength = ip_strength)\n"
        "    pos = predictor(unet, positive, prediction = \"eps\")\n"
        "    neg = predictor(unet, negative, prediction = \"eps\")\n"
        "    base = tensor::zeros(latent_shape(vae, width = width, height = height))\n"
        "    guided = cfg(pos, neg, scale = cfg_scale)\n"
        "    sigmas = make_sigmas(guided, latent = base, scheduler = scheduler, steps = steps)\n"
        "    rng = make_rng(\"cuda\", seed = seed)\n"
        "    start = add_noise(guided, base, tensor::randn_like(base, rng = rng), sigma = sigmas[0])\n"
        "    latent = sample(start, sigmas, predict = guided, method = method, rng = rng)\n"
        "    image = vae_decode(vae, unet_to_vae_latents(vae, latent)%1)\n"
        "    image::save(output_path, image)\n"
        "    return { image = image }\n"
        "}\n"
    ).arg(useVaeTiling ? QStringLiteral(", tiling = tiling()") : QString());

    QFile df(dglPath);
    if (!df.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        emit jobFailed(QStringLiteral("Failed to write temporary IP-Adapter DGL script."));
        return;
    }
    df.write(script.toUtf8());
    df.close();

    if (!m_dglProcess) {
        m_dglProcess = new QProcess(this);
        m_dglProcess->setWorkingDirectory(m_workDir);
        connect(m_dglProcess, &QProcess::readyReadStandardError, this, [this]() {
            const QString txt = QString::fromUtf8(m_dglProcess->readAllStandardError());
            emit serverLogLine(txt.trimmed());
            static const QRegularExpression stepRx(QStringLiteral(R"((\d+)\s*/\s*(\d+))"));
            const auto m = stepRx.match(txt);
            if (m.hasMatch()) {
                emit jobProgress(QStringLiteral("ip_adapter_sampling"),
                                 m.captured(1).toInt(),
                                 m.captured(2).toInt(),
                                 QImage());
            }
        });
        connect(m_dglProcess, &QProcess::finished, this, [this](int exitCode, QProcess::ExitStatus) {
            if (m_dglCancelRequested) {
                m_dglCancelRequested = false;
                QFile::remove(m_dglOutputPath);
                emit jobCancelled();
                return;
            }
            QImage img;
            if (exitCode == 0 && QFileInfo::exists(m_dglOutputPath) && img.load(m_dglOutputPath)) {
                QFile::remove(m_dglOutputPath);
                emit jobCompleted({img}, m_activeSeed);
            } else {
                const QString out = QString::fromUtf8(m_dglProcess->readAllStandardOutput());
                emit jobFailed(QStringLiteral("IP-Adapter DGL generation failed (exit %1). %2").arg(exitCode).arg(out.left(240)));
            }
        });
    }

    m_dglCancelRequested = false;
    QStringList args;
    args << QStringLiteral("-M") << QStringLiteral("dgl")
         << QStringLiteral("--script") << dglPath
         << QStringLiteral("--dgl-arg") << QStringLiteral("weights=%1").arg(checkpointAbsPath)
         << QStringLiteral("--dgl-arg") << QStringLiteral("vision_encoder_path=%1").arg(clipVisionAbsPath)
         << QStringLiteral("--dgl-arg") << QStringLiteral("ip_adapter_path=%1").arg(ipAdapterAbsPath)
         << QStringLiteral("--dgl-arg") << QStringLiteral("input_path=%1").arg(composed.ipAdapterImagePath)
         << QStringLiteral("--dgl-arg") << QStringLiteral("output_path=%1").arg(m_dglOutputPath)
         << QStringLiteral("--dgl-arg") << QStringLiteral("prompt=%1").arg(composed.positivePrompt)
         << QStringLiteral("--dgl-arg") << QStringLiteral("negative_prompt=%1").arg(composed.negativePrompt)
         << QStringLiteral("--dgl-arg") << QStringLiteral("seed=%1").arg(m_activeSeed)
         << QStringLiteral("--dgl-arg") << QStringLiteral("width=%1").arg(safeWidth)
         << QStringLiteral("--dgl-arg") << QStringLiteral("height=%1").arg(safeHeight)
         << QStringLiteral("--dgl-arg") << QStringLiteral("steps=%1").arg(qBound(1, req.steps, 100))
         << QStringLiteral("--dgl-arg") << QStringLiteral("cfg_scale=%1").arg(req.cfgScale, 0, 'f', 2)
         << QStringLiteral("--dgl-arg") << QStringLiteral("ip_strength=%1").arg(composed.ipAdapterStrength, 0, 'f', 2)
         << QStringLiteral("--dgl-arg") << QStringLiteral("method=%1").arg(req.sampler)
         << QStringLiteral("--dgl-arg") << QStringLiteral("scheduler=%1").arg(req.scheduler);

    if (!m_safety.backendDevice.isEmpty()) {
        args << QStringLiteral("--backend") << m_safety.backendDevice;
    }
    if (m_safety.maxVramGiB > 0.1) {
        args << QStringLiteral("--max-vram") << QString::number(m_safety.maxVramGiB, 'f', 2);
    }
    if (m_safety.maxRamGiB > 0.5) {
        args << QStringLiteral("--max-ram") << QString::number(m_safety.maxRamGiB, 'f', 1);
    }
    if (m_safety.offloadToCpu) {
        args << QStringLiteral("--offload-to-cpu");
    }
    args << QStringLiteral("--flash-attn") << (m_safety.flashAttention ? QStringLiteral("on") : QStringLiteral("off"));

    emit jobProgress(QStringLiteral("ip_adapter_loading"), 0, req.steps, QImage());
    m_dglProcess->start(sdCliPath(), args);
}

void SdCppServerClient::cancelCurrentJob() {
    if (m_dglProcess && m_dglProcess->state() != QProcess::NotRunning) {
        m_dglCancelRequested = true;
        m_dglProcess->kill();
        return;
    }
    if (m_activeJobId.isEmpty()) return;

    QNetworkRequest req(QUrl(serverBaseUrl() + QStringLiteral("/sdcpp/v1/jobs/") + m_activeJobId + QStringLiteral("/cancel")));
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    QNetworkReply* reply = m_nam.post(req, QByteArray("{}"));
    connect(reply, &QNetworkReply::finished, reply, &QNetworkReply::deleteLater);
}

QString SdCppServerClient::imageFileToBase64Png(const QString& path) {
    QImage img(path);
    if (img.isNull()) return {};
    // Keep reference payloads reasonable for 4GB VRAM conditioning
    if (img.width() > 768 || img.height() > 768) {
        img = img.scaled(768, 768, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    QByteArray bytes;
    QBuffer buf(&bytes);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "PNG");
    return QString::fromLatin1(bytes.toBase64());
}

} // namespace Imagine
