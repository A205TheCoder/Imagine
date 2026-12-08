#include "MainWindow.h"

#include "CharacterVaultWidget.h"
#include "GalleryWidget.h"
#include "ModelManagerDialog.h"
#include "PageCanvasWidget.h"
#include "StartPageWidget.h"

#include "core/PageCompositor.h"
#include "core/ProjectSerializer.h"
#include "core/PromptComposer.h"
#include "core/StoryBeatPlanner.h"

#include <QButtonGroup>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QPixmap>
#include <QScrollArea>
#include <QSettings>
#include <QUrl>
#include <QVBoxLayout>

namespace Imagine {

MainWindow::MainWindow(const QString& workspaceRoot, QWidget* parent)
    : QMainWindow(parent), m_rootDir(workspaceRoot) {
    setWindowTitle(QStringLiteral("Imagine Studio — Local Unlimited Image, Comic & Manga"));
    resize(1280, 860);

    QDir().mkpath(m_rootDir);
    QDir().mkpath(QDir(m_rootDir).filePath(QStringLiteral("models")));
    QDir().mkpath(QDir(m_rootDir).filePath(QStringLiteral("characters")));
    QDir().mkpath(QDir(m_rootDir).filePath(QStringLiteral("projects")));
    QDir().mkpath(QDir(m_rootDir).filePath(QStringLiteral("outputs")));

    m_safety = SafetySettings::rtx3050StrictDefaults();
    loadSettings();

    m_characterManager = new CharacterManager(QDir(m_rootDir).filePath(QStringLiteral("characters")), this);
    m_characterManager->load();

    m_modelCatalog = new ModelCatalog(QDir(m_rootDir).filePath(QStringLiteral("models")), this);
    m_safetyMonitor = new GpuSafetyMonitor(this);
    m_serverClient = new SdCppServerClient(
        QDir(m_rootDir).filePath(QStringLiteral("runtime/sdcpp")),
        QDir(m_rootDir).filePath(QStringLiteral("models")),
        m_rootDir,
        this);
    m_serverClient->setSafetySettings(m_safety);

    m_queue = new GenerationQueue(
        m_serverClient,
        m_modelCatalog,
        m_characterManager,
        m_safetyMonitor,
        QDir(m_rootDir).filePath(QStringLiteral("outputs")),
        this);
    m_queue->setSafetySettings(m_safety);

    m_pages.append(PageDocument::createNew(GenerationMode::Comic, 1));

    setupUi();
    setupModalDrawers();

    connect(m_modelCatalog, &ModelCatalog::catalogUpdated, this, &MainWindow::onModelCatalogUpdated);
    connect(m_characterManager, &CharacterManager::charactersChanged, this, &MainWindow::onCharactersChanged);
    connect(m_safetyMonitor, &GpuSafetyMonitor::telemetryUpdated, this, &MainWindow::onTelemetryUpdated);
    connect(m_safetyMonitor, &GpuSafetyMonitor::devicesDetected, this, &MainWindow::onDevicesDetected);

    connect(m_serverClient, &SdCppServerClient::serverLogLine, this, [this](const QString& line) {
        m_logConsole->appendPlainText(line);
    });
    connect(m_serverClient, &SdCppServerClient::serverStateChanged, this, [this](bool, const QString& text) {
        m_logConsole->appendPlainText(QStringLiteral("[Server] ") + text);
    });

    connect(m_queue, &GenerationQueue::queueChanged, this, &MainWindow::onQueueChanged);
    connect(m_queue, &GenerationQueue::jobStarted, this, &MainWindow::onJobStarted);
    connect(m_queue, &GenerationQueue::jobProgress, this, &MainWindow::onJobProgress);
    connect(m_queue, &GenerationQueue::artifactProduced, this, &MainWindow::onArtifactProduced);
    connect(m_queue, &GenerationQueue::safetyCooldownPause, this, [this](const QString& reason) {
        m_statusLabel->setText(reason);
        m_safetyLogLabel->setText(reason);
        m_logConsole->appendPlainText(QStringLiteral("[RTX 3050 Guard] ") + reason);
    });
    connect(m_queue, &GenerationQueue::errorOccurred, this, [this](const QString& msg) {
        m_logConsole->appendPlainText(QStringLiteral("[Error] ") + msg);
        m_statusLabel->setText(msg);
        QMessageBox::warning(this, QStringLiteral("Generation Notice"), msg);
    });

    const QString galleryIdxPath = QDir(m_rootDir).filePath(QStringLiteral("outputs/gallery_index.json"));
    m_galleryWidget->setArtifacts(ProjectSerializer::loadGalleryIndex(galleryIdxPath));

    m_modelCatalog->scanLocalModels();
    onCharactersChanged();
    updateStatusBadges();

    m_safetyMonitor->detectComputeDevices(m_serverClient->sdCliPath());
    m_safetyMonitor->startMonitoring(2500);

    // Always start on the clean Project Selection screen
    showStartScreen();
}

MainWindow::~MainWindow() {
    if (m_safetyMonitor) m_safetyMonitor->stopMonitoring();
    if (m_serverClient) m_serverClient->stopServer();
    saveSettings();
    const QString galleryIdxPath = QDir(m_rootDir).filePath(QStringLiteral("outputs/gallery_index.json"));
    ProjectSerializer::saveGalleryIndex(galleryIdxPath, m_galleryWidget->artifacts());
}

void MainWindow::setupUi() {
    m_rootStack = new QStackedWidget(this);
    setCentralWidget(m_rootStack);

    m_rootStack->addWidget(createStartScreen());
    m_rootStack->addWidget(createWorkspaceScreen());
}

QWidget* MainWindow::createStartScreen() {
    m_startPage = new StartPageWidget(QDir(m_rootDir).filePath(QStringLiteral("projects")), this);
    connect(m_startPage, &StartPageWidget::newProjectRequested, this, &MainWindow::startNewProject);
    connect(m_startPage, &StartPageWidget::openProjectFileRequested, this, &MainWindow::openProjectFromFile);
    connect(m_startPage, &StartPageWidget::openProjectDialogRequested, this, [this]() {
        const QString src = QFileDialog::getOpenFileName(
            this,
            QStringLiteral("Open Imagine Project"),
            QDir(m_rootDir).filePath(QStringLiteral("projects")),
            QStringLiteral("Imagine Project (*.imagine.json)"));
        if (!src.isEmpty()) openProjectFromFile(src);
    });
    connect(m_startPage, &StartPageWidget::openModelsRequested, this, &MainWindow::onOpenModelManager);
    connect(m_startPage, &StartPageWidget::openSettingsRequested, this, &MainWindow::onOpenSettings);
    return m_startPage;
}

QWidget* MainWindow::createWorkspaceScreen() {
    auto* page = new QWidget(this);
    auto* root = new QVBoxLayout(page);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // ==================== ROW 1: TOP CONTROLS (CLEAN LIKE SCREENSHOT) ====================
    auto* topBar = new QFrame(this);
    topBar->setObjectName(QStringLiteral("TopBar"));
    auto* topLayout = new QHBoxLayout(topBar);
    topLayout->setContentsMargins(14, 10, 14, 8);
    topLayout->setSpacing(8);

    auto* backBtn = new QPushButton(QStringLiteral("← Projects"), this);
    backBtn->setToolTip(QStringLiteral("Return to New / Saved Projects"));

    m_styleCombo = new QComboBox(this);
    m_styleCombo->setObjectName(QStringLiteral("TopSelect"));
    m_styleCombo->setMinimumWidth(210);

    m_gridOrSizeCombo = new QComboBox(this);
    m_gridOrSizeCombo->setObjectName(QStringLiteral("TopSelect"));
    m_gridOrSizeCombo->setMinimumWidth(185);
    m_gridOrSizeCombo->setIconSize(QSize(24, 30));

    // Story vs Panel-by-Panel pill toggle (Comic & Manga)
    m_storyModeBtn = new QPushButton(QStringLiteral("Story"), this);
    m_panelModeBtn = new QPushButton(QStringLiteral("Panel-by-Panel"), this);
    m_storyModeBtn->setObjectName(QStringLiteral("PillBtn"));
    m_panelModeBtn->setObjectName(QStringLiteral("PillBtn"));
    m_storyModeBtn->setCheckable(true);
    m_panelModeBtn->setCheckable(true);
    m_storyModeBtn->setChecked(true);
    auto* promptModeGrp = new QButtonGroup(this);
    promptModeGrp->setExclusive(true);
    promptModeGrp->addButton(m_storyModeBtn);
    promptModeGrp->addButton(m_panelModeBtn);

    m_captionsToggleBtn = new QPushButton(QStringLiteral("Bubbles"), this);
    m_captionsToggleBtn->setObjectName(QStringLiteral("PillBtn"));
    m_captionsToggleBtn->setCheckable(true);
    m_captionsToggleBtn->setChecked(true);

    m_rtlToggleBtn = new QPushButton(QStringLiteral("RTL"), this);
    m_rtlToggleBtn->setObjectName(QStringLiteral("PillBtn"));
    m_rtlToggleBtn->setCheckable(true);
    m_rtlToggleBtn->setToolTip(QStringLiteral("Right-to-Left Manga Reading Order"));

    m_mangaBwToggleBtn = new QPushButton(QStringLiteral("B&W Ink"), this);
    m_mangaBwToggleBtn->setObjectName(QStringLiteral("PillBtn"));
    m_mangaBwToggleBtn->setCheckable(true);
    m_mangaBwToggleBtn->setToolTip(QStringLiteral("Apply Japanese Manga G-Pen Ink & Screentone"));

    // Page switcher (Comic & Manga)
    m_pageNavWidget = new QWidget(this);
    auto* pageNavLayout = new QHBoxLayout(m_pageNavWidget);
    pageNavLayout->setContentsMargins(0, 0, 0, 0);
    pageNavLayout->setSpacing(4);
    m_pageCombo = new QComboBox(this);
    auto* addPageBtn = new QPushButton(QStringLiteral("+"), this);
    addPageBtn->setFixedWidth(28);
    addPageBtn->setToolTip(QStringLiteral("Add Page"));
    auto* delPageBtn = new QPushButton(QStringLiteral("-"), this);
    delPageBtn->setFixedWidth(28);
    delPageBtn->setToolTip(QStringLiteral("Remove Page"));
    pageNavLayout->addWidget(m_pageCombo);
    pageNavLayout->addWidget(addPageBtn);
    pageNavLayout->addWidget(delPageBtn);

    // Batch & Endless controls (Image mode)
    m_imageBatchWidget = new QWidget(this);
    auto* batchLayout = new QHBoxLayout(m_imageBatchWidget);
    batchLayout->setContentsMargins(0, 0, 0, 0);
    batchLayout->setSpacing(6);
    batchLayout->addWidget(new QLabel(QStringLiteral("Batch:"), this));
    m_batchSpin = new QSpinBox(this);
    m_batchSpin->setRange(1, 999999);
    m_batchSpin->setValue(1);
    m_batchSpin->setToolTip(QStringLiteral("Generate any number of images locally (no limits)"));
    m_endlessToggleBtn = new QPushButton(QStringLiteral("∞ Endless"), this);
    m_endlessToggleBtn->setObjectName(QStringLiteral("PillBtn"));
    m_endlessToggleBtn->setCheckable(true);
    m_endlessToggleBtn->setToolTip(QStringLiteral("Continuously generate until stopped"));
    batchLayout->addWidget(m_batchSpin);
    batchLayout->addWidget(m_endlessToggleBtn);

    m_charsTopBtn = new QPushButton(QStringLiteral("Characters (0)"), this);
    m_modelsTopBtn = new QPushButton(QStringLiteral("Models"), this);
    m_safetyTopBtn = new QPushButton(QStringLiteral("RTX 3050 Safe"), this);
    m_safetyTopBtn->setStyleSheet(QStringLiteral("background:#dcfce7; color:#166534; border:1px solid #86efac; border-radius:12px; padding:5px 11px; font-weight:700;"));

    topLayout->addWidget(backBtn);
    topLayout->addWidget(m_styleCombo);
    topLayout->addWidget(m_gridOrSizeCombo);
    topLayout->addWidget(m_storyModeBtn);
    topLayout->addWidget(m_panelModeBtn);
    topLayout->addWidget(m_captionsToggleBtn);
    topLayout->addWidget(m_rtlToggleBtn);
    topLayout->addWidget(m_mangaBwToggleBtn);
    topLayout->addWidget(m_pageNavWidget);
    topLayout->addWidget(m_imageBatchWidget);
    topLayout->addStretch(1);
    topLayout->addWidget(m_charsTopBtn);
    topLayout->addWidget(m_modelsTopBtn);
    topLayout->addWidget(m_safetyTopBtn);
    root->addWidget(topBar);

    // Optional setup notice if no checkpoints installed yet
    m_noModelBanner = new QLabel(
        QStringLiteral("No local AI checkpoint installed yet — click 'Models' to download an RTX 3050 4GB-safe model (DreamShaper 8 / Counterfeit V2.5 Manga / Comic-Diffusion V2) or import your own .safetensors/.gguf file."),
        this);
    m_noModelBanner->setWordWrap(true);
    m_noModelBanner->setStyleSheet(QStringLiteral("background:#fef3c7; color:#92400e; padding:6px 14px; border-bottom:1px solid #fcd34d; font-weight:600;"));
    m_noModelBanner->setVisible(false);
    root->addWidget(m_noModelBanner);

    // ==================== ROW 2: SCREENSHOT-STYLE PROMPT BAR ====================
    auto* promptContainer = new QWidget(this);
    promptContainer->setStyleSheet(QStringLiteral("background:#ffffff; border-bottom:1px solid #e2e8f0;"));
    auto* promptOuter = new QVBoxLayout(promptContainer);
    promptOuter->setContentsMargins(14, 8, 14, 10);
    promptOuter->setSpacing(6);

    auto* barRow = new QHBoxLayout();
    barRow->setSpacing(8);

    auto* promptFrame = new QFrame(this);
    promptFrame->setObjectName(QStringLiteral("PromptBarFrame"));
    promptFrame->setFixedHeight(44);
    auto* frameLayout = new QHBoxLayout(promptFrame);
    frameLayout->setContentsMargins(2, 0, 0, 0);
    frameLayout->setSpacing(0);

    m_promptPrimaryEdit = new QLineEdit(this);
    m_promptPrimaryEdit->setObjectName(QStringLiteral("PromptInput"));
    m_promptPrimaryEdit->setPlaceholderText(QStringLiteral("1. STORY (EG. DETECTIVE DOG)"));

    auto* vLine = new QFrame(this);
    vLine->setFrameShape(QFrame::VLine);
    vLine->setStyleSheet(QStringLiteral("color:#cbd5e1; background:#cbd5e1; max-width:1px;"));

    m_promptSecondaryEdit = new QLineEdit(this);
    m_promptSecondaryEdit->setObjectName(QStringLiteral("PromptInput"));
    m_promptSecondaryEdit->setPlaceholderText(QStringLiteral("2. STYLE / DETAILS (EG. 'RAIN, SHIBA')"));

    m_goBtn = new QPushButton(QStringLiteral("GO"), this);
    m_goBtn->setObjectName(QStringLiteral("GoBtn"));
    m_goBtn->setFixedHeight(40);
    m_goBtn->setMinimumWidth(84);

    frameLayout->addWidget(m_promptPrimaryEdit, 3);
    frameLayout->addWidget(vLine);
    frameLayout->addWidget(m_promptSecondaryEdit, 2);
    frameLayout->addWidget(m_goBtn);

    m_genAllPanelsBtn = new QPushButton(QStringLiteral("Generate All"), this);
    m_genAllPanelsBtn->setObjectName(QStringLiteral("PrimaryBtn"));
    m_genAllPanelsBtn->setFixedHeight(42);
    m_genAllPanelsBtn->setToolTip(QStringLiteral("Queue all empty panels on this page"));

    barRow->addWidget(promptFrame, 1);
    barRow->addWidget(m_genAllPanelsBtn);
    promptOuter->addLayout(barRow);

    // Optional Character Chips Strip (hidden when 0 characters exist)
    m_charStripWidget = new QWidget(this);
    auto* chipLayout = new QHBoxLayout(m_charStripWidget);
    chipLayout->setContentsMargins(2, 0, 2, 0);
    chipLayout->setSpacing(6);
    m_charStripWidget->setVisible(false);
    promptOuter->addWidget(m_charStripWidget);

    root->addWidget(promptContainer);

    // ==================== ROW 3: GIANT CENTER CANVAS + RIGHT ZOOM SLIDER ====================
    auto* centerWrap = new QWidget(this);
    auto* centerHBox = new QHBoxLayout(centerWrap);
    centerHBox->setContentsMargins(16, 12, 16, 8);
    centerHBox->setSpacing(12);

    auto* canvasCol = new QVBoxLayout();
    canvasCol->setSpacing(8);

    m_canvasStack = new QStackedWidget(this);

    // Stack 0: Comic / Manga Page Canvas
    auto* pageScroll = new QScrollArea(this);
    pageScroll->setWidgetResizable(true);
    pageScroll->setFrameShape(QFrame::NoFrame);
    m_pageCanvas = new PageCanvasWidget(this);
    pageScroll->setWidget(m_pageCanvas);
    m_canvasStack->addWidget(pageScroll);

    // Stack 1: Image Canvas
    auto* imgWrap = new QWidget(this);
    auto* imgLayout = new QVBoxLayout(imgWrap);
    m_imagePreviewLabel = new QLabel(QStringLiteral("Enter a prompt above and click GO."), this);
    m_imagePreviewLabel->setAlignment(Qt::AlignCenter);
    m_imagePreviewLabel->setMinimumSize(420, 420);
    m_imagePreviewLabel->setStyleSheet(QStringLiteral("background:#ffffff; border:1px solid #cbd5e1; border-radius:10px; color:#64748b;"));
    imgLayout->addWidget(m_imagePreviewLabel, 1);
    m_canvasStack->addWidget(imgWrap);

    canvasCol->addWidget(m_canvasStack, 1);

    // Slim inline Speech Bubble / Panel toolbar (visible when Bubbles toggled on in Comic/Manga)
    m_bubbleStrip = new QFrame(this);
    m_bubbleStrip->setStyleSheet(QStringLiteral("background:#ffffff; border:1px solid #cbd5e1; border-radius:8px;"));
    auto* bubLayout = new QHBoxLayout(m_bubbleStrip);
    bubLayout->setContentsMargins(8, 5, 8, 5);
    bubLayout->setSpacing(5);

    auto* addSpeechBtn = new QPushButton(QStringLiteral("+ Speech"), this);
    auto* addShoutBtn = new QPushButton(QStringLiteral("+ Shout"), this);
    auto* addThoughtBtn = new QPushButton(QStringLiteral("+ Thought"), this);
    auto* addBoxBtn = new QPushButton(QStringLiteral("+ Caption"), this);
    auto* addSfxBtn = new QPushButton(QStringLiteral("+ SFX"), this);
    m_bubbleTextEdit = new QLineEdit(this);
    m_bubbleTextEdit->setPlaceholderText(QStringLiteral("Bubble text (drag bubble on panel; Shift+Drag moves tail)..."));
    m_bubbleFontSpin = new QSpinBox(this);
    m_bubbleFontSpin->setRange(8, 48);
    m_bubbleFontSpin->setValue(13);
    auto* applyBubBtn = new QPushButton(QStringLiteral("Set Text"), this);
    auto* delBubBtn = new QPushButton(QStringLiteral("Del Bubble"), this);
    auto* clearPanelBtn = new QPushButton(QStringLiteral("Clear Panel"), this);

    bubLayout->addWidget(addSpeechBtn);
    bubLayout->addWidget(addShoutBtn);
    bubLayout->addWidget(addThoughtBtn);
    bubLayout->addWidget(addBoxBtn);
    bubLayout->addWidget(addSfxBtn);
    bubLayout->addWidget(m_bubbleTextEdit, 1);
    bubLayout->addWidget(m_bubbleFontSpin);
    bubLayout->addWidget(applyBubBtn);
    bubLayout->addWidget(delBubBtn);
    bubLayout->addWidget(clearPanelBtn);
    canvasCol->addWidget(m_bubbleStrip);

    centerHBox->addLayout(canvasCol, 1);

    // Vertical ZOOM slider on the right edge (just like the screenshot!)
    auto* zoomCol = new QVBoxLayout();
    zoomCol->setAlignment(Qt::AlignHCenter);
    auto* zoomLbl = new QLabel(QStringLiteral("ZOOM"), this);
    zoomLbl->setStyleSheet(QStringLiteral("font-size:11px; font-weight:700; color:#475569; letter-spacing:1px;"));
    m_zoomSlider = new QSlider(Qt::Vertical, this);
    m_zoomSlider->setRange(35, 220);
    m_zoomSlider->setValue(100);
    m_zoomSlider->setMinimumHeight(240);
    zoomCol->addWidget(zoomLbl, 0, Qt::AlignHCenter);
    zoomCol->addWidget(m_zoomSlider, 1, Qt::AlignHCenter);
    centerHBox->addLayout(zoomCol);

    root->addWidget(centerWrap, 1);

    // ==================== ROW 4: CLEAN BOTTOM BAR (MATCHING SCREENSHOT) ====================
    auto* bottomBar = new QFrame(this);
    bottomBar->setObjectName(QStringLiteral("BottomBar"));
    bottomBar->setFixedHeight(54);
    auto* botLayout = new QHBoxLayout(bottomBar);
    botLayout->setContentsMargins(14, 6, 14, 6);
    botLayout->setSpacing(8);

    auto* galleryBtn = new QPushButton(QStringLiteral("Gallery"), this);
    auto* charsBotBtn = new QPushButton(QStringLiteral("Characters"), this);
    auto* logsBtn = new QPushButton(QStringLiteral("Queue & Logs"), this);

    m_miniProgressBar = new QProgressBar(this);
    m_miniProgressBar->setFixedWidth(130);
    m_miniProgressBar->setRange(0, 100);
    m_miniProgressBar->setValue(0);
    m_miniProgressBar->setVisible(false);

    m_statusLabel = new QLabel(QStringLiteral("Ready (Local Unlimited)"), this);
    m_statusLabel->setStyleSheet(QStringLiteral("color:#475569; font-size:12px;"));

    m_stopBtn = new QPushButton(QStringLiteral("Stop"), this);
    m_stopBtn->setObjectName(QStringLiteral("DangerBtn"));
    m_stopBtn->setVisible(false);

    auto* settingsBtn = new QPushButton(QStringLiteral("SETTINGS"), this);
    settingsBtn->setObjectName(QStringLiteral("DarkBtn"));
    m_saveProjBtn = new QPushButton(QStringLiteral("SAVE"), this);
    auto* expPngBtn = new QPushButton(QStringLiteral("PNG"), this);
    m_exportPdfBtn = new QPushButton(QStringLiteral("PDF"), this);
    m_exportPdfBtn->setObjectName(QStringLiteral("PrimaryBtn"));

    botLayout->addWidget(galleryBtn);
    botLayout->addWidget(charsBotBtn);
    botLayout->addWidget(logsBtn);
    botLayout->addSpacing(8);
    botLayout->addWidget(m_miniProgressBar);
    botLayout->addWidget(m_statusLabel, 1);
    botLayout->addWidget(m_stopBtn);
    botLayout->addWidget(settingsBtn);
    botLayout->addWidget(m_saveProjBtn);
    botLayout->addWidget(expPngBtn);
    botLayout->addWidget(m_exportPdfBtn);
    root->addWidget(bottomBar);

    // ==================== CONNECTIONS ====================
    connect(backBtn, &QPushButton::clicked, this, &MainWindow::showStartScreen);
    connect(m_modelsTopBtn, &QPushButton::clicked, this, &MainWindow::onOpenModelManager);
    connect(m_safetyTopBtn, &QPushButton::clicked, this, &MainWindow::onOpenSettings);
    connect(settingsBtn, &QPushButton::clicked, this, &MainWindow::onOpenSettings);
    connect(m_charsTopBtn, &QPushButton::clicked, this, &MainWindow::onOpenCharactersDialog);
    connect(charsBotBtn, &QPushButton::clicked, this, &MainWindow::onOpenCharactersDialog);
    connect(galleryBtn, &QPushButton::clicked, this, &MainWindow::onOpenGalleryDialog);
    connect(logsBtn, &QPushButton::clicked, this, &MainWindow::onOpenLogsDialog);

    connect(m_storyModeBtn, &QPushButton::clicked, this, [this]() { onStoryVsPanelModeChanged(true); });
    connect(m_panelModeBtn, &QPushButton::clicked, this, [this]() { onStoryVsPanelModeChanged(false); });
    connect(m_captionsToggleBtn, &QPushButton::toggled, this, [this](bool on) {
        m_bubbleStrip->setVisible(on && m_mode != GenerationMode::Image);
    });
    connect(m_rtlToggleBtn, &QPushButton::toggled, this, &MainWindow::onRtlToggled);
    connect(m_styleCombo, &QComboBox::currentIndexChanged, this, [this]() {
        if (m_mode == GenerationMode::Manga) {
            for (const auto& p : PromptComposer::presetsForMode(GenerationMode::Manga)) {
                if (p.name == m_styleCombo->currentText()) {
                    m_mangaBwToggleBtn->setChecked(p.recommendsMangaBw);
                    break;
                }
            }
        }
    });

    connect(m_pageCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MainWindow::onPageSelectorChanged);
    connect(addPageBtn, &QPushButton::clicked, this, &MainWindow::onAddPageClicked);
    connect(delPageBtn, &QPushButton::clicked, this, &MainWindow::onDeletePageClicked);
    connect(m_gridOrSizeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MainWindow::onGridChanged);

    connect(m_promptPrimaryEdit, &QLineEdit::returnPressed, this, &MainWindow::onGoClicked);
    connect(m_promptSecondaryEdit, &QLineEdit::returnPressed, this, &MainWindow::onGoClicked);
    connect(m_promptPrimaryEdit, &QLineEdit::textEdited, this, &MainWindow::syncCurrentPanelFromEditor);
    connect(m_goBtn, &QPushButton::clicked, this, &MainWindow::onGoClicked);
    connect(m_genAllPanelsBtn, &QPushButton::clicked, this, &MainWindow::onGenerateAllPanelsClicked);
    connect(m_stopBtn, &QPushButton::clicked, m_queue, &GenerationQueue::cancelAll);

    connect(m_zoomSlider, &QSlider::valueChanged, this, [this](int val) {
        const double z = val / 100.0;
        m_imageZoom = z;
        m_pageCanvas->setZoomFactor(z);
        if (!m_lastImage.isNull() && m_mode == GenerationMode::Image) {
            updateActiveImagePreview(m_lastImage);
        }
    });

    connect(m_pageCanvas, &PageCanvasWidget::panelSelected, this, &MainWindow::onPanelSelected);
    connect(m_pageCanvas, &PageCanvasWidget::bubbleSelected, this, [this](const QString& bid) {
        m_currentBubbleId = bid;
        if (m_currentPageIdx < m_pages.size() && m_currentPanelIdx < m_pages[m_currentPageIdx].panels.size()) {
            for (const auto& b : m_pages[m_currentPageIdx].panels[m_currentPanelIdx].bubbles) {
                if (b.id == bid) {
                    m_bubbleTextEdit->setText(b.text);
                    m_bubbleFontSpin->setValue(b.fontSizePt);
                    break;
                }
            }
        }
    });
    connect(m_pageCanvas, &PageCanvasWidget::bubbleMoved, this, [this](int pIdx, const QString& bid, const QRectF& nr, const QPointF& tt) {
        if (m_currentPageIdx >= m_pages.size() || pIdx >= m_pages[m_currentPageIdx].panels.size()) return;
        for (auto& b : m_pages[m_currentPageIdx].panels[pIdx].bubbles) {
            if (b.id == bid) {
                b.normalizedRect = nr;
                b.tailTarget = tt;
                break;
            }
        }
    });

    connect(addSpeechBtn, &QPushButton::clicked, this, [this]() { onAddBubbleClicked(BubbleStyle::SpeechOval); });
    connect(addShoutBtn, &QPushButton::clicked, this, [this]() { onAddBubbleClicked(BubbleStyle::ShoutBurst); });
    connect(addThoughtBtn, &QPushButton::clicked, this, [this]() { onAddBubbleClicked(BubbleStyle::ThoughtCloud); });
    connect(addBoxBtn, &QPushButton::clicked, this, [this]() { onAddBubbleClicked(BubbleStyle::NarratorBox); });
    connect(addSfxBtn, &QPushButton::clicked, this, [this]() { onAddBubbleClicked(BubbleStyle::MangaSfx); });
    connect(applyBubBtn, &QPushButton::clicked, this, &MainWindow::onUpdateSelectedBubble);
    connect(delBubBtn, &QPushButton::clicked, this, &MainWindow::onDeleteSelectedBubble);
    connect(clearPanelBtn, &QPushButton::clicked, this, &MainWindow::onClearSelectedPanel);

    connect(expPngBtn, &QPushButton::clicked, this, &MainWindow::onExportPngClicked);
    connect(m_exportPdfBtn, &QPushButton::clicked, this, &MainWindow::onExportPdfClicked);
    connect(m_saveProjBtn, &QPushButton::clicked, this, &MainWindow::onSaveProjectClicked);
    return page;
}

void MainWindow::setupModalDrawers() {
    m_charDialog = new QDialog(this);
    m_charDialog->setWindowTitle(QStringLiteral("Constant Characters — DNA, Seed & Reference Lock"));
    m_charDialog->resize(820, 560);
    auto* charLay = new QVBoxLayout(m_charDialog);
    m_charVaultWidget = new CharacterVaultWidget(m_characterManager, m_charDialog);
    charLay->addWidget(m_charVaultWidget);
    connect(m_charVaultWidget, &CharacterVaultWidget::requestGenerateReferencePortrait,
            this, &MainWindow::onGenerateCharacterPortrait);

    m_galleryDialog = new QDialog(this);
    m_galleryDialog->setWindowTitle(QStringLiteral("Unlimited Local Gallery"));
    m_galleryDialog->resize(880, 580);
    auto* galLay = new QVBoxLayout(m_galleryDialog);
    m_galleryWidget = new GalleryWidget(QDir(m_rootDir).filePath(QStringLiteral("outputs")), m_galleryDialog);
    galLay->addWidget(m_galleryWidget);

    connect(m_galleryWidget, &GalleryWidget::sendToSelectedPanelRequested, this, [this](const QString& path, qint64 seed) {
        if (m_mode == GenerationMode::Image) {
            startNewProject(GenerationMode::Comic);
        }
        if (m_currentPageIdx < m_pages.size() && m_currentPanelIdx < m_pages[m_currentPageIdx].panels.size()) {
            m_pages[m_currentPageIdx].panels[m_currentPanelIdx].imagePath = path;
            m_pages[m_currentPageIdx].panels[m_currentPanelIdx].usedSeed = seed;
            m_pageCanvas->setPageDocument(m_pages[m_currentPageIdx]);
            m_galleryDialog->accept();
        }
    });
    connect(m_galleryWidget, &GalleryWidget::setAsCharacterReferenceRequested, this, [this](const QString& path, qint64 seed) {
        const QStringList sel = selectedCharacterIds();
        if (sel.isEmpty()) {
            QMessageBox::information(this, QStringLiteral("Character Reference"),
                                     QStringLiteral("Create and select a character chip first."));
            return;
        }
        m_characterManager->attachReferenceImage(sel.first(), path, seed);
        m_charVaultWidget->refreshList(sel.first());
        m_galleryDialog->accept();
        m_charDialog->show();
    });
    connect(m_galleryWidget, &GalleryWidget::reuseSeedRequested, this, [this](qint64 seed) {
        m_genParams.seed = seed;
        m_statusLabel->setText(QStringLiteral("Seed locked to %1").arg(seed));
        m_galleryDialog->accept();
    });

    m_logsDialog = new QDialog(this);
    m_logsDialog->setWindowTitle(QStringLiteral("Queue & RTX 3050 Hardware Logs"));
    m_logsDialog->resize(760, 440);
    auto* logLay = new QVBoxLayout(m_logsDialog);
    m_safetyLogLabel = new QLabel(QStringLiteral("RTX 3050 Guard Active (VRAM Cap 2.70 GiB + CPU Offload + VAE Tiling)"), m_logsDialog);
    m_logConsole = new QPlainTextEdit(m_logsDialog);
    m_logConsole->setReadOnly(true);
    m_logConsole->setMaximumBlockCount(1000);
    logLay->addWidget(m_safetyLogLabel);
    logLay->addWidget(m_logConsole, 1);
}

void MainWindow::showStartScreen() {
    m_startPage->refreshRecentProjects();
    updateStatusBadges();
    m_rootStack->setCurrentIndex(0);
}

void MainWindow::startNewProject(GenerationMode mode) {
    m_mode = mode;
    if (mode != GenerationMode::Image) {
        m_pages.clear();
        m_pages.append(PageDocument::createNew(mode, 1));
        m_currentPageIdx = 0;
        m_currentPanelIdx = 0;
        m_currentBubbleId.clear();
    }
    m_storyPromptMode = true;
    m_storyDraftPrompt.clear();
    m_storyModeBtn->setChecked(true);
    m_promptPrimaryEdit->clear();
    m_promptSecondaryEdit->clear();

    applyWorkspaceModeUi();
    m_rootStack->setCurrentIndex(1);
}

void MainWindow::openProjectFromFile(const QString& filePath) {
    QString projName;
    QList<PageDocument> loaded;
    if (!ProjectSerializer::loadProject(filePath, projName, loaded)) {
        QMessageBox::warning(this, QStringLiteral("Open Project"), QStringLiteral("Could not load %1").arg(filePath));
        return;
    }
    m_pages = loaded;
    m_mode = m_pages.first().mode == GenerationMode::Manga ? GenerationMode::Manga : GenerationMode::Comic;
    m_currentPageIdx = 0;
    m_currentPanelIdx = 0;
    applyWorkspaceModeUi();
    m_rootStack->setCurrentIndex(1);
}

void MainWindow::applyWorkspaceModeUi() {
    const bool isImage = (m_mode == GenerationMode::Image);
    const bool isManga = (m_mode == GenerationMode::Manga);

    m_storyModeBtn->setVisible(!isImage);
    m_panelModeBtn->setVisible(!isImage);
    m_captionsToggleBtn->setVisible(!isImage);
    m_rtlToggleBtn->setVisible(isManga);
    m_mangaBwToggleBtn->setVisible(isManga);
    m_pageNavWidget->setVisible(!isImage);
    m_genAllPanelsBtn->setVisible(!isImage && !m_storyPromptMode);
    m_bubbleStrip->setVisible(!isImage && m_captionsToggleBtn->isChecked());
    m_exportPdfBtn->setVisible(!isImage);
    m_saveProjBtn->setVisible(!isImage);
    m_imageBatchWidget->setVisible(isImage);

    m_canvasStack->setCurrentIndex(isImage ? 1 : 0);

    if (isManga) {
        m_mangaBwToggleBtn->setChecked(true);
        m_rtlToggleBtn->setChecked(m_currentPageIdx < m_pages.size() ? m_pages[m_currentPageIdx].rightToLeft : true);
    }

    refreshStyleOptions();
    refreshGridOrSizeOptions();

    if (isImage) {
        m_promptPrimaryEdit->setPlaceholderText(QStringLiteral("1. DESCRIBE YOUR IMAGE (ANY LENGTH, UNLIMITED)..."));
        m_promptSecondaryEdit->setPlaceholderText(QStringLiteral("2. EXTRA STYLE OR LIGHTING (OPTIONAL)"));
    } else {
        onStoryVsPanelModeChanged(m_storyPromptMode);
        refreshPageControls();
    }
}

void MainWindow::refreshStyleOptions() {
    m_styleCombo->clear();
    for (const auto& p : PromptComposer::presetsForMode(m_mode)) {
        m_styleCombo->addItem(p.name.toUpper(), p.name);
    }
}

void MainWindow::refreshGridOrSizeOptions() {
    m_syncingUi = true;
    m_gridOrSizeCombo->clear();

    if (m_mode == GenerationMode::Image) {
        m_gridOrSizeCombo->addItem(QStringLiteral("1:1  (512x512 Safe)"), QSize(512, 512));
        m_gridOrSizeCombo->addItem(QStringLiteral("2:3  (512x768 Portrait)"), QSize(512, 768));
        m_gridOrSizeCombo->addItem(QStringLiteral("3:2  (768x512 Landscape)"), QSize(768, 512));
        m_gridOrSizeCombo->addItem(QStringLiteral("9:16 (512x896 Tall)"), QSize(512, 896));
        m_gridOrSizeCombo->addItem(QStringLiteral("16:9 (896x512 Wide)"), QSize(896, 512));
        m_gridOrSizeCombo->addItem(QStringLiteral("HD   (768x768)"), QSize(768, 768));
    } else {
        const QList<PageLayoutType> layouts = {
            PageLayoutType::ComicGrid1,
            PageLayoutType::Grid2x2,
            PageLayoutType::Dynamic3Panel,
            PageLayoutType::Classic2x3,
            PageLayoutType::Strip2x1,
            PageLayoutType::SingleSplash,
            PageLayoutType::MangaShonenSpread,
            PageLayoutType::Manga4Koma,
            PageLayoutType::WebtoonVertical
        };
        for (PageLayoutType lt : layouts) {
            m_gridOrSizeCombo->addItem(PageCompositor::createLayoutThumbnail(lt),
                                       PageCompositor::layoutDisplayName(lt),
                                       static_cast<int>(lt));
        }
        if (m_currentPageIdx < m_pages.size()) {
            const int idx = m_gridOrSizeCombo->findData(static_cast<int>(m_pages[m_currentPageIdx].layout));
            if (idx >= 0) m_gridOrSizeCombo->setCurrentIndex(idx);
        }
    }
    m_syncingUi = false;
}

void MainWindow::onStoryVsPanelModeChanged(bool storyMode) {
    if (!storyMode && m_storyPromptMode) {
        m_storyDraftPrompt = m_promptPrimaryEdit->text();
    }
    m_storyPromptMode = storyMode;
    m_genAllPanelsBtn->setVisible(m_mode != GenerationMode::Image && !storyMode);
    if (storyMode) {
        m_promptPrimaryEdit->setPlaceholderText(QStringLiteral("1. STORY (EG. DETECTIVE DOG CHASES CYBORG IN RAIN)"));
        m_promptSecondaryEdit->setPlaceholderText(QStringLiteral("2. EXTRA STYLE / MOOD (EG. 'RAIN, NEON')"));
        m_syncingUi = true;
        m_promptPrimaryEdit->setText(m_storyDraftPrompt);
        m_syncingUi = false;
    } else {
        m_promptPrimaryEdit->setPlaceholderText(QStringLiteral("1. PANEL #%1 SCENE PROMPT...").arg(m_currentPanelIdx + 1));
        m_promptSecondaryEdit->setPlaceholderText(QStringLiteral("2. EXTRA DETAILS / CAMERA FRAMING"));
        syncPanelEditorFromCurrent();
    }
}

void MainWindow::onModelCatalogUpdated() {
    if (m_genParams.modelRelativeId.isEmpty() && !m_modelCatalog->checkpoints().isEmpty()) {
        m_genParams.modelRelativeId = m_modelCatalog->checkpoints().first().relativeId;
    }
    updateStatusBadges();
}

void MainWindow::onCharactersChanged() {
    rebuildCharacterChips();
    const int n = m_characterManager->characters().size();
    m_charsTopBtn->setText(QStringLiteral("Characters (%1)").arg(n));
}

void MainWindow::rebuildCharacterChips() {
    const QStringList prevSel = selectedCharacterIds();
    auto* layout = qobject_cast<QHBoxLayout*>(m_charStripWidget->layout());
    while (layout->count() > 0) {
        QLayoutItem* item = layout->takeAt(0);
        if (item->widget()) item->widget()->deleteLater();
        delete item;
    }
    m_charChips.clear();

    const auto& chars = m_characterManager->characters();
    m_charStripWidget->setVisible(!chars.isEmpty());
    if (chars.isEmpty()) return;

    auto* lbl = new QLabel(QStringLiteral("Constant Character Lock:"), m_charStripWidget);
    lbl->setStyleSheet(QStringLiteral("color:#475569; font-size:12px; font-weight:700;"));
    layout->addWidget(lbl);

    for (const CharacterProfile& ch : chars) {
        auto* btn = new QPushButton(ch.name, m_charStripWidget);
        btn->setObjectName(QStringLiteral("CharChip"));
        btn->setCheckable(true);
        btn->setProperty("charId", ch.id);
        btn->setChecked(prevSel.contains(ch.id));
        btn->setToolTip(QStringLiteral("Seed: %1\nDNA: %2").arg(ch.lockedSeed).arg(ch.appearanceDna));
        connect(btn, &QPushButton::toggled, this, &MainWindow::syncCurrentPanelFromEditor);
        layout->addWidget(btn);
        m_charChips.append(btn);
    }
    layout->addStretch(1);
}

QStringList MainWindow::selectedCharacterIds() const {
    QStringList ids;
    for (QPushButton* b : m_charChips) {
        if (b->isChecked()) ids.append(b->property("charId").toString());
    }
    return ids;
}

void MainWindow::setSelectedCharacterIds(const QStringList& ids) {
    for (QPushButton* b : m_charChips) {
        b->blockSignals(true);
        b->setChecked(ids.contains(b->property("charId").toString()));
        b->blockSignals(false);
    }
}

void MainWindow::onTelemetryUpdated(const HardwareTelemetry& t) {
    updateStatusBadges();
    if (!t.nvidiaAvailable) return;
    const bool warn = !t.warningText.isEmpty() || t.gpuTempC >= m_safety.thermalPauseTempC;
    m_safetyTopBtn->setText(QStringLiteral("RTX 3050: %1/%2 MiB • %3°C")
                                .arg(t.vramUsedMiB)
                                .arg(t.vramTotalMiB)
                                .arg(t.gpuTempC));
    m_safetyTopBtn->setStyleSheet(
        warn
            ? QStringLiteral("background:#fef3c7; color:#92400e; border:1px solid #fcd34d; border-radius:12px; padding:5px 11px; font-weight:700;")
            : QStringLiteral("background:#dcfce7; color:#166534; border:1px solid #86efac; border-radius:12px; padding:5px 11px; font-weight:700;"));
}

void MainWindow::updateStatusBadges() {
    const int ckpts = m_modelCatalog->checkpoints().size();
    const bool hasModel = ckpts > 0;
    m_noModelBanner->setVisible(!hasModel);
    m_modelsTopBtn->setText(hasModel ? QStringLiteral("Models (%1)").arg(ckpts) : QStringLiteral("Models (None!)"));

    const auto t = m_safetyMonitor->currentTelemetry();
    const QString gpuTxt = t.nvidiaAvailable
                               ? QStringLiteral("RTX 3050 Safe: %1/%2 MiB • %3°C").arg(t.vramUsedMiB).arg(t.vramTotalMiB).arg(t.gpuTempC)
                               : QStringLiteral("RTX 3050 Safe: Guard Active");
    const QString modTxt = hasModel
                               ? QStringLiteral("Models: %1 Ready").arg(ckpts)
                               : QStringLiteral("Models: Download / Import Required");
    m_startPage->updateStatusSummary(modTxt, gpuTxt, hasModel);
}

void MainWindow::onDevicesDetected(const QString& preferredVulkanId, const QStringList& devices) {
    m_logConsole->appendPlainText(QStringLiteral("[Devices] %1").arg(devices.join(QStringLiteral(", "))));
    if (m_safety.backendDevice.isEmpty() && !preferredVulkanId.isEmpty()) {
        m_safety.backendDevice = preferredVulkanId;
        m_serverClient->setSafetySettings(m_safety);
        m_logConsole->appendPlainText(QStringLiteral("[RTX 3050] Selected GPU backend: %1").arg(preferredVulkanId));
    }
}

GenerationRequest MainWindow::makeBaseRequest() const {
    GenerationRequest req;
    req.mode = m_mode;
    req.stylePreset = m_styleCombo->currentData().toString();
    req.characterIds = selectedCharacterIds();

    QString modelId = m_genParams.modelRelativeId;
    if (modelId.isEmpty() && !m_modelCatalog->checkpoints().isEmpty()) {
        modelId = m_modelCatalog->checkpoints().first().relativeId;
    }
    req.modelId = modelId;
    req.recipeId = ModelCatalog::inferRecipeForFilename(modelId);
    req.negativePrompt = m_genParams.negativePrompt;
    req.steps = m_genParams.steps;
    req.cfgScale = m_genParams.cfgScale;
    req.sampler = m_genParams.sampler;
    req.scheduler = m_genParams.scheduler;
    req.seed = m_genParams.seed;
    req.loraName = m_genParams.loraRelativeId;
    req.loraWeight = m_genParams.loraWeight;
    req.initImagePath = m_genParams.initImagePath;
    req.initStrength = m_genParams.initStrength;

    req.enableMangaBwFilter = (m_mode == GenerationMode::Manga && m_mangaBwToggleBtn->isChecked());
    req.mangaScreentoneStrength = 0.55;
    req.enableComicInkFilter = (m_mode == GenerationMode::Comic);
    return req;
}

void MainWindow::onGoClicked() {
    if (!m_modelCatalog->hasAnyCheckpoint()) {
        onOpenModelManager();
        return;
    }

    const QString primary = m_promptPrimaryEdit->text().trimmed();
    const QString secondary = m_promptSecondaryEdit->text().trimmed();
    if (primary.isEmpty() && selectedCharacterIds().isEmpty()) {
        QMessageBox::information(this, QStringLiteral("Prompt Needed"),
                                 QStringLiteral("Type a story/image prompt or select a Character first."));
        return;
    }

    if (m_mode == GenerationMode::Image) {
        GenerationRequest req = makeBaseRequest();
        req.prompt = secondary.isEmpty() ? primary : QStringLiteral("%1, %2").arg(primary, secondary);
        const QSize sz = m_gridOrSizeCombo->currentData().toSize();
        req.width = sz.width() > 0 ? sz.width() : 512;
        req.height = sz.height() > 0 ? sz.height() : 512;
        req.batchCount = m_batchSpin->value();
        req.endlessLoop = m_endlessToggleBtn->isChecked();
        m_queue->enqueue(req);
        return;
    }

    if (m_currentPageIdx >= m_pages.size()) return;
    PageDocument& page = m_pages[m_currentPageIdx];

    if (m_storyPromptMode) {
        // Story (Normal) Mode: automatically expand single story prompt across ALL panels on the page!
        const int n = page.panels.size();
        const auto beats = StoryBeatPlanner::planPanels(primary, secondary, n, m_mode);
        QList<GenerationRequest> batch;
        for (int i = 0; i < beats.size() && i < page.panels.size(); ++i) {
            page.panels[i].scenePrompt = beats[i].scenePrompt;
            page.panels[i].cameraShot = beats[i].cameraShot;
            if (page.panels[i].characterIds.isEmpty()) {
                page.panels[i].characterIds = selectedCharacterIds();
            }

            GenerationRequest req = makeBaseRequest();
            req.prompt = beats[i].scenePrompt;
            req.cameraShot = beats[i].cameraShot;
            req.characterIds = page.panels[i].characterIds;
            req.width = 512;
            req.height = 512;
            req.targetPageId = page.id;
            req.targetPanelId = page.panels[i].id;
            req.panelIndex = i;
            req.label = QStringLiteral("%1 Panel %2").arg(page.title).arg(i + 1);
            batch.append(req);
        }
        m_pageCanvas->setPageDocument(page);
        m_queue->enqueueMany(batch);
    } else {
        // Panel-by-Panel Mode: generate ONLY the selected panel
        if (m_currentPanelIdx < 0 || m_currentPanelIdx >= page.panels.size()) return;
        PanelItem& p = page.panels[m_currentPanelIdx];
        p.scenePrompt = secondary.isEmpty() ? primary : QStringLiteral("%1, %2").arg(primary, secondary);
        p.characterIds = selectedCharacterIds();
        m_pageCanvas->setPageDocument(page);

        GenerationRequest req = makeBaseRequest();
        req.prompt = p.scenePrompt;
        req.cameraShot = p.cameraShot;
        req.characterIds = p.characterIds;
        req.width = 512;
        req.height = 512;
        req.targetPageId = page.id;
        req.targetPanelId = p.id;
        req.panelIndex = m_currentPanelIdx;
        req.label = QStringLiteral("%1 Panel %2").arg(page.title).arg(m_currentPanelIdx + 1);
        m_queue->enqueue(req);
    }
}

void MainWindow::onGenerateAllPanelsClicked() {
    if (!m_modelCatalog->hasAnyCheckpoint()) {
        onOpenModelManager();
        return;
    }
    if (m_currentPageIdx >= m_pages.size()) return;
    const PageDocument& page = m_pages[m_currentPageIdx];
    QList<GenerationRequest> batch;
    for (int i = 0; i < page.panels.size(); ++i) {
        const PanelItem& p = page.panels[i];
        if (!p.imagePath.isEmpty()) continue;

        GenerationRequest req = makeBaseRequest();
        req.prompt = p.scenePrompt.trimmed().isEmpty()
                         ? QStringLiteral("story panel %1").arg(i + 1)
                         : p.scenePrompt;
        req.cameraShot = p.cameraShot;
        req.characterIds = p.characterIds.isEmpty() ? selectedCharacterIds() : p.characterIds;
        req.width = 512;
        req.height = 512;
        req.targetPageId = page.id;
        req.targetPanelId = p.id;
        req.panelIndex = i;
        req.label = QStringLiteral("%1 Panel %2").arg(page.title).arg(i + 1);
        batch.append(req);
    }
    if (!batch.isEmpty()) {
        m_queue->enqueueMany(batch);
    }
}

void MainWindow::onGenerateCharacterPortrait(const CharacterProfile& profile) {
    if (!m_modelCatalog->hasAnyCheckpoint()) {
        onOpenModelManager();
        return;
    }
    GenerationRequest req = makeBaseRequest();
    req.mode = GenerationMode::Image;
    req.label = QStringLiteral("Character Ref: %1").arg(profile.name);
    req.prompt = QStringLiteral("character reference portrait, clear face and outfit, neutral background");
    req.stylePreset = QStringLiteral("Character Turnaround Sheet");
    req.characterIds = {profile.id};
    req.width = 512;
    req.height = 640;
    req.seed = profile.lockedSeed;
    req.saveAsCharacterRef = true;
    req.targetCharacterId = profile.id;
    m_queue->enqueue(req);
}

void MainWindow::onQueueChanged(int pending, bool running, bool endlessMode) {
    m_miniProgressBar->setVisible(running || pending > 0);
    m_stopBtn->setVisible(running || pending > 0);
    if (!running && pending == 0) {
        m_statusLabel->setText(QStringLiteral("Ready (%1 generated)").arg(m_queue->completedTotalCount()));
        m_miniProgressBar->setValue(0);
    } else {
        m_statusLabel->setText(
            endlessMode
                ? QStringLiteral("∞ Endless Stream | %1 queued | %2 done").arg(pending).arg(m_queue->completedTotalCount())
                : QStringLiteral("Generating (%1 left in queue)...").arg(pending));
    }
}

void MainWindow::onJobStarted(const GenerationRequest& req, const QString& safetyNotice) {
    if (!safetyNotice.isEmpty()) {
        m_safetyLogLabel->setText(safetyNotice);
        m_logConsole->appendPlainText(QStringLiteral("[RTX 3050 Guard] ") + safetyNotice);
    }
    m_logConsole->appendPlainText(QStringLiteral("[Start] %1 (%2x%3)").arg(req.label, QString::number(req.width), QString::number(req.height)));
}

void MainWindow::onJobProgress(const QString& stage, int step, int totalSteps, const QImage& preview) {
    if (totalSteps > 0) {
        m_miniProgressBar->setMaximum(totalSteps);
        m_miniProgressBar->setValue(step);
        m_statusLabel->setText(QStringLiteral("%1: %2 / %3").arg(stage).arg(step).arg(totalSteps));
    } else {
        m_miniProgressBar->setMaximum(0);
        m_statusLabel->setText(QStringLiteral("Stage: %1...").arg(stage));
    }
    if (!preview.isNull() && m_mode == GenerationMode::Image) {
        m_lastImage = preview;
        updateActiveImagePreview(preview);
    }
}

void MainWindow::onArtifactProduced(const GeneratedArtifact& art, const GenerationRequest& req) {
    m_lastGeneratedImagePath = art.filePath;
    m_lastGeneratedSeed = art.seed;
    m_galleryWidget->appendArtifact(art);

    if (req.saveAsCharacterRef && !req.targetCharacterId.isEmpty()) {
        m_characterManager->attachReferenceImage(req.targetCharacterId, art.filePath, art.seed);
        m_charVaultWidget->refreshList(req.targetCharacterId);
    }

    if (!req.targetPageId.isEmpty() && !req.targetPanelId.isEmpty()) {
        for (int p = 0; p < m_pages.size(); ++p) {
            if (m_pages[p].id != req.targetPageId) continue;
            for (int k = 0; k < m_pages[p].panels.size(); ++k) {
                if (m_pages[p].panels[k].id == req.targetPanelId) {
                    m_pages[p].panels[k].imagePath = art.filePath;
                    m_pages[p].panels[k].usedSeed = art.seed;
                    if (p == m_currentPageIdx) {
                        m_pageCanvas->setPageDocument(m_pages[p]);
                    }
                    break;
                }
            }
        }
    }

    QImage loaded(art.filePath);
    if (!loaded.isNull() && m_mode == GenerationMode::Image) {
        m_lastImage = loaded;
        updateActiveImagePreview(loaded);
        m_statusLabel->setText(QStringLiteral("Done: %1x%2 | Seed %3").arg(art.width).arg(art.height).arg(art.seed));
    }
}

void MainWindow::updateActiveImagePreview(const QImage& img) {
    if (img.isNull()) return;
    const QSize targetSz = m_imagePreviewLabel->size() * m_imageZoom;
    m_imagePreviewLabel->setPixmap(QPixmap::fromImage(img).scaled(targetSz, Qt::KeepAspectRatio, Qt::SmoothTransformation));
}

void MainWindow::onOpenModelManager() {
    ModelManagerDialog dlg(m_modelCatalog, this);
    dlg.exec();
    m_modelCatalog->scanLocalModels();
}

void MainWindow::onOpenSettings() {
    SafetySettingsDialog dlg(m_safety, m_genParams, m_safetyMonitor->currentTelemetry(), m_modelCatalog, this);
    if (dlg.exec() == QDialog::Accepted) {
        m_safety = dlg.resultSettings();
        m_genParams = dlg.resultGenParams();
        m_serverClient->setSafetySettings(m_safety);
        m_queue->setSafetySettings(m_safety);
        saveSettings();
    }
}

void MainWindow::onOpenCharactersDialog() {
    m_charVaultWidget->refreshList();
    m_charDialog->exec();
}

void MainWindow::onOpenGalleryDialog() {
    m_galleryDialog->exec();
}

void MainWindow::onOpenLogsDialog() {
    m_logsDialog->show();
    m_logsDialog->raise();
}

void MainWindow::refreshPageControls() {
    m_syncingUi = true;
    m_pageCombo->clear();
    for (int i = 0; i < m_pages.size(); ++i) {
        m_pageCombo->addItem(m_pages[i].title);
    }
    m_currentPageIdx = qBound(0, m_currentPageIdx, m_pages.size() - 1);
    m_pageCombo->setCurrentIndex(m_currentPageIdx);

    const PageDocument& page = m_pages[m_currentPageIdx];
    const int gIdx = m_gridOrSizeCombo->findData(static_cast<int>(page.layout));
    if (gIdx >= 0) m_gridOrSizeCombo->setCurrentIndex(gIdx);
    m_rtlToggleBtn->setChecked(page.rightToLeft);
    m_pageCanvas->setPageDocument(page);
    m_syncingUi = false;
}

void MainWindow::onPageSelectorChanged(int idx) {
    if (m_syncingUi || idx < 0 || idx >= m_pages.size()) return;
    m_currentPageIdx = idx;
    m_currentPanelIdx = 0;
    m_pageCanvas->setPageDocument(m_pages[idx]);
    m_pageCanvas->setSelectedPanelIndex(0);
    if (!m_storyPromptMode) syncPanelEditorFromCurrent();
}

void MainWindow::onAddPageClicked() {
    PageDocument next = PageDocument::createNew(m_mode, m_pages.size() + 1);
    m_pages.append(next);
    m_currentPageIdx = m_pages.size() - 1;
    m_currentPanelIdx = 0;
    refreshPageControls();
    if (!m_storyPromptMode) syncPanelEditorFromCurrent();
}

void MainWindow::onDeletePageClicked() {
    if (m_pages.size() <= 1) return;
    m_pages.removeAt(m_currentPageIdx);
    m_currentPageIdx = qBound(0, m_currentPageIdx, m_pages.size() - 1);
    m_currentPanelIdx = 0;
    refreshPageControls();
}

void MainWindow::onGridChanged(int idx) {
    if (m_syncingUi || m_mode == GenerationMode::Image || m_currentPageIdx >= m_pages.size()) return;
    const auto lt = static_cast<PageLayoutType>(m_gridOrSizeCombo->itemData(idx).toInt());
    PageDocument& page = m_pages[m_currentPageIdx];
    page.layout = lt;
    const int needed = PageCompositor::defaultPanelCount(lt);
    while (page.panels.size() < needed) {
        page.panels.append(PanelItem::createNew(page.panels.size()));
    }
    m_pageCanvas->setPageDocument(page);
}

void MainWindow::onRtlToggled(bool checked) {
    if (m_syncingUi || m_currentPageIdx >= m_pages.size()) return;
    m_pages[m_currentPageIdx].rightToLeft = checked;
    m_pageCanvas->setPageDocument(m_pages[m_currentPageIdx]);
}

void MainWindow::onPanelSelected(int panelIdx) {
    m_currentPanelIdx = panelIdx;
    if (!m_storyPromptMode) {
        m_promptPrimaryEdit->setPlaceholderText(QStringLiteral("1. PANEL #%1 SCENE PROMPT...").arg(m_currentPanelIdx + 1));
        syncPanelEditorFromCurrent();
    }
}

void MainWindow::syncPanelEditorFromCurrent() {
    if (m_storyPromptMode || m_mode == GenerationMode::Image || m_currentPageIdx >= m_pages.size()) return;
    const PageDocument& page = m_pages[m_currentPageIdx];
    if (m_currentPanelIdx < 0 || m_currentPanelIdx >= page.panels.size()) return;

    m_syncingUi = true;
    const PanelItem& p = page.panels[m_currentPanelIdx];
    m_promptPrimaryEdit->setText(p.scenePrompt);
    setSelectedCharacterIds(p.characterIds);
    m_syncingUi = false;
}

void MainWindow::syncCurrentPanelFromEditor() {
    if (m_syncingUi || m_storyPromptMode || m_mode == GenerationMode::Image || m_currentPageIdx >= m_pages.size()) return;
    PageDocument& page = m_pages[m_currentPageIdx];
    if (m_currentPanelIdx < 0 || m_currentPanelIdx >= page.panels.size()) return;

    page.panels[m_currentPanelIdx].scenePrompt = m_promptPrimaryEdit->text().trimmed();
    page.panels[m_currentPanelIdx].characterIds = selectedCharacterIds();
    m_pageCanvas->setPageDocument(page);
}

void MainWindow::onAddBubbleClicked(BubbleStyle style) {
    if (m_currentPageIdx >= m_pages.size()) return;
    PageDocument& page = m_pages[m_currentPageIdx];
    if (m_currentPanelIdx < 0 || m_currentPanelIdx >= page.panels.size()) return;

    const QString txt = m_bubbleTextEdit->text().trimmed().isEmpty()
                            ? (style == BubbleStyle::MangaSfx ? QStringLiteral("BAM!") : QStringLiteral("Line..."))
                            : m_bubbleTextEdit->text().trimmed();
    SpeechBubble b = SpeechBubble::createNew(txt, style);
    b.fontSizePt = m_bubbleFontSpin->value();
    page.panels[m_currentPanelIdx].bubbles.append(b);
    m_currentBubbleId = b.id;
    m_pageCanvas->setPageDocument(page);
    m_pageCanvas->setSelectedBubbleId(b.id);
}

void MainWindow::onUpdateSelectedBubble() {
    if (m_currentPageIdx >= m_pages.size() || m_currentBubbleId.isEmpty()) return;
    PageDocument& page = m_pages[m_currentPageIdx];
    if (m_currentPanelIdx < 0 || m_currentPanelIdx >= page.panels.size()) return;

    for (SpeechBubble& b : page.panels[m_currentPanelIdx].bubbles) {
        if (b.id == m_currentBubbleId) {
            b.text = m_bubbleTextEdit->text();
            b.fontSizePt = m_bubbleFontSpin->value();
            m_pageCanvas->setPageDocument(page);
            return;
        }
    }
}

void MainWindow::onDeleteSelectedBubble() {
    if (m_currentPageIdx >= m_pages.size() || m_currentBubbleId.isEmpty()) return;
    PageDocument& page = m_pages[m_currentPageIdx];
    if (m_currentPanelIdx < 0 || m_currentPanelIdx >= page.panels.size()) return;

    auto& bubbles = page.panels[m_currentPanelIdx].bubbles;
    for (int i = 0; i < bubbles.size(); ++i) {
        if (bubbles[i].id == m_currentBubbleId) {
            bubbles.removeAt(i);
            m_currentBubbleId.clear();
            m_pageCanvas->setPageDocument(page);
            return;
        }
    }
}

void MainWindow::onClearSelectedPanel() {
    if (m_currentPageIdx >= m_pages.size()) return;
    PageDocument& page = m_pages[m_currentPageIdx];
    if (m_currentPanelIdx < 0 || m_currentPanelIdx >= page.panels.size()) return;
    page.panels[m_currentPanelIdx].imagePath.clear();
    page.panels[m_currentPanelIdx].bubbles.clear();
    m_pageCanvas->setPageDocument(page);
}

void MainWindow::onExportPngClicked() {
    if (m_mode == GenerationMode::Image) {
        if (m_lastGeneratedImagePath.isEmpty() || !QFileInfo::exists(m_lastGeneratedImagePath)) return;
        const QString dest = QFileDialog::getSaveFileName(this, QStringLiteral("Save Image As"), QString(), QStringLiteral("PNG (*.png)"));
        if (!dest.isEmpty()) {
            QFile::remove(dest);
            QFile::copy(m_lastGeneratedImagePath, dest);
        }
        return;
    }

    if (m_currentPageIdx >= m_pages.size()) return;
    const QString defaultPath = QDir(QDir(m_rootDir).filePath(QStringLiteral("outputs")))
                                    .filePath(QStringLiteral("%1_page_%2.png").arg(modeToString(m_mode)).arg(m_currentPageIdx + 1));
    const QString dest = QFileDialog::getSaveFileName(this, QStringLiteral("Export Page PNG"), defaultPath, QStringLiteral("PNG (*.png);;JPEG (*.jpg)"));
    if (!dest.isEmpty()) {
        PageCompositor::exportPageToImage(m_pages[m_currentPageIdx], dest);
    }
}

void MainWindow::onExportPdfClicked() {
    const QString defaultPath = QDir(QDir(m_rootDir).filePath(QStringLiteral("outputs")))
                                    .filePath(QStringLiteral("%1_issue.pdf").arg(modeToString(m_mode)));
    const QString dest = QFileDialog::getSaveFileName(this, QStringLiteral("Export Issue PDF"), defaultPath, QStringLiteral("PDF (*.pdf)"));
    if (!dest.isEmpty()) {
        PageCompositor::exportPagesToPdf(m_pages, dest);
    }
}

void MainWindow::onSaveProjectClicked() {
    const QString defaultPath = QDir(QDir(m_rootDir).filePath(QStringLiteral("projects")))
                                    .filePath(QStringLiteral("%1_story.imagine.json").arg(modeToString(m_mode)));
    const QString dest = QFileDialog::getSaveFileName(this, QStringLiteral("Save Project"), defaultPath, QStringLiteral("Imagine Project (*.imagine.json)"));
    if (!dest.isEmpty()) {
        ProjectSerializer::saveProject(dest, QFileInfo(dest).completeBaseName(), m_pages);
        m_statusLabel->setText(QStringLiteral("Saved %1").arg(QFileInfo(dest).fileName()));
    }
}

void MainWindow::loadSettings() {
    QSettings qs(QDir(m_rootDir).filePath(QStringLiteral("imagine_settings.ini")), QSettings::IniFormat);
    m_safety.preset = static_cast<SafetyPreset>(qs.value(QStringLiteral("safety/preset"), static_cast<int>(SafetyPreset::Rtx3050Strict)).toInt());
    m_safety.backendDevice = qs.value(QStringLiteral("safety/backendDevice")).toString();
    m_safety.maxVramGiB = qs.value(QStringLiteral("safety/maxVramGiB"), 2.70).toDouble();
    m_safety.maxRamGiB = qs.value(QStringLiteral("safety/maxRamGiB"), 9.0).toDouble();
    m_safety.offloadToCpu = qs.value(QStringLiteral("safety/offloadToCpu"), true).toBool();
    m_safety.flashAttention = qs.value(QStringLiteral("safety/flashAttention"), true).toBool();
    m_safety.forceVaeTiling = qs.value(QStringLiteral("safety/forceVaeTiling"), true).toBool();
    m_safety.vaeTileSize = qs.value(QStringLiteral("safety/vaeTileSize"), 256).toInt();
    m_safety.maxSafeWidth = qs.value(QStringLiteral("safety/maxSafeWidth"), 768).toInt();
    m_safety.maxSafeHeight = qs.value(QStringLiteral("safety/maxSafeHeight"), 768).toInt();
    m_safety.autoSafeDownscale = qs.value(QStringLiteral("safety/autoSafeDownscale"), true).toBool();
    m_safety.thermalPauseTempC = qs.value(QStringLiteral("safety/thermalPauseTempC"), 83).toInt();
    m_safety.minFreeVramMiB = qs.value(QStringLiteral("safety/minFreeVramMiB"), 400).toInt();
    m_safety.batchCooldownMs = qs.value(QStringLiteral("safety/batchCooldownMs"), 350).toInt();
    m_safety.allowUnsafeOverrides = qs.value(QStringLiteral("safety/allowUnsafeOverrides"), false).toBool();

    m_genParams.modelRelativeId = qs.value(QStringLiteral("gen/modelRelativeId")).toString();
    m_genParams.negativePrompt = qs.value(QStringLiteral("gen/negativePrompt")).toString();
    m_genParams.steps = qs.value(QStringLiteral("gen/steps"), 20).toInt();
    m_genParams.cfgScale = qs.value(QStringLiteral("gen/cfgScale"), 7.0).toDouble();
    m_genParams.sampler = qs.value(QStringLiteral("gen/sampler"), QStringLiteral("euler_a")).toString();
    m_genParams.scheduler = qs.value(QStringLiteral("gen/scheduler"), QStringLiteral("karras")).toString();
    m_genParams.seed = qs.value(QStringLiteral("gen/seed"), -1).toLongLong();
    m_genParams.loraRelativeId = qs.value(QStringLiteral("gen/loraRelativeId")).toString();
    m_genParams.loraWeight = qs.value(QStringLiteral("gen/loraWeight"), 0.75).toDouble();
}

void MainWindow::saveSettings() const {
    QSettings qs(QDir(m_rootDir).filePath(QStringLiteral("imagine_settings.ini")), QSettings::IniFormat);
    qs.setValue(QStringLiteral("safety/preset"), static_cast<int>(m_safety.preset));
    qs.setValue(QStringLiteral("safety/backendDevice"), m_safety.backendDevice);
    qs.setValue(QStringLiteral("safety/maxVramGiB"), m_safety.maxVramGiB);
    qs.setValue(QStringLiteral("safety/maxRamGiB"), m_safety.maxRamGiB);
    qs.setValue(QStringLiteral("safety/offloadToCpu"), m_safety.offloadToCpu);
    qs.setValue(QStringLiteral("safety/flashAttention"), m_safety.flashAttention);
    qs.setValue(QStringLiteral("safety/forceVaeTiling"), m_safety.forceVaeTiling);
    qs.setValue(QStringLiteral("safety/vaeTileSize"), m_safety.vaeTileSize);
    qs.setValue(QStringLiteral("safety/maxSafeWidth"), m_safety.maxSafeWidth);
    qs.setValue(QStringLiteral("safety/maxSafeHeight"), m_safety.maxSafeHeight);
    qs.setValue(QStringLiteral("safety/autoSafeDownscale"), m_safety.autoSafeDownscale);
    qs.setValue(QStringLiteral("safety/thermalPauseTempC"), m_safety.thermalPauseTempC);
    qs.setValue(QStringLiteral("safety/minFreeVramMiB"), m_safety.minFreeVramMiB);
    qs.setValue(QStringLiteral("safety/batchCooldownMs"), m_safety.batchCooldownMs);
    qs.setValue(QStringLiteral("safety/allowUnsafeOverrides"), m_safety.allowUnsafeOverrides);

    qs.setValue(QStringLiteral("gen/modelRelativeId"), m_genParams.modelRelativeId);
    qs.setValue(QStringLiteral("gen/negativePrompt"), m_genParams.negativePrompt);
    qs.setValue(QStringLiteral("gen/steps"), m_genParams.steps);
    qs.setValue(QStringLiteral("gen/cfgScale"), m_genParams.cfgScale);
    qs.setValue(QStringLiteral("gen/sampler"), m_genParams.sampler);
    qs.setValue(QStringLiteral("gen/scheduler"), m_genParams.scheduler);
    qs.setValue(QStringLiteral("gen/seed"), static_cast<qint64>(m_genParams.seed));
    qs.setValue(QStringLiteral("gen/loraRelativeId"), m_genParams.loraRelativeId);
    qs.setValue(QStringLiteral("gen/loraWeight"), m_genParams.loraWeight);
}

} // namespace Imagine
