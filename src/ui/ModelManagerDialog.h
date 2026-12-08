#pragma once

#include "engine/ModelCatalog.h"

#include <QDialog>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QTableWidget>

namespace Imagine {

/**
 * Dialog for browsing local models under C:\Imagine\models, importing external
 * .safetensors/.gguf/.ckpt files, and downloading curated RTX 3050 4GB-safe models.
 */
class ModelManagerDialog : public QDialog {
    Q_OBJECT
public:
    explicit ModelManagerDialog(ModelCatalog* catalog, QWidget* parent = nullptr);

private slots:
    void refreshTables();
    void onImportLocalModel();
    void onOpenModelsFolder();
    void onDownloadClicked(int row);

private:
    ModelCatalog* m_catalog;
    QTableWidget* m_localTable = nullptr;
    QTableWidget* m_curatedTable = nullptr;
    QProgressBar* m_progressBar = nullptr;
    QLabel* m_statusLabel = nullptr;
    QPushButton* m_cancelBtn = nullptr;
};

} // namespace Imagine
