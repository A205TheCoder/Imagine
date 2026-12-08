#include "CharacterVaultWidget.h"

#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QPixmap>
#include <QRandomGenerator>
#include <QSplitter>
#include <QVBoxLayout>

namespace Imagine {

CharacterVaultWidget::CharacterVaultWidget(CharacterManager* manager, QWidget* parent)
    : QWidget(parent), m_manager(manager) {
    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(8, 8, 8, 8);

    auto* splitter = new QSplitter(Qt::Horizontal, this);
    root->addWidget(splitter);

    // Left: character list + action buttons
    auto* leftPane = new QWidget(this);
    auto* leftLayout = new QVBoxLayout(leftPane);
    leftLayout->setContentsMargins(0, 0, 4, 0);

    m_list = new QListWidget(this);
    m_list->setMinimumWidth(210);
    leftLayout->addWidget(m_list, 1);

    auto* btnRow = new QHBoxLayout();
    auto* addBtn = new QPushButton(QStringLiteral("+ New"), this);
    addBtn->setObjectName(QStringLiteral("PrimaryBtn"));
    auto* dupBtn = new QPushButton(QStringLiteral("Duplicate"), this);
    auto* delBtn = new QPushButton(QStringLiteral("Delete"), this);
    btnRow->addWidget(addBtn);
    btnRow->addWidget(dupBtn);
    btnRow->addWidget(delBtn);
    leftLayout->addLayout(btnRow);
    splitter->addWidget(leftPane);

    // Right: character profile editor
    auto* rightPane = new QWidget(this);
    auto* rightLayout = new QVBoxLayout(rightPane);
    rightLayout->setContentsMargins(8, 0, 0, 0);

    auto* topSplit = new QHBoxLayout();

    // Form column
    auto* formBox = new QGroupBox(QStringLiteral("Constant Character DNA"), this);
    auto* form = new QFormLayout(formBox);

    m_nameEdit = new QLineEdit(this);
    m_roleEdit = new QLineEdit(this);
    m_dnaEdit = new QPlainTextEdit(this);
    m_dnaEdit->setPlaceholderText(QStringLiteral("Fixed traits across every scene: hair color/cut, eye color, face, outfit, signature items..."));
    m_dnaEdit->setMaximumHeight(78);

    m_negDnaEdit = new QPlainTextEdit(this);
    m_negDnaEdit->setPlaceholderText(QStringLiteral("Traits to strictly avoid for this character..."));
    m_negDnaEdit->setMaximumHeight(48);

    m_styleNotesEdit = new QPlainTextEdit(this);
    m_styleNotesEdit->setPlaceholderText(QStringLiteral("Optional constant lighting / expression notes..."));
    m_styleNotesEdit->setMaximumHeight(44);

    auto* seedRow = new QHBoxLayout();
    m_seedSpin = new QSpinBox(this);
    m_seedSpin->setRange(0, 2147483640);
    auto* randSeedBtn = new QPushButton(QStringLiteral("🎲"), this);
    randSeedBtn->setFixedWidth(34);
    randSeedBtn->setToolTip(QStringLiteral("Generate random base seed"));
    m_lockSeedCheck = new QCheckBox(QStringLiteral("Lock Seed"), this);
    m_derivePanelSeedCheck = new QCheckBox(QStringLiteral("Vary Pose per Panel"), this);
    seedRow->addWidget(m_seedSpin, 1);
    seedRow->addWidget(randSeedBtn);
    seedRow->addWidget(m_lockSeedCheck);
    seedRow->addWidget(m_derivePanelSeedCheck);

    m_conditioningCombo = new QComboBox(this);
    m_conditioningCombo->addItem(QStringLiteral("Auto (IP-Adapter if installed, else Img2Img/Seed)"), static_cast<int>(ConditioningMethod::Auto));
    m_conditioningCombo->addItem(QStringLiteral("IP-Adapter Visual Lock + Seed + DNA"), static_cast<int>(ConditioningMethod::IpAdapter));
    m_conditioningCombo->addItem(QStringLiteral("Img2Img Reference Continuity + Seed + DNA"), static_cast<int>(ConditioningMethod::Img2ImgReference));
    m_conditioningCombo->addItem(QStringLiteral("Seed + Appearance DNA Prompt Only"), static_cast<int>(ConditioningMethod::SeedAndPromptOnly));

    auto* condRow = new QHBoxLayout();
    m_strengthSpin = new QDoubleSpinBox(this);
    m_strengthSpin->setRange(0.10, 0.95);
    m_strengthSpin->setSingleStep(0.05);
    m_strengthSpin->setValue(0.65);
    condRow->addWidget(m_conditioningCombo, 1);
    condRow->addWidget(new QLabel(QStringLiteral("Strength:"), this));
    condRow->addWidget(m_strengthSpin);

    auto* loraRow = new QHBoxLayout();
    m_loraEdit = new QLineEdit(this);
    m_loraEdit->setPlaceholderText(QStringLiteral("Optional LoRA filename under models/loras/"));
    m_loraWeightSpin = new QDoubleSpinBox(this);
    m_loraWeightSpin->setRange(0.0, 1.5);
    m_loraWeightSpin->setSingleStep(0.05);
    m_loraWeightSpin->setValue(0.75);
    loraRow->addWidget(m_loraEdit, 1);
    loraRow->addWidget(new QLabel(QStringLiteral("Weight:"), this));
    loraRow->addWidget(m_loraWeightSpin);

    form->addRow(QStringLiteral("Name:"), m_nameEdit);
    form->addRow(QStringLiteral("Role:"), m_roleEdit);
    form->addRow(QStringLiteral("Appearance DNA:"), m_dnaEdit);
    form->addRow(QStringLiteral("Negative DNA:"), m_negDnaEdit);
    form->addRow(QStringLiteral("Style Anchor:"), m_styleNotesEdit);
    form->addRow(QStringLiteral("Seed Lock:"), seedRow);
    form->addRow(QStringLiteral("Visual Lock:"), condRow);
    form->addRow(QStringLiteral("Character LoRA:"), loraRow);
    topSplit->addWidget(formBox, 3);

    // Reference portrait column
    auto* refBox = new QGroupBox(QStringLiteral("Reference Portrait"), this);
    auto* refLayout = new QVBoxLayout(refBox);
    m_refThumbLabel = new QLabel(QStringLiteral("No Reference Image"), this);
    m_refThumbLabel->setAlignment(Qt::AlignCenter);
    m_refThumbLabel->setMinimumSize(180, 210);
    m_refThumbLabel->setMaximumSize(220, 250);
    m_refThumbLabel->setStyleSheet(QStringLiteral("background:#f1f5f9; border:1px dashed #94a3b8; border-radius:8px; color:#64748b;"));

    m_refPathLabel = new QLabel(QStringLiteral("(None attached)"), this);
    m_refPathLabel->setWordWrap(true);
    m_refPathLabel->setStyleSheet(QStringLiteral("color:#475569; font-size:11px;"));

    m_genRefBtn = new QPushButton(QStringLiteral("Generate Reference Sheet"), this);
    m_genRefBtn->setObjectName(QStringLiteral("PrimaryBtn"));
    auto* uploadRefBtn = new QPushButton(QStringLiteral("Upload Reference PNG..."), this);
    auto* clearRefBtn = new QPushButton(QStringLiteral("Clear Reference"), this);

    refLayout->addWidget(m_refThumbLabel, 0, Qt::AlignHCenter);
    refLayout->addWidget(m_refPathLabel);
    refLayout->addWidget(m_genRefBtn);
    refLayout->addWidget(uploadRefBtn);
    refLayout->addWidget(clearRefBtn);
    refLayout->addStretch(1);
    topSplit->addWidget(refBox, 1);

    rightLayout->addLayout(topSplit, 1);

    auto* saveRow = new QHBoxLayout();
    saveRow->addStretch(1);
    auto* saveBtn = new QPushButton(QStringLiteral("Save Character Profile"), this);
    saveBtn->setObjectName(QStringLiteral("PrimaryBtn"));
    saveRow->addWidget(saveBtn);
    rightLayout->addLayout(saveRow);

    splitter->addWidget(rightPane);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 3);

