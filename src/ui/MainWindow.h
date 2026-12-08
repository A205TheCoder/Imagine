#pragma once

#include "SafetySettingsDialog.h"
#include "core/CharacterManager.h"
#include "core/GpuSafetyMonitor.h"
#include "core/Types.h"
#include "engine/GenerationQueue.h"
#include "engine/ModelCatalog.h"
#include "engine/SdCppServerClient.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QStackedWidget>

namespace Imagine {

class CharacterVaultWidget;
class GalleryWidget;
class PageCanvasWidget;
class StartPageWidget;

/**
 * Imagine Studio main window:
 * - Page 0: Simple Start Projects screen (New Image / Comic / Manga or Open)
 * - Page 1: Clean screenshot-inspired Studio Workspace with Story vs Panel-by-Panel
 *           prompting, visual Grid selector, right ZOOM slider, and bottom action bar.
 */
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(const QString& workspaceRoot, QWidget* parent = nullptr);
    ~MainWindow() override;

private slots:
    void startNewProject(Imagine::GenerationMode mode);
    void openProjectFromFile(const QString& filePath);
    void showStartScreen();

    void onModelCatalogUpdated();
    void onCharactersChanged();
    void onTelemetryUpdated(const Imagine::HardwareTelemetry& t);
    void onDevicesDetected(const QString& preferredVulkanId, const QStringList& devices);

    void onGoClicked();
    void onGenerateAllPanelsClicked();
    void onGenerateCharacterPortrait(const Imagine::CharacterProfile& profile);

    void onQueueChanged(int pending, bool running, bool endlessMode);
    void onJobStarted(const Imagine::GenerationRequest& req, const QString& safetyNotice);
    void onJobProgress(const QString& stage, int step, int totalSteps, const QImage& preview);
    void onArtifactProduced(const Imagine::GeneratedArtifact& art, const Imagine::GenerationRequest& req);

    void onOpenModelManager();
    void onOpenSettings();
    void onOpenCharactersDialog();
    void onOpenGalleryDialog();
    void onOpenLogsDialog();

    void onStoryVsPanelModeChanged(bool storyMode);
    void onPageSelectorChanged(int idx);
    void onAddPageClicked();
    void onDeletePageClicked();
    void onGridChanged(int idx);
    void onRtlToggled(bool checked);
    void onPanelSelected(int panelIdx);
    void onAddBubbleClicked(BubbleStyle style);
    void onUpdateSelectedBubble();
    void onDeleteSelectedBubble();
    void onClearSelectedPanel();

    void onExportPngClicked();
    void onExportPdfClicked();
    void onSaveProjectClicked();

private:
    void setupUi();
    QWidget* createStartScreen();
    QWidget* createWorkspaceScreen();
    void setupModalDrawers();

    void applyWorkspaceModeUi();
    void refreshStyleOptions();
    void refreshGridOrSizeOptions();
    void rebuildCharacterChips();
    void refreshPageControls();
    void syncPanelEditorFromCurrent();
    void syncCurrentPanelFromEditor();
    void updateActiveImagePreview(const QImage& img);
    void updateStatusBadges();

    void loadSettings();
    void saveSettings() const;
    GenerationRequest makeBaseRequest() const;
    QStringList selectedCharacterIds() const;
    void setSelectedCharacterIds(const QStringList& ids);

    QString m_rootDir;
    GenerationMode m_mode = GenerationMode::Comic;
    bool m_storyPromptMode = true; // true = Story (Normal), false = Panel-by-Panel
    QString m_storyDraftPrompt;
    SafetySettings m_safety;
    GenerationParams m_genParams;

    CharacterManager* m_characterManager = nullptr;
    ModelCatalog* m_modelCatalog = nullptr;
    GpuSafetyMonitor* m_safetyMonitor = nullptr;
    SdCppServerClient* m_serverClient = nullptr;
    GenerationQueue* m_queue = nullptr;

    QList<PageDocument> m_pages;
    int m_currentPageIdx = 0;
    int m_currentPanelIdx = 0;
    QString m_currentBubbleId;
    QString m_lastGeneratedImagePath;
    qint64 m_lastGeneratedSeed = -1;
    QImage m_lastImage;
    bool m_syncingUi = false;

    QStackedWidget* m_rootStack = nullptr;
    StartPageWidget* m_startPage = nullptr;

    // Top row
    QComboBox* m_styleCombo = nullptr;
    QComboBox* m_gridOrSizeCombo = nullptr;
    QPushButton* m_storyModeBtn = nullptr;
    QPushButton* m_panelModeBtn = nullptr;
    QPushButton* m_captionsToggleBtn = nullptr;
    QPushButton* m_rtlToggleBtn = nullptr;
    QPushButton* m_mangaBwToggleBtn = nullptr;
    QWidget* m_pageNavWidget = nullptr;
    QComboBox* m_pageCombo = nullptr;

    QWidget* m_imageBatchWidget = nullptr;
    QSpinBox* m_batchSpin = nullptr;
    QPushButton* m_endlessToggleBtn = nullptr;

    QPushButton* m_charsTopBtn = nullptr;
    QPushButton* m_modelsTopBtn = nullptr;
    QPushButton* m_safetyTopBtn = nullptr;
    QLabel* m_noModelBanner = nullptr;

    // Prompt bar row
    QLineEdit* m_promptPrimaryEdit = nullptr;
    QLineEdit* m_promptSecondaryEdit = nullptr;
    QPushButton* m_goBtn = nullptr;
    QPushButton* m_genAllPanelsBtn = nullptr;

    // Optional character strip (visible only when user added characters)
    QWidget* m_charStripWidget = nullptr;
    QList<QPushButton*> m_charChips;

    // Center canvas + right ZOOM slider
    QStackedWidget* m_canvasStack = nullptr;
    QLabel* m_imagePreviewLabel = nullptr;
    PageCanvasWidget* m_pageCanvas = nullptr;
    QSlider* m_zoomSlider = nullptr;
    double m_imageZoom = 1.0;

    // Compact bubble/panel edit strip
    QFrame* m_bubbleStrip = nullptr;
    QLineEdit* m_bubbleTextEdit = nullptr;
    QSpinBox* m_bubbleFontSpin = nullptr;

    // Bottom bar
    QProgressBar* m_miniProgressBar = nullptr;
    QLabel* m_statusLabel = nullptr;
    QPushButton* m_stopBtn = nullptr;
    QPushButton* m_exportPdfBtn = nullptr;
    QPushButton* m_saveProjBtn = nullptr;

    // On-demand dialogs (keeps main canvas completely uncluttered)
    QDialog* m_charDialog = nullptr;
    CharacterVaultWidget* m_charVaultWidget = nullptr;
    QDialog* m_galleryDialog = nullptr;
    GalleryWidget* m_galleryWidget = nullptr;
    QDialog* m_logsDialog = nullptr;
    QPlainTextEdit* m_logConsole = nullptr;
    QLabel* m_safetyLogLabel = nullptr;
};

} // namespace Imagine
