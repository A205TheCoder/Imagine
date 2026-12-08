#include "StartPageWidget.h"

#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QVBoxLayout>

namespace Imagine {

StartPageWidget::StartPageWidget(const QString& projectsDir, QWidget* parent)
    : QWidget(parent), m_projectsDir(projectsDir) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(36, 28, 36, 28);
    root->setSpacing(18);

    // Header row
    auto* headerRow = new QHBoxLayout();
    auto* titleCol = new QVBoxLayout();
    auto* titleLbl = new QLabel(QStringLiteral("IMAGINE STUDIO"), this);
    titleLbl->setStyleSheet(QStringLiteral("font-size:26px; font-weight:800; color:#0f2942; letter-spacing:1px;"));
    auto* subLbl = new QLabel(QStringLiteral("Local Unlimited Image, Comic & Manga Generator • RTX 3050 Safe"), this);
    subLbl->setStyleSheet(QStringLiteral("font-size:13px; color:#475569;"));
    titleCol->addWidget(titleLbl);
    titleCol->addWidget(subLbl);

    m_modelBadge = new QLabel(QStringLiteral("Models: Checking..."), this);
    m_gpuBadge = new QLabel(QStringLiteral("RTX 3050 Safe: Active"), this);
    m_gpuBadge->setStyleSheet(QStringLiteral("background:#dcfce7; color:#166534; border:1px solid #86efac; border-radius:12px; padding:5px 12px; font-weight:600;"));
    m_modelBadge->setStyleSheet(QStringLiteral("background:#e0f2fe; color:#075985; border:1px solid #7dd3fc; border-radius:12px; padding:5px 12px; font-weight:600;"));

    auto* modelsBtn = new QPushButton(QStringLiteral("Models Manager"), this);
    auto* settingsBtn = new QPushButton(QStringLiteral("SETTINGS"), this);
    settingsBtn->setObjectName(QStringLiteral("DarkBtn"));

    headerRow->addLayout(titleCol);
    headerRow->addStretch(1);
    headerRow->addWidget(m_modelBadge);
    headerRow->addWidget(m_gpuBadge);
    headerRow->addWidget(modelsBtn);
    headerRow->addWidget(settingsBtn);
    root->addLayout(headerRow);

    // Big "Start New Project" prompt
    auto* sectionLbl = new QLabel(QStringLiteral("Start a New Project"), this);
    sectionLbl->setStyleSheet(QStringLiteral("font-size:18px; font-weight:700; color:#0f172a; margin-top:8px;"));
    root->addWidget(sectionLbl);

    auto* cardsRow = new QHBoxLayout();
    cardsRow->setSpacing(18);
    cardsRow->addWidget(createProjectCard(
        QStringLiteral("New Image Project"),
        QStringLiteral("Single images, portraits, concept art, unlimited batch or endless stream"),
        QStringLiteral("IMAGE"),
        QStringLiteral("#1d72f3"),
        GenerationMode::Image));
    cardsRow->addWidget(createProjectCard(
        QStringLiteral("New Comic Project"),
        QStringLiteral("Western comic grids, Story mode or Panel-by-Panel prompts, speech bubbles & PDF"),
        QStringLiteral("COMIC"),
        QStringLiteral("#ea580c"),
        GenerationMode::Comic));
    cardsRow->addWidget(createProjectCard(
        QStringLiteral("New Manga Project"),
        QStringLiteral("Right-to-left manga spreads, 4-Koma, B&W screentones, SFX & PDF export"),
        QStringLiteral("MANGA"),
        QStringLiteral("#db2777"),
        GenerationMode::Manga));
    root->addLayout(cardsRow);

    // Recent / Saved Projects
    auto* recentHeader = new QHBoxLayout();
    auto* recentLbl = new QLabel(QStringLiteral("Saved Comic & Manga Projects"), this);
    recentLbl->setStyleSheet(QStringLiteral("font-size:15px; font-weight:700; color:#0f172a; margin-top:8px;"));
    auto* openBtn = new QPushButton(QStringLiteral("Open Project File..."), this);
    recentHeader->addWidget(recentLbl);
    recentHeader->addStretch(1);
    recentHeader->addWidget(openBtn);
    root->addLayout(recentHeader);

