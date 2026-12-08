#include "GalleryWidget.h"

#include <QDesktopServices>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QIcon>
#include <QPixmap>
#include <QSplitter>
#include <QUrl>
#include <QVBoxLayout>

namespace Imagine {

GalleryWidget::GalleryWidget(const QString& outputsDir, QWidget* parent)
    : QWidget(parent), m_outputsDir(outputsDir) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(8, 8, 8, 8);

    auto* topBar = new QHBoxLayout();
    m_filterCombo = new QComboBox(this);
    m_filterCombo->addItem(QStringLiteral("All Outputs"), QStringLiteral("all"));
    m_filterCombo->addItem(QStringLiteral("Image Mode"), QStringLiteral("image"));
    m_filterCombo->addItem(QStringLiteral("Comic Mode"), QStringLiteral("comic"));
    m_filterCombo->addItem(QStringLiteral("Manga Mode"), QStringLiteral("manga"));

    m_countLabel = new QLabel(QStringLiteral("0 items (Unlimited Local Storage)"), this);
    auto* openOutBtn = new QPushButton(QStringLiteral("Open outputs/"), this);

    topBar->addWidget(new QLabel(QStringLiteral("Filter:"), this));
    topBar->addWidget(m_filterCombo);
    topBar->addWidget(m_countLabel, 1);
    topBar->addWidget(openOutBtn);
    root->addLayout(topBar);

    auto* splitter = new QSplitter(Qt::Horizontal, this);
    root->addWidget(splitter, 1);

    m_list = new QListWidget(this);
    m_list->setViewMode(QListView::IconMode);
    m_list->setIconSize(QSize(116, 116));
    m_list->setGridSize(QSize(134, 148));
    m_list->setResizeMode(QListView::Adjust);
    m_list->setMovement(QListView::Static);
    m_list->setUniformItemSizes(true);
    splitter->addWidget(m_list);

    auto* inspectPane = new QWidget(this);
    inspectPane->setMinimumWidth(240);
    auto* inspectLayout = new QVBoxLayout(inspectPane);

    m_previewLabel = new QLabel(QStringLiteral("Select an image"), this);
    m_previewLabel->setAlignment(Qt::AlignCenter);
    m_previewLabel->setMinimumSize(210, 210);
    m_previewLabel->setStyleSheet(QStringLiteral("background:#f1f5f9; border:1px solid #cbd5e1; border-radius:8px; color:#64748b;"));

    m_metaLabel = new QLabel(QString(), this);
    m_metaLabel->setWordWrap(true);
    m_metaLabel->setStyleSheet(QStringLiteral("color:#475569; font-size:12px;"));

    m_sendPanelBtn = new QPushButton(QStringLiteral("Send to Selected Panel"), this);
    m_sendPanelBtn->setObjectName(QStringLiteral("PrimaryBtn"));
    m_setCharRefBtn = new QPushButton(QStringLiteral("Bind as Character Reference"), this);
    m_reuseSeedBtn = new QPushButton(QStringLiteral("Reuse Seed"), this);

    inspectLayout->addWidget(m_previewLabel, 1);
    inspectLayout->addWidget(m_metaLabel);
    inspectLayout->addWidget(m_sendPanelBtn);
    inspectLayout->addWidget(m_setCharRefBtn);
    inspectLayout->addWidget(m_reuseSeedBtn);
    splitter->addWidget(inspectPane);
    splitter->setStretchFactor(0, 3);
    splitter->setStretchFactor(1, 1);

    connect(m_filterCombo, &QComboBox::currentIndexChanged, this, &GalleryWidget::rebuildView);
    connect(m_list, &QListWidget::itemSelectionChanged, this, &GalleryWidget::onItemSelected);
    connect(openOutBtn, &QPushButton::clicked, this, [this]() {
        QDesktopServices::openUrl(QUrl::fromLocalFile(m_outputsDir));
    });

    connect(m_sendPanelBtn, &QPushButton::clicked, this, [this]() {
        if (auto* item = m_list->currentItem()) {
            emit sendToSelectedPanelRequested(item->data(Qt::UserRole).toString(),
                                              item->data(Qt::UserRole + 1).toLongLong());
        }
    });
    connect(m_setCharRefBtn, &QPushButton::clicked, this, [this]() {
        if (auto* item = m_list->currentItem()) {
            emit setAsCharacterReferenceRequested(item->data(Qt::UserRole).toString(),
                                                  item->data(Qt::UserRole + 1).toLongLong());
        }
    });
    connect(m_reuseSeedBtn, &QPushButton::clicked, this, [this]() {
        if (auto* item = m_list->currentItem()) {
            emit reuseSeedRequested(item->data(Qt::UserRole + 1).toLongLong());
        }
    });
}

void GalleryWidget::setArtifacts(const QList<GeneratedArtifact>& artifacts) {
    m_artifacts = artifacts;
    rebuildView();
}

void GalleryWidget::appendArtifact(const GeneratedArtifact& artifact) {
    m_artifacts.prepend(artifact);
    rebuildView();
}

void GalleryWidget::rebuildView() {
    const QString filter = m_filterCombo->currentData().toString();
    m_list->clear();
    int shown = 0;

    for (const GeneratedArtifact& a : m_artifacts) {
        if (filter != QLatin1String("all") && modeToString(a.mode) != filter) {
            continue;
        }
        if (!QFileInfo::exists(a.filePath)) continue;

        QPixmap pm(a.filePath);
        auto* item = new QListWidgetItem(
            QIcon(pm.scaled(116, 116, Qt::KeepAspectRatio, Qt::SmoothTransformation)),
            QStringLiteral("[%1] #%2").arg(modeDisplayName(a.mode)).arg(a.seed),
            m_list);
        item->setData(Qt::UserRole, a.filePath);
        item->setData(Qt::UserRole + 1, static_cast<qint64>(a.seed));
        item->setData(Qt::UserRole + 2, a.prompt);
        item->setData(Qt::UserRole + 3, QStringLiteral("%1x%2 | %3").arg(a.width).arg(a.height).arg(modeDisplayName(a.mode)));
        ++shown;
    }

    m_countLabel->setText(QStringLiteral("%1 items shown (%2 total)").arg(shown).arg(m_artifacts.size()));
}

void GalleryWidget::onItemSelected() {
    auto* item = m_list->currentItem();
    if (!item) return;
    const QString path = item->data(Qt::UserRole).toString();
    const qint64 seed = item->data(Qt::UserRole + 1).toLongLong();
    const QString prompt = item->data(Qt::UserRole + 2).toString();
    const QString info = item->data(Qt::UserRole + 3).toString();

    QPixmap pm(path);
    if (!pm.isNull()) {
        m_previewLabel->setPixmap(pm.scaled(m_previewLabel->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }
    m_metaLabel->setText(QStringLiteral("%1 | Seed: %2\n%3").arg(info).arg(seed).arg(prompt.left(180)));
}

} // namespace Imagine
