#pragma once

#include "core/CharacterManager.h"
#include "core/Types.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QWidget>

namespace Imagine {

/**
 * Character Vault widget for creating and maintaining consistent characters
 * with Appearance DNA, locked seeds, reference portraits, and conditioning controls.
 */
class CharacterVaultWidget : public QWidget {
    Q_OBJECT
public:
    explicit CharacterVaultWidget(CharacterManager* manager, QWidget* parent = nullptr);

    void refreshList(const QString& selectId = QString());

signals:
    void requestGenerateReferencePortrait(const Imagine::CharacterProfile& profile);
    void activeCharactersChanged();

private slots:
    void onCharacterSelected(int row);
    void onNewCharacter();
    void onDuplicateCharacter();
    void onDeleteCharacter();
    void onSaveCurrent();
    void onUploadReferenceImage();
    void onClearReferenceImage();
    void onGeneratePortraitClicked();
    void onRandomizeSeed();

private:
    void loadProfileIntoEditor(const CharacterProfile& profile);
    CharacterProfile collectProfileFromEditor() const;
    void updateReferenceThumbnail(const QString& path);

    CharacterManager* m_manager;
    QString m_currentId;
    bool m_updatingUi = false;

    QListWidget* m_list = nullptr;
    QLineEdit* m_nameEdit = nullptr;
    QLineEdit* m_roleEdit = nullptr;
    QPlainTextEdit* m_dnaEdit = nullptr;
    QPlainTextEdit* m_negDnaEdit = nullptr;
    QPlainTextEdit* m_styleNotesEdit = nullptr;
    QSpinBox* m_seedSpin = nullptr;
    QCheckBox* m_lockSeedCheck = nullptr;
    QCheckBox* m_derivePanelSeedCheck = nullptr;
    QComboBox* m_conditioningCombo = nullptr;
    QDoubleSpinBox* m_strengthSpin = nullptr;
    QLineEdit* m_loraEdit = nullptr;
    QDoubleSpinBox* m_loraWeightSpin = nullptr;
    QLabel* m_refThumbLabel = nullptr;
    QLabel* m_refPathLabel = nullptr;
    QPushButton* m_genRefBtn = nullptr;
};

} // namespace Imagine