    connect(m_list, &QListWidget::currentRowChanged, this, &CharacterVaultWidget::onCharacterSelected);
    connect(addBtn, &QPushButton::clicked, this, &CharacterVaultWidget::onNewCharacter);
    connect(dupBtn, &QPushButton::clicked, this, &CharacterVaultWidget::onDuplicateCharacter);
    connect(delBtn, &QPushButton::clicked, this, &CharacterVaultWidget::onDeleteCharacter);
    connect(saveBtn, &QPushButton::clicked, this, &CharacterVaultWidget::onSaveCurrent);
    connect(uploadRefBtn, &QPushButton::clicked, this, &CharacterVaultWidget::onUploadReferenceImage);
    connect(clearRefBtn, &QPushButton::clicked, this, &CharacterVaultWidget::onClearReferenceImage);
    connect(m_genRefBtn, &QPushButton::clicked, this, &CharacterVaultWidget::onGeneratePortraitClicked);
    connect(randSeedBtn, &QPushButton::clicked, this, &CharacterVaultWidget::onRandomizeSeed);
    connect(m_manager, &CharacterManager::charactersChanged, this, [this]() {
        refreshList(m_currentId);
    });

    refreshList();
}

void CharacterVaultWidget::refreshList(const QString& selectId) {
    m_updatingUi = true;
    m_list->clear();
    const auto& chars = m_manager->characters();
    int rowToSelect = 0;
    for (int i = 0; i < chars.size(); ++i) {
        const CharacterProfile& ch = chars[i];
        const QString badge = !ch.referenceImagePath.isEmpty() ? QStringLiteral(" [Ref]") : QStringLiteral(" [DNA]");
        auto* item = new QListWidgetItem(QStringLiteral("%1%2").arg(ch.name, badge), m_list);
        item->setData(Qt::UserRole, ch.id);
        if (!selectId.isEmpty() && ch.id == selectId) {
            rowToSelect = i;
        } else if (selectId.isEmpty() && ch.id == m_currentId) {
            rowToSelect = i;
        }
    }
    m_updatingUi = false;
    if (!chars.isEmpty()) {
        m_list->setCurrentRow(qBound(0, rowToSelect, chars.size() - 1));
    } else {
        m_currentId.clear();
        m_nameEdit->clear();
        m_roleEdit->clear();
        m_dnaEdit->clear();
        m_negDnaEdit->clear();
        m_styleNotesEdit->clear();
        m_loraEdit->clear();
        updateReferenceThumbnail(QString());
    }
}

