#include "ModelManagerDialog.h"

#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QMessageBox>
#include <QUrl>
#include <QVBoxLayout>

namespace Imagine {

ModelManagerDialog::ModelManagerDialog(ModelCatalog* catalog, QWidget* parent)
    : QDialog(parent), m_catalog(catalog) {
    setWindowTitle(QStringLiteral("Model Manager — Local & RTX 3050 4GB-Safe Packs"));
    resize(860, 640);

    auto* root = new QVBoxLayout(this);

    auto* localBox = new QGroupBox(QStringLiteral("Installed Local Models"), this);
    auto* localLayout = new QVBoxLayout(localBox);

    m_localTable = new QTableWidget(0, 4, this);
    m_localTable->setHorizontalHeaderLabels({
        QStringLiteral("Category"),
        QStringLiteral("Model Name"),
        QStringLiteral("Recipe"),
        QStringLiteral("Size")
    });
    m_localTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_localTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_localTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    localLayout->addWidget(m_localTable);

    auto* localBtnRow = new QHBoxLayout();
    auto* importBtn = new QPushButton(QStringLiteral("Import Local Model (.safetensors / .gguf / .ckpt)..."), this);
    importBtn->setObjectName(QStringLiteral("PrimaryBtn"));
    auto* openFolderBtn = new QPushButton(QStringLiteral("Open models/ Folder"), this);
    auto* rescanBtn = new QPushButton(QStringLiteral("Rescan"), this);
    localBtnRow->addWidget(importBtn);
    localBtnRow->addWidget(openFolderBtn);
    localBtnRow->addStretch(1);
    localBtnRow->addWidget(rescanBtn);
    localLayout->addLayout(localBtnRow);
    root->addWidget(localBox, 1);

    auto* curatedBox = new QGroupBox(QStringLiteral("1-Click RTX 3050 (4 GB VRAM) Safe Downloads"), this);
    auto* curatedLayout = new QVBoxLayout(curatedBox);

    const auto curated = ModelCatalog::curatedDownloads();
    m_curatedTable = new QTableWidget(curated.size(), 5, this);
    m_curatedTable->setHorizontalHeaderLabels({
        QStringLiteral("Model Pack"),
        QStringLiteral("Best For"),
        QStringLiteral("Size"),
        QStringLiteral("Folder"),
        QStringLiteral("Action")
    });
    m_curatedTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_curatedTable->setEditTriggers(QAbstractItemView::NoEditTriggers);

    for (int i = 0; i < curated.size(); ++i) {
        const auto& item = curated[i];
        m_curatedTable->setItem(i, 0, new QTableWidgetItem(item.title));
        m_curatedTable->setItem(i, 1, new QTableWidgetItem(item.recommendedFor));
        m_curatedTable->setItem(i, 2, new QTableWidgetItem(item.sizeLabel));
        m_curatedTable->setItem(i, 3, new QTableWidgetItem(item.category));

        auto* dlBtn = new QPushButton(QStringLiteral("Download"), this);
        dlBtn->setObjectName(QStringLiteral("PrimaryBtn"));
        connect(dlBtn, &QPushButton::clicked, this, [this, i]() { onDownloadClicked(i); });
        m_curatedTable->setCellWidget(i, 4, dlBtn);
    }
    curatedLayout->addWidget(m_curatedTable);

    auto* progRow = new QHBoxLayout();
    m_statusLabel = new QLabel(QStringLiteral("Ready. Download a checkpoint (e.g., DreamShaper 8 or Counterfeit V2.5) to begin generating."), this);
    m_progressBar = new QProgressBar(this);
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);
    m_cancelBtn = new QPushButton(QStringLiteral("Cancel"), this);
    m_cancelBtn->setEnabled(false);
    progRow->addWidget(m_statusLabel, 1);
    progRow->addWidget(m_progressBar, 1);
    progRow->addWidget(m_cancelBtn);
    curatedLayout->addLayout(progRow);
    root->addWidget(curatedBox, 1);

    auto* closeRow = new QHBoxLayout();
    closeRow->addStretch(1);
    auto* closeBtn = new QPushButton(QStringLiteral("Close"), this);
    closeRow->addWidget(closeBtn);
    root->addLayout(closeRow);

