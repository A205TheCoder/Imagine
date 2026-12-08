#include "GpuSafetyMonitor.h"

#include <QRegularExpression>
#include <QtMath>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace Imagine {

GpuSafetyMonitor::GpuSafetyMonitor(QObject* parent) : QObject(parent) {
    connect(&m_timer, &QTimer::timeout, this, &GpuSafetyMonitor::pollNow);
}

GpuSafetyMonitor::~GpuSafetyMonitor() {
    stopMonitoring();
}

void GpuSafetyMonitor::startMonitoring(int intervalMs) {
    m_timer.setInterval(qMax(1000, intervalMs));
    m_timer.start();
    pollNow();
}

void GpuSafetyMonitor::stopMonitoring() {
    m_timer.stop();
    if (m_smiProcess) {
        m_smiProcess->blockSignals(true);
        if (m_smiProcess->state() != QProcess::NotRunning) {
            m_smiProcess->kill();
            m_smiProcess->waitForFinished(500);
        }
    }
    if (m_devProcess) {
        m_devProcess->blockSignals(true);
        if (m_devProcess->state() != QProcess::NotRunning) {
            m_devProcess->kill();
            m_devProcess->waitForFinished(500);
        }
    }
}

void GpuSafetyMonitor::pollNow() {
    if (m_smiProcess && m_smiProcess->state() != QProcess::NotRunning) {
        return;
    }
    if (!m_smiProcess) {
        m_smiProcess = new QProcess(this);
        connect(m_smiProcess, &QProcess::finished, this, [this](int exitCode, QProcess::ExitStatus) {
            HardwareTelemetry next = m_telemetry;
            updateSystemRam(next);
            if (exitCode == 0) {
                const QString out = QString::fromUtf8(m_smiProcess->readAllStandardOutput()).trimmed();
                const QString firstLine = out.section(QLatin1Char('\n'), 0, 0).trimmed();
                parseNvidiaSmiCsv(firstLine, next);
            } else {
                next.nvidiaAvailable = false;
                if (next.gpuName.startsWith(QStringLiteral("Detecting"))) {
                    next.gpuName = QStringLiteral("No nvidia-smi detected");
                }
            }
            m_telemetry = next;
            emit telemetryUpdated(m_telemetry);
        });
    }

    m_smiProcess->start(
        QStringLiteral("nvidia-smi"),
        {QStringLiteral("--query-gpu=name,memory.used,memory.total,temperature.gpu,utilization.gpu"),
         QStringLiteral("--format=csv,noheader,nounits")});
}

void GpuSafetyMonitor::detectComputeDevices(const QString& sdCliPath) {
    if (sdCliPath.isEmpty()) return;
    if (m_devProcess && m_devProcess->state() != QProcess::NotRunning) return;

    if (!m_devProcess) {
        m_devProcess = new QProcess(this);
        connect(m_devProcess, &QProcess::finished, this, [this](int, QProcess::ExitStatus) {
            const QString combined = QString::fromUtf8(m_devProcess->readAllStandardOutput())
                                     + QLatin1Char('\n')
                                     + QString::fromUtf8(m_devProcess->readAllStandardError());
            QStringList devices;
            const QString preferred = detectPreferredNvidiaVulkanId(combined, &devices);
            m_telemetry.detectedVulkanDevice = preferred;
            m_telemetry.detectedDevices = devices;
            emit devicesDetected(preferred, devices);
            emit telemetryUpdated(m_telemetry);
        });
    }
    m_devProcess->start(sdCliPath, {QStringLiteral("--list-devices")});
}

bool GpuSafetyMonitor::isSafeToGenerate(const SafetySettings& settings, QString* pauseReason) const {
    if (!m_telemetry.nvidiaAvailable || settings.allowUnsafeOverrides) {
        return true;
    }
    if (m_telemetry.gpuTempC > 0 && m_telemetry.gpuTempC >= settings.thermalPauseTempC) {
        if (pauseReason) {
            *pauseReason = QStringLiteral("Thermal guard active: GPU is %1°C (limit %2°C). Cooling down...")
                               .arg(m_telemetry.gpuTempC)
                               .arg(settings.thermalPauseTempC);
        }
        return false;
    }
    if (m_telemetry.vramTotalMiB > 0 && m_telemetry.vramFreeMiB() < settings.minFreeVramMiB) {
        if (pauseReason) {
            *pauseReason = QStringLiteral("VRAM guard active: Only %1 MiB free (need %2 MiB headroom for Windows/Qt).")
                               .arg(m_telemetry.vramFreeMiB())
                               .arg(settings.minFreeVramMiB);
        }
        return false;
    }
    return true;
}