void CharacterVaultWidget::onCharacterSelected(int row) {
    if (m_updatingUi || row < 0) return;
    QListWidgetItem* item = m_list->item(row);
    if (!item) return;
    const CharacterProfile ch = m_manager->findById(item->data(Qt::UserRole).toString());
    if (!ch.id.isEmpty()) {
        loadProfileIntoEditor(ch);
    }
}

void CharacterVaultWidget::loadProfileIntoEditor(const CharacterProfile& ch) {
    m_updatingUi = true;
    m_currentId = ch.id;
    m_nameEdit->setText(ch.name);
    m_roleEdit->setText(ch.role);
    m_dnaEdit->setPlainText(ch.appearanceDna);
    m_negDnaEdit->setPlainText(ch.negativeDna);
    m_styleNotesEdit->setPlainText(ch.preferredStyleNotes);
    m_seedSpin->setValue(static_cast<int>(qBound(qint64{0}, ch.lockedSeed, qint64{2147483640})));
    m_lockSeedCheck->setChecked(ch.lockSeed);
    m_derivePanelSeedCheck->setChecked(ch.derivePanelSeed);
    const int idx = m_conditioningCombo->findData(static_cast<int>(ch.conditioning));
    m_conditioningCombo->setCurrentIndex(idx >= 0 ? idx : 0);
    m_strengthSpin->setValue(ch.referenceStrength);
    m_loraEdit->setText(ch.loraName);
    m_loraWeightSpin->setValue(ch.loraWeight);
    updateReferenceThumbnail(ch.referenceImagePath);
    m_updatingUi = false;
}