    m_recentList = new QListWidget(this);
    m_recentList->setMinimumHeight(140);
    root->addWidget(m_recentList, 1);

    connect(modelsBtn, &QPushButton::clicked, this, &StartPageWidget::openModelsRequested);
    connect(settingsBtn, &QPushButton::clicked, this, &StartPageWidget::openSettingsRequested);
    connect(openBtn, &QPushButton::clicked, this, &StartPageWidget::openProjectDialogRequested);
    connect(m_recentList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* item) {
        const QString path = item->data(Qt::UserRole).toString();
        if (!path.isEmpty()) emit openProjectFileRequested(path);
    });

    refreshRecentProjects();
}

QPushButton* StartPageWidget::createProjectCard(const QString& title,
                                                const QString& subtitle,
                                                const QString& badge,
                                                const QString& accentHex,
                                                GenerationMode mode) {
    auto* btn = new QPushButton(this);
    btn->setMinimumHeight(170);
    btn->setCursor(Qt::PointingHandCursor);
    btn->setStyleSheet(QStringLiteral(
        "QPushButton { background:#ffffff; border:2px solid #0f2942; border-radius:12px; padding:18px; text-align:left; }"
        "QPushButton:hover { border-color:%1; background:#f8fafc; }")
                           .arg(accentHex));

    auto* layout = new QVBoxLayout(btn);
    layout->setSpacing(10);
    auto* badgeLbl = new QLabel(badge, btn);
    badgeLbl->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    badgeLbl->setStyleSheet(QStringLiteral(
        "background:%1; color:#ffffff; border-radius:6px; padding:3px 10px; font-weight:800; font-size:11px; letter-spacing:1px;")
                                .arg(accentHex));

    auto* titleLbl = new QLabel(title, btn);
    titleLbl->setStyleSheet(QStringLiteral("font-size:18px; font-weight:800; color:#0f172a; background:transparent;"));

    auto* subLbl = new QLabel(subtitle, btn);
    subLbl->setWordWrap(true);
    subLbl->setStyleSheet(QStringLiteral("font-size:13px; color:#475569; background:transparent;"));

    layout->addWidget(badgeLbl);
    layout->addWidget(titleLbl);
    layout->addWidget(subLbl);
    layout->addStretch(1);

    connect(btn, &QPushButton::clicked, this, [this, mode]() {
        emit newProjectRequested(mode);
    });
    return btn;
}

void StartPageWidget::refreshRecentProjects() {
    m_recentList->clear();
    QDir dir(m_projectsDir);
    const auto files = dir.entryInfoList({QStringLiteral("*.imagine.json")}, QDir::Files, QDir::Time);
    if (files.isEmpty()) {
        auto* empty = new QListWidgetItem(QStringLiteral("No saved projects yet — pick Image, Comic, or Manga above to start!"), m_recentList);
        empty->setFlags(Qt::NoItemFlags);
        return;
    }
    for (const QFileInfo& fi : files) {
        auto* item = new QListWidgetItem(QStringLiteral("%1  (%2)").arg(fi.completeBaseName(), fi.lastModified().toString(QStringLiteral("yyyy-MM-dd HH:mm"))), m_recentList);
        item->setData(Qt::UserRole, fi.absoluteFilePath());
    }
}

void StartPageWidget::updateStatusSummary(const QString& modelSummary, const QString& gpuSummary, bool hasModel) {
    m_modelBadge->setText(modelSummary);
    m_modelBadge->setStyleSheet(
        hasModel
            ? QStringLiteral("background:#dcfce7; color:#166534; border:1px solid #86efac; border-radius:12px; padding:5px 12px; font-weight:600;")
            : QStringLiteral("background:#fef3c7; color:#92400e; border:1px solid #fcd34d; border-radius:12px; padding:5px 12px; font-weight:600;"));
    m_gpuBadge->setText(gpuSummary);
}

} // namespace Imagine