    connect(importBtn, &QPushButton::clicked, this, &ModelManagerDialog::onImportLocalModel);
    connect(openFolderBtn, &QPushButton::clicked, this, &ModelManagerDialog::onOpenModelsFolder);
    connect(rescanBtn, &QPushButton::clicked, m_catalog, &ModelCatalog::scanLocalModels);
    connect(m_cancelBtn, &QPushButton::clicked, m_catalog, &ModelCatalog::cancelDownload);
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::accept);
    connect(m_catalog, &ModelCatalog::catalogUpdated, this, &ModelManagerDialog::refreshTables);

    connect(m_catalog, &ModelCatalog::downloadStarted, this, [this](const QString& title) {
        m_statusLabel->setText(QStringLiteral("Downloading %1...").arg(title));
        m_progressBar->setValue(0);
        m_cancelBtn->setEnabled(true);
    });
    connect(m_catalog, &ModelCatalog::downloadProgress, this, [this](qint64 rec, qint64 tot, const QString& speed) {
        if (tot > 0) {
            m_progressBar->setValue(static_cast<int>((rec * 100) / tot));
            m_statusLabel->setText(QStringLiteral("%1 / %2 MB (%3)")
                                       .arg(rec / (1024.0 * 1024.0), 0, 'f', 1)
                                       .arg(tot / (1024.0 * 1024.0), 0, 'f', 1)
                                       .arg(speed));
        }
    });
    connect(m_catalog, &ModelCatalog::downloadFinished, this, [this](bool ok, const QString& msg, const QString&) {
        m_cancelBtn->setEnabled(false);
        m_progressBar->setValue(ok ? 100 : 0);
        m_statusLabel->setText(ok ? QStringLiteral("Download complete and catalog updated!") : QStringLiteral("Download failed: %1").arg(msg));
        refreshTables();
    });

    refreshTables();
}

void ModelManagerDialog::refreshTables() {
    m_localTable->setRowCount(0);
    auto appendRows = [this](const QList<LocalModelEntry>& entries) {
        for (const auto& e : entries) {
            const int r = m_localTable->rowCount();
            m_localTable->insertRow(r);
            m_localTable->setItem(r, 0, new QTableWidgetItem(e.category));
            m_localTable->setItem(r, 1, new QTableWidgetItem(e.relativeId));
            m_localTable->setItem(r, 2, new QTableWidgetItem(e.recipeId));
            m_localTable->setItem(r, 3, new QTableWidgetItem(
                QStringLiteral("%1 MB").arg(e.sizeBytes / (1024.0 * 1024.0), 0, 'f', 1)));
        }
    };
    appendRows(m_catalog->checkpoints());
    appendRows(m_catalog->ipAdapters());
    appendRows(m_catalog->clipVisions());
    appendRows(m_catalog->loras());
    appendRows(m_catalog->vaes());
    appendRows(m_catalog->upscalers());

    // Update curated table buttons if already downloaded
    const auto curated = ModelCatalog::curatedDownloads();
    for (int i = 0; i < curated.size(); ++i) {
        const QString dest = QDir(QDir(m_catalog->modelsRootDir()).filePath(curated[i].category))
                                 .filePath(curated[i].filename);
        if (auto* btn = qobject_cast<QPushButton*>(m_curatedTable->cellWidget(i, 4))) {
            const bool exists = QFileInfo::exists(dest) && QFileInfo(dest).size() > 1024 * 1024;
            btn->setText(exists ? QStringLiteral("Installed") : QStringLiteral("Download"));
            btn->setEnabled(!exists && !m_catalog->isDownloading());
        }
    }
}

void ModelManagerDialog::onImportLocalModel() {
    const QString srcPath = QFileDialog::getOpenFileName(
        this,
        QStringLiteral("Select Model Weight File"),
        QString(),
        QStringLiteral("AI Model Weights (*.safetensors *.gguf *.ckpt *.sft *.bin *.pt *.pth)"));
    if (srcPath.isEmpty()) return;

    const QStringList categories = {
        QStringLiteral("checkpoints"),
        QStringLiteral("diffusion_models"),
        QStringLiteral("ipadapter"),
        QStringLiteral("clip_vision"),
        QStringLiteral("loras"),
        QStringLiteral("vae"),
        QStringLiteral("upscalers")
    };
    bool ok = false;
    const QString cat = QInputDialog::getItem(
        this,
        QStringLiteral("Target Model Folder"),
        QStringLiteral("Import into models/ subfolder:"),
        categories,
        0,
        false,
        &ok);
    if (!ok || cat.isEmpty()) return;

    const QFileInfo fi(srcPath);
    const QString destPath = QDir(QDir(m_catalog->modelsRootDir()).filePath(cat)).filePath(fi.fileName());
    QDir().mkpath(QFileInfo(destPath).absolutePath());
    if (QFileInfo::exists(destPath)) {
        QFile::remove(destPath);
    }
    if (!QFile::copy(srcPath, destPath)) {
        QMessageBox::warning(this, QStringLiteral("Import Failed"),
                             QStringLiteral("Could not copy %1 to %2").arg(srcPath, destPath));
        return;
    }
    m_catalog->scanLocalModels();
    m_statusLabel->setText(QStringLiteral("Imported %1 into %2/").arg(fi.fileName(), cat));
}

void ModelManagerDialog::onOpenModelsFolder() {
    QDesktopServices::openUrl(QUrl::fromLocalFile(m_catalog->modelsRootDir()));
}

void ModelManagerDialog::onDownloadClicked(int row) {
    if (m_catalog->isDownloading()) {
        QMessageBox::information(this, QStringLiteral("Download in Progress"),
                                 QStringLiteral("Wait for the active download to finish or cancel it first."));
        return;
    }
    const auto curated = ModelCatalog::curatedDownloads();
    if (row >= 0 && row < curated.size()) {
        m_catalog->startDownload(curated[row]);
        refreshTables();
    }
}

} // namespace Imagine