CharacterProfile CharacterVaultWidget::collectProfileFromEditor() const {
    CharacterProfile existing = m_manager->findById(m_currentId);
    CharacterProfile ch = existing.id.isEmpty() ? CharacterProfile::createNew() : existing;
    ch.name = m_nameEdit->text().trimmed().isEmpty() ? QStringLiteral("Unnamed") : m_nameEdit->text().trimmed();
    ch.role = m_roleEdit->text().trimmed();
    ch.appearanceDna = m_dnaEdit->toPlainText().trimmed();
    ch.negativeDna = m_negDnaEdit->toPlainText().trimmed();
    ch.preferredStyleNotes = m_styleNotesEdit->toPlainText().trimmed();
    ch.lockedSeed = m_seedSpin->value();
    ch.lockSeed = m_lockSeedCheck->isChecked();
    ch.derivePanelSeed = m_derivePanelSeedCheck->isChecked();
    ch.conditioning = static_cast<ConditioningMethod>(m_conditioningCombo->currentData().toInt());
    ch.referenceStrength = m_strengthSpin->value();
    ch.loraName = m_loraEdit->text().trimmed();
    ch.loraWeight = m_loraWeightSpin->value();
    return ch;
}

void CharacterVaultWidget::updateReferenceThumbnail(const QString& path) {
    if (!path.isEmpty() && QFileInfo::exists(path)) {
        QPixmap pm(path);
        if (!pm.isNull()) {
            m_refThumbLabel->setPixmap(pm.scaled(190, 220, Qt::KeepAspectRatio, Qt::SmoothTransformation));
            m_refPathLabel->setText(QFileInfo(path).fileName());
            return;
        }
    }
    m_refThumbLabel->setPixmap(QPixmap());
    m_refThumbLabel->setText(QStringLiteral("No Reference Image"));
    m_refPathLabel->setText(QStringLiteral("(None attached)"));
}

void CharacterVaultWidget::onNewCharacter() {
    CharacterProfile ch = CharacterProfile::createNew(QStringLiteral("Character %1").arg(m_manager->characters().size() + 1));
    ch.lockedSeed = static_cast<qint64>(QRandomGenerator::global()->bounded(10000, 9999999));
    const QString id = m_manager->upsertCharacter(ch);
    refreshList(id);
}

void CharacterVaultWidget::onDuplicateCharacter() {
    CharacterProfile cur = collectProfileFromEditor();
    cur.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    cur.name += QStringLiteral(" (Copy)");
    const QString id = m_manager->upsertCharacter(cur);
    refreshList(id);
}

void CharacterVaultWidget::onDeleteCharacter() {
    if (m_currentId.isEmpty()) return;
    m_manager->removeCharacter(m_currentId);
    m_currentId.clear();
    refreshList();
    emit activeCharactersChanged();
}

void CharacterVaultWidget::onSaveCurrent() {
    const CharacterProfile ch = collectProfileFromEditor();
    const QString id = m_manager->upsertCharacter(ch);
    refreshList(id);
    emit activeCharactersChanged();
}

void CharacterVaultWidget::onUploadReferenceImage() {
    onSaveCurrent();
    const QString path = QFileDialog::getOpenFileName(
        this,
        QStringLiteral("Select Character Reference Image"),
        QString(),
        QStringLiteral("Images (*.png *.jpg *.jpeg *.webp)"));
    if (path.isEmpty()) return;
    m_manager->attachReferenceImage(m_currentId, path, -1);
    updateReferenceThumbnail(m_manager->findById(m_currentId).referenceImagePath);
}

void CharacterVaultWidget::onClearReferenceImage() {
    CharacterProfile ch = collectProfileFromEditor();
    ch.referenceImagePath.clear();
    m_manager->upsertCharacter(ch);
    updateReferenceThumbnail(QString());
}

void CharacterVaultWidget::onGeneratePortraitClicked() {
    const CharacterProfile ch = collectProfileFromEditor();
    m_manager->upsertCharacter(ch);
    emit requestGenerateReferencePortrait(ch);
}

void CharacterVaultWidget::onRandomizeSeed() {
    m_seedSpin->setValue(static_cast<int>(QRandomGenerator::global()->bounded(10000, 99999999)));
}

} // namespace Imagine
