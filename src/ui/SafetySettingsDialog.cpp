#include "SafetySettingsDialog.h"

#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTabWidget>
#include <QVBoxLayout>

namespace Imagine {

SafetySettingsDialog::SafetySettingsDialog(const SafetySettings& currentSafety,
                                           const GenerationParams& currentGen,
                                           const HardwareTelemetry& telemetry,
                                           ModelCatalog* catalog,
                                           QWidget* parent)
    : QDialog(parent), m_initial(currentSafety), m_telemetry(telemetry) {
    setWindowTitle(QStringLiteral("Settings — Generation & RTX 3050 Safety"));
    resize(580, 600);

    auto* root = new QVBoxLayout(this);

    const QString hwSummary = telemetry.nvidiaAvailable
                                  ? QStringLiteral("GPU: %1 (%2 / %3 MiB VRAM, %4°C) | RAM: %5 / %6 GiB")
                                        .arg(telemetry.gpuName)
                                        .arg(telemetry.vramUsedMiB)
                                        .arg(telemetry.vramTotalMiB)
                                        .arg(telemetry.gpuTempC)
                                        .arg(telemetry.ramUsedGiB, 0, 'f', 1)
                                        .arg(telemetry.ramTotalGiB, 0, 'f', 1)
                                  : QStringLiteral("GPU Info: %1").arg(telemetry.gpuName);
    auto* hwLabel = new QLabel(hwSummary, this);
    hwLabel->setWordWrap(true);
    hwLabel->setStyleSheet(QStringLiteral("color:#1e40af; font-weight:600; padding:8px; background:#eff6ff; border:1px solid #bfdbfe; border-radius:8px;"));
    root->addWidget(hwLabel);

    auto* tabs = new QTabWidget(this);
    root->addWidget(tabs, 1);

    // ==================== TAB 1: GENERATION & MODEL ====================
    auto* genTab = new QWidget(this);
    auto* genForm = new QFormLayout(genTab);

    m_modelCombo = new QComboBox(this);
    if (catalog) {
        for (const auto& e : catalog->checkpoints()) {
            m_modelCombo->addItem(QStringLiteral("%1 (%2)").arg(e.displayName, e.recipeId), e.relativeId);
        }
    }
    if (m_modelCombo->count() == 0) {
        m_modelCombo->addItem(QStringLiteral("(No Checkpoint Installed — Open Models Manager)"), QString());
    } else {
        const int idx = m_modelCombo->findData(currentGen.modelRelativeId);
        if (idx >= 0) m_modelCombo->setCurrentIndex(idx);
    }

    m_negPromptEdit = new QPlainTextEdit(currentGen.negativePrompt, this);
    m_negPromptEdit->setPlaceholderText(QStringLiteral("Optional negative prompt..."));
    m_negPromptEdit->setMaximumHeight(64);

    m_stepsSpin = new QSpinBox(this);
    m_stepsSpin->setRange(1, 100);
    m_stepsSpin->setValue(currentGen.steps);

    m_cfgSpin = new QDoubleSpinBox(this);
    m_cfgSpin->setRange(1.0, 20.0);
    m_cfgSpin->setSingleStep(0.5);
    m_cfgSpin->setValue(currentGen.cfgScale);

    m_samplerCombo = new QComboBox(this);
    m_samplerCombo->addItems({QStringLiteral("euler_a"), QStringLiteral("dpm++2m"), QStringLiteral("euler"), QStringLiteral("dpm++2s_a"), QStringLiteral("lcm")});
    m_samplerCombo->setCurrentText(currentGen.sampler);

    m_schedulerCombo = new QComboBox(this);
    m_schedulerCombo->addItems({QStringLiteral("karras"), QStringLiteral("discrete"), QStringLiteral("normal"), QStringLiteral("exponential"), QStringLiteral("simple")});
    m_schedulerCombo->setCurrentText(currentGen.scheduler);

    m_seedSpin = new QSpinBox(this);
    m_seedSpin->setRange(-1, 2147483640);
    m_seedSpin->setValue(static_cast<int>(qBound(qint64{-1}, currentGen.seed, qint64{2147483640})));
    m_seedSpin->setSpecialValueText(QStringLiteral("-1 (Random / Character Seed Lock)"));

    m_loraCombo = new QComboBox(this);
    m_loraCombo->addItem(QStringLiteral("None"), QString());
    if (catalog) {
        for (const auto& l : catalog->loras()) {
            m_loraCombo->addItem(l.displayName, l.relativeId);
        }
    }
    const int loraIdx = m_loraCombo->findData(currentGen.loraRelativeId);
    if (loraIdx >= 0) m_loraCombo->setCurrentIndex(loraIdx);

    m_loraWeightSpin = new QDoubleSpinBox(this);
    m_loraWeightSpin->setRange(0.0, 1.5);
    m_loraWeightSpin->setSingleStep(0.05);
    m_loraWeightSpin->setValue(currentGen.loraWeight);

    auto* initRow = new QHBoxLayout();
    m_initImgEdit = new QLineEdit(currentGen.initImagePath, this);
    m_initImgEdit->setPlaceholderText(QStringLiteral("Optional Img2Img reference image..."));
    auto* browseBtn = new QPushButton(QStringLiteral("Browse..."), this);
    m_initStrengthSpin = new QDoubleSpinBox(this);
    m_initStrengthSpin->setRange(0.15, 0.95);
    m_initStrengthSpin->setSingleStep(0.05);
    m_initStrengthSpin->setValue(currentGen.initStrength);
    initRow->addWidget(m_initImgEdit, 1);
    initRow->addWidget(browseBtn);
    initRow->addWidget(m_initStrengthSpin);

    genForm->addRow(QStringLiteral("Active Model:"), m_modelCombo);
    genForm->addRow(QStringLiteral("Negative Prompt:"), m_negPromptEdit);
    genForm->addRow(QStringLiteral("Sampling Steps:"), m_stepsSpin);
    genForm->addRow(QStringLiteral("CFG Scale:"), m_cfgSpin);
    genForm->addRow(QStringLiteral("Sampler:"), m_samplerCombo);
    genForm->addRow(QStringLiteral("Scheduler:"), m_schedulerCombo);
    genForm->addRow(QStringLiteral("Seed:"), m_seedSpin);
    genForm->addRow(QStringLiteral("LoRA:"), m_loraCombo);
    genForm->addRow(QStringLiteral("LoRA Weight:"), m_loraWeightSpin);
    genForm->addRow(QStringLiteral("Img2Img Image:"), initRow);
    tabs->addTab(genTab, QStringLiteral("Model & Sampler"));

    // ==================== TAB 2: RTX 3050 SAFETY ====================
    auto* safetyTab = new QWidget(this);
    auto* form = new QFormLayout(safetyTab);

    m_presetCombo = new QComboBox(this);
    m_presetCombo->addItem(QStringLiteral("RTX 3050 Strict (4 GB Safe — Recommended)"), static_cast<int>(SafetyPreset::Rtx3050Strict));
    m_presetCombo->addItem(QStringLiteral("RTX 3050 Balanced (Higher Speed)"), static_cast<int>(SafetyPreset::Rtx3050Balanced));
    m_presetCombo->addItem(QStringLiteral("Custom / Manual"), static_cast<int>(SafetyPreset::Custom));

    m_deviceCombo = new QComboBox(this);
    m_deviceCombo->setEditable(true);
    if (!telemetry.detectedVulkanDevice.isEmpty()) {
        m_deviceCombo->addItem(QStringLiteral("%1 (Auto NVIDIA)").arg(telemetry.detectedVulkanDevice),
                               telemetry.detectedVulkanDevice);
    }
    for (const QString& d : telemetry.detectedDevices) {
        const QString id = d.section(QLatin1Char(' '), 0, 0).toLower();
        if (m_deviceCombo->findData(id) < 0) {
            m_deviceCombo->addItem(d, id);
        }
    }
    if (!currentSafety.backendDevice.isEmpty()) {
        const int idx = m_deviceCombo->findData(currentSafety.backendDevice);
        if (idx >= 0) m_deviceCombo->setCurrentIndex(idx);
        else m_deviceCombo->setEditText(currentSafety.backendDevice);
    }

    m_maxVramSpin = new QDoubleSpinBox(this);
    m_maxVramSpin->setRange(1.0, 24.0);
    m_maxVramSpin->setSingleStep(0.1);
    m_maxVramSpin->setSuffix(QStringLiteral(" GiB"));

    m_maxRamSpin = new QDoubleSpinBox(this);
    m_maxRamSpin->setRange(2.0, 64.0);
    m_maxRamSpin->setSingleStep(0.5);
    m_maxRamSpin->setSuffix(QStringLiteral(" GiB"));

    m_offloadCheck = new QCheckBox(QStringLiteral("Offload model weights to System RAM (--offload-to-cpu)"), this);
    m_flashAttnCheck = new QCheckBox(QStringLiteral("Enable Flash Attention (--flash-attn on)"), this);
    m_vaeTilingCheck = new QCheckBox(QStringLiteral("Always enable VAE Spatial Tiling (--vae-tiling)"), this);

    m_tileSizeSpin = new QSpinBox(this);
    m_tileSizeSpin->setRange(128, 512);
    m_tileSizeSpin->setSingleStep(64);
    m_tileSizeSpin->setSuffix(QStringLiteral(" px"));

    auto* maxResRow = new QHBoxLayout();
    m_maxWidthSpin = new QSpinBox(this);
    m_maxWidthSpin->setRange(256, 4096);
    m_maxWidthSpin->setSingleStep(64);
    m_maxHeightSpin = new QSpinBox(this);
    m_maxHeightSpin->setRange(256, 4096);
    m_maxHeightSpin->setSingleStep(64);
    maxResRow->addWidget(m_maxWidthSpin);
    maxResRow->addWidget(new QLabel(QStringLiteral("x"), this));
    maxResRow->addWidget(m_maxHeightSpin);

    m_autoDownscaleCheck = new QCheckBox(QStringLiteral("Auto-fit oversized requests into safe base + tiled hires"), this);

    m_thermalSpin = new QSpinBox(this);
    m_thermalSpin->setRange(65, 95);
    m_thermalSpin->setSuffix(QStringLiteral(" °C"));

    m_minFreeVramSpin = new QSpinBox(this);
    m_minFreeVramSpin->setRange(100, 2000);
    m_minFreeVramSpin->setSingleStep(50);
    m_minFreeVramSpin->setSuffix(QStringLiteral(" MiB"));

    m_cooldownMsSpin = new QSpinBox(this);
    m_cooldownMsSpin->setRange(0, 5000);
    m_cooldownMsSpin->setSingleStep(50);
    m_cooldownMsSpin->setSuffix(QStringLiteral(" ms"));

    m_allowUnsafeCheck = new QCheckBox(QStringLiteral("Disable safety clamping (unsafe on 4 GB VRAM)"), this);

    form->addRow(QStringLiteral("Safety Profile:"), m_presetCombo);
    form->addRow(QStringLiteral("Vulkan Backend:"), m_deviceCombo);
    form->addRow(QStringLiteral("Max Managed VRAM:"), m_maxVramSpin);
    form->addRow(QStringLiteral("Max Managed RAM:"), m_maxRamSpin);
    form->addRow(QString(), m_offloadCheck);
    form->addRow(QString(), m_flashAttnCheck);
    form->addRow(QString(), m_vaeTilingCheck);
    form->addRow(QStringLiteral("VAE Tile Size:"), m_tileSizeSpin);
    form->addRow(QStringLiteral("Safe Base Max Res:"), maxResRow);
    form->addRow(QString(), m_autoDownscaleCheck);
    form->addRow(QStringLiteral("Thermal Pause At:"), m_thermalSpin);
    form->addRow(QStringLiteral("Min Free VRAM:"), m_minFreeVramSpin);
    form->addRow(QStringLiteral("Batch Cooldown:"), m_cooldownMsSpin);
    form->addRow(QString(), m_allowUnsafeCheck);
    tabs->addTab(safetyTab, QStringLiteral("RTX 3050 Safety Guard"));

    auto* btnRow = new QHBoxLayout();
    btnRow->addStretch(1);
    auto* cancelBtn = new QPushButton(QStringLiteral("Cancel"), this);
    auto* applyBtn = new QPushButton(QStringLiteral("Apply & Save"), this);
    applyBtn->setObjectName(QStringLiteral("PrimaryBtn"));
    btnRow->addWidget(cancelBtn);
    btnRow->addWidget(applyBtn);
    root->addLayout(btnRow);

    applyPresetToControls(currentSafety);

    connect(browseBtn, &QPushButton::clicked, this, [this]() {
        const QString p = QFileDialog::getOpenFileName(this, QStringLiteral("Select Img2Img Image"), QString(), QStringLiteral("Images (*.png *.jpg *.jpeg *.webp)"));
        if (!p.isEmpty()) m_initImgEdit->setText(p);
    });
    connect(m_presetCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &SafetySettingsDialog::onPresetChanged);
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    connect(applyBtn, &QPushButton::clicked, this, &QDialog::accept);
}

void SafetySettingsDialog::onPresetChanged(int index) {
    const auto p = static_cast<SafetyPreset>(m_presetCombo->itemData(index).toInt());
    if (p == SafetyPreset::Rtx3050Strict) {
        SafetySettings s = SafetySettings::rtx3050StrictDefaults();
        s.backendDevice = m_initial.backendDevice;
        applyPresetToControls(s);
    } else if (p == SafetyPreset::Rtx3050Balanced) {
        SafetySettings s = SafetySettings::rtx3050BalancedDefaults();
        s.backendDevice = m_initial.backendDevice;
        applyPresetToControls(s);
    }
}

void SafetySettingsDialog::applyPresetToControls(const SafetySettings& s) {
    const int pIdx = m_presetCombo->findData(static_cast<int>(s.preset));
    if (pIdx >= 0) {
        m_presetCombo->blockSignals(true);
        m_presetCombo->setCurrentIndex(pIdx);
        m_presetCombo->blockSignals(false);
    }
    m_maxVramSpin->setValue(s.maxVramGiB);
    m_maxRamSpin->setValue(s.maxRamGiB);
    m_offloadCheck->setChecked(s.offloadToCpu);
    m_flashAttnCheck->setChecked(s.flashAttention);
    m_vaeTilingCheck->setChecked(s.forceVaeTiling);
    m_tileSizeSpin->setValue(s.vaeTileSize);
    m_maxWidthSpin->setValue(s.maxSafeWidth);
    m_maxHeightSpin->setValue(s.maxSafeHeight);
    m_autoDownscaleCheck->setChecked(s.autoSafeDownscale);
    m_thermalSpin->setValue(s.thermalPauseTempC);
    m_minFreeVramSpin->setValue(s.minFreeVramMiB);
    m_cooldownMsSpin->setValue(s.batchCooldownMs);
    m_allowUnsafeCheck->setChecked(s.allowUnsafeOverrides);
}

SafetySettings SafetySettingsDialog::resultSettings() const {
    SafetySettings s;
    s.preset = static_cast<SafetyPreset>(m_presetCombo->currentData().toInt());
    const QString dataDev = m_deviceCombo->currentData().toString();
    s.backendDevice = dataDev.isEmpty() ? m_deviceCombo->currentText().section(QLatin1Char(' '), 0, 0).toLower() : dataDev;
    s.maxVramGiB = m_maxVramSpin->value();
    s.maxRamGiB = m_maxRamSpin->value();
    s.offloadToCpu = m_offloadCheck->isChecked();
    s.flashAttention = m_flashAttnCheck->isChecked();
    s.forceVaeTiling = m_vaeTilingCheck->isChecked();
    s.vaeTileSize = m_tileSizeSpin->value();
    s.maxSafeWidth = m_maxWidthSpin->value();
    s.maxSafeHeight = m_maxHeightSpin->value();
    s.autoSafeDownscale = m_autoDownscaleCheck->isChecked();
    s.thermalPauseTempC = m_thermalSpin->value();
    s.minFreeVramMiB = m_minFreeVramSpin->value();
    s.batchCooldownMs = m_cooldownMsSpin->value();
    s.allowUnsafeOverrides = m_allowUnsafeCheck->isChecked();
    return s;
}

GenerationParams SafetySettingsDialog::resultGenParams() const {
    GenerationParams g;
    g.modelRelativeId = m_modelCombo->currentData().toString();
    g.negativePrompt = m_negPromptEdit->toPlainText().trimmed();
    g.steps = m_stepsSpin->value();
    g.cfgScale = m_cfgSpin->value();
    g.sampler = m_samplerCombo->currentText();
    g.scheduler = m_schedulerCombo->currentText();
    g.seed = m_seedSpin->value();
    g.loraRelativeId = m_loraCombo->currentData().toString();
    g.loraWeight = m_loraWeightSpin->value();
    g.initImagePath = m_initImgEdit->text().trimmed();
    g.initStrength = m_initStrengthSpin->value();
    return g;
}

} // namespace Imagine
