#pragma once
#include <QDialog>
#include <QString>

class QDoubleSpinBox;
class QSpinBox;
class QComboBox;
class QCheckBox;
class QTextEdit;
class QSlider;
class QLabel;

class SettingsDialog final : public QDialog
{
    Q_OBJECT

public:
    explicit SettingsDialog(QWidget *parent = nullptr);

    // Вызывается MainWindow до exec() — чтобы диалог знал, для какой модели
    // сохранять/читать sampler-профиль.
    void setCurrentModel(const QString &modelPath);

private:
    void loadFromSettings();
    void resetToDefaults();
    void saveToSettings();

    QDoubleSpinBox *m_temperature = nullptr;
    QSpinBox *m_topK = nullptr;
    QDoubleSpinBox *m_topP = nullptr;
    QDoubleSpinBox *m_minP = nullptr;
    QDoubleSpinBox *m_repeatPenalty = nullptr;
    QSpinBox *m_repeatLastN = nullptr;
    QSpinBox *m_maxTokens = nullptr;
    QSpinBox *m_seed = nullptr;

    QSlider *m_fontSizeSlider = nullptr;
    QLabel *m_fontSizeVal = nullptr;

    QSpinBox *m_threads = nullptr;
    QComboBox *m_context = nullptr;
    QSpinBox *m_gpuLayers = nullptr;
    QCheckBox *m_flashAttn = nullptr;
    QCheckBox *m_autoUnload = nullptr;

    QCheckBox *m_qwen3Thinking = nullptr;
    QTextEdit *m_persona = nullptr;
    QTextEdit *m_customRules = nullptr;

    QString m_modelPath;
};