bool GpuSafetyMonitor::parseNvidiaSmiCsv(const QString& line, HardwareTelemetry& telemetry) {
    const QStringList parts = line.split(QLatin1Char(','));
    if (parts.size() < 5) return false;

    bool ok1 = false, ok2 = false, ok3 = false, ok4 = false;
    const QString name = parts[0].trimmed();
    const int used = parts[1].trimmed().toInt(&ok1);
    const int total = parts[2].trimmed().toInt(&ok2);
    const int temp = parts[3].trimmed().toInt(&ok3);
    const int util = parts[4].trimmed().toInt(&ok4);
    if (!ok1 || !ok2) return false;

    telemetry.nvidiaAvailable = true;
    telemetry.gpuName = name;
    telemetry.vramUsedMiB = used;
    telemetry.vramTotalMiB = total;
    telemetry.gpuTempC = ok3 ? temp : 0;
    telemetry.gpuUtilPercent = ok4 ? util : 0;

    if (total > 0 && total <= 4608 && (total - used) < 400) {
        telemetry.warningText = QStringLiteral("Low VRAM headroom (%1 MiB free)").arg(total - used);
    } else if (telemetry.gpuTempC >= 83) {
        telemetry.warningText = QStringLiteral("High GPU Temp (%1°C)").arg(telemetry.gpuTempC);
    } else {
        telemetry.warningText.clear();
    }
    return true;
}

QString GpuSafetyMonitor::detectPreferredNvidiaVulkanId(const QString& listDevicesOutput,
                                                        QStringList* allLines) {
    QString firstVulkan;
    QString nvidiaVulkan;
    const QStringList lines = listDevicesOutput.split(QRegularExpression(QStringLiteral("[\r\n]+")),
                                                      Qt::SkipEmptyParts);
    static const QRegularExpression devRegex(QStringLiteral(R"(^(Vulkan\d+|CUDA\d+|CPU)\s+(.+)$)"),
                                             QRegularExpression::CaseInsensitiveOption);

    for (const QString& raw : lines) {
        const QString line = raw.trimmed();
        const QRegularExpressionMatch m = devRegex.match(line);
        if (!m.hasMatch()) continue;

        const QString devId = m.captured(1);
        const QString desc = m.captured(2).trimmed();
        if (allLines) {
            allLines->append(QStringLiteral("%1 (%2)").arg(devId, desc));
        }
        if (devId.startsWith(QStringLiteral("Vulkan"), Qt::CaseInsensitive)) {
            if (firstVulkan.isEmpty()) firstVulkan = devId.toLower();
            if (desc.contains(QStringLiteral("NVIDIA"), Qt::CaseInsensitive)
                || desc.contains(QStringLiteral("RTX"), Qt::CaseInsensitive)
                || desc.contains(QStringLiteral("GeForce"), Qt::CaseInsensitive)) {
                nvidiaVulkan = devId.toLower();
            }
        }
    }
    return !nvidiaVulkan.isEmpty() ? nvidiaVulkan : firstVulkan;
}

SafeDimensionPlan GpuSafetyMonitor::planSafeDimensions(int requestedW,
                                                       int requestedH,
                                                       const SafetySettings& settings) {
    SafeDimensionPlan plan;
    auto align8 = [](int v) -> int {
        return qMax(256, ((v + 4) / 8) * 8);
    };

    int w = align8(requestedW);
    int h = align8(requestedH);
    plan.useVaeTiling = settings.forceVaeTiling || (w * h > 512 * 512);
    plan.vaeTileSize = qBound(128, settings.vaeTileSize, 512);

    if (!settings.allowUnsafeOverrides && settings.preset != SafetyPreset::Custom) {
        const bool exceeds = (w > settings.maxSafeWidth || h > settings.maxSafeHeight);
        if (exceeds && settings.autoSafeDownscale) {
            const double scaleW = static_cast<double>(settings.maxSafeWidth) / w;
            const double scaleH = static_cast<double>(settings.maxSafeHeight) / h;
            const double scale = qMin(scaleW, scaleH);

            const int safeW = align8(qRound(w * scale));
            const int safeH = align8(qRound(h * scale));

            plan.width = safeW;
            plan.height = safeH;
            plan.useVaeTiling = true;
            // Allow safe tiled hires up to 1.5x without overwhelming 4 GB VRAM
            const double requestedRatio = qMax(static_cast<double>(w) / safeW,
                                               static_cast<double>(h) / safeH);
            if (requestedRatio > 1.05) {
                plan.enableHiresPass = true;
                plan.hiresScale = qMin(1.5, requestedRatio);
                plan.notice = QStringLiteral(
                    "RTX 3050 Guard: Base generation adjusted %1x%2 -> %3x%4 with VAE tiling + %5x hires.")
                                  .arg(w)
                                  .arg(h)
                                  .arg(safeW)
                                  .arg(safeH)
                                  .arg(plan.hiresScale, 0, 'f', 2);
            } else {
                plan.notice = QStringLiteral(
                    "RTX 3050 Guard: Dimensions clamped to safe %1x%2 with VAE tiling.")
                                  .arg(safeW)
                                  .arg(safeH);
            }
            return plan;
        }
    }

    plan.width = w;
    plan.height = h;
    return plan;
}

void GpuSafetyMonitor::updateSystemRam(HardwareTelemetry& t) const {
#ifdef Q_OS_WIN
    MEMORYSTATUSEX mem;
    mem.dwLength = sizeof(mem);
    if (GlobalMemoryStatusEx(&mem)) {
        const double totalGiB = static_cast<double>(mem.ullTotalPhys) / (1024.0 * 1024.0 * 1024.0);
        const double availGiB = static_cast<double>(mem.ullAvailPhys) / (1024.0 * 1024.0 * 1024.0);
        t.ramTotalGiB = totalGiB;
        t.ramUsedGiB = qMax(0.0, totalGiB - availGiB);
    }
#else
    Q_UNUSED(t);
#endif
}

} // namespace Imagine
