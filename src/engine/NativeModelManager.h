#pragma once

#include <QObject>
#include <QMutex>
#include <QReadWriteLock>
#include <QString>
#include <QVector>
#include <QPair>
#include <QRegularExpression>

#include <atomic>
#include <functional>
#include <cstdint>
#include <vector>

struct llama_model;
struct llama_context;

struct NativeSamplerSettings
{
    float temperature = 0.30f;
    int topK = 40;
    float topP = 0.90f;
    float minP = 0.05f;
    float repeatPenalty = 1.10f;
    int repeatLastN = 64;
    float frequencyPenalty = 0.0f;
    float presencePenalty = 0.0f;
    int maxTokens = 1024;
    uint32_t seed = 0xFFFFFFFFu;
};

struct NativeGenerationStats
{
    int promptTokens = 0;
    int cachedPrefixTokens = 0;
    int prefillTokens = 0;
    qint64 prefillMs = 0;
    qint64 ttftMs = 0;
    int generatedTokens = 0;
    double tokensPerSecond = 0.0;
    int contextSize = 0;
    int gpuLayers = 0;
};

class NativeModelManager final : public QObject
{
public:
    explicit NativeModelManager(QObject *parent = nullptr);
    ~NativeModelManager() override;

    NativeModelManager(const NativeModelManager &) = delete;
    NativeModelManager &operator=(const NativeModelManager &) = delete;

    bool loadModel(const QString &modelPath,
                   int threads,
                   int contextSize,
                   int gpuLayers,
                   QString *error = nullptr);

    void setFlashAttention(bool enabled);
    bool unloadModel(QString *error = nullptr);
    bool isModelLoaded() const;
    bool isBusy() const;
    QString loadedModelPath() const;
    quint64 loadedModelSizeBytes() const;
    int loadedGpuLayers() const;

    bool formatChatPrompt(const QVector<QPair<QString, QString>> &messages,
                          QString *prompt,
                          QString *error = nullptr) const;

    bool generate(const QString &prompt,
                  int threads,
                  int contextSize,
                  const NativeSamplerSettings &samplerSettings,
                  const std::atomic_bool &stopRequested,
                  const std::function<void(const QString &)> &onToken,
                  const std::function<void()> &onPrefillComplete,
                  int *generatedTokens,
                  double *tokensPerSecond,
                  NativeGenerationStats *stats = nullptr,
                  QString *error = nullptr);

private:
    bool ensureContextLocked(int threads, int contextSize, int minimumTokens, QString *error);
    void releaseContextLocked();
    void releaseModelLocked();

    mutable QMutex m_mutex;
    mutable QReadWriteLock m_stateLock;
    std::atomic_bool m_modelLoadedSnapshot{false};
    std::atomic_bool m_modelOperationPending{false};
    std::atomic_bool m_generationActive{false};
    QString m_modelPathSnapshot;
    quint64 m_modelSizeSnapshot = 0;
    llama_model *m_model = nullptr;
    llama_context *m_context = nullptr;
    QString m_modelPath;

    int m_threads = 0;
    int m_contextSize = 0;
    int m_requestedContextSize = 0;
    int m_gpuLayers = 0;
    std::vector<int32_t> m_cachedTokens;
    bool m_flashAttnSetting = false;
    bool m_contextFlashAttn = false;
    bool m_backendInitialized = false;
};

// ============================================================
// Хелперы для дефолтных настроек по размеру модели
// ============================================================

inline double modelSizeFromName(const QString &modelPathOrName)
{
    static const QRegularExpression reB(QStringLiteral("(\\d+(?:[.,]\\d+)?)\\s*[bB](?![a-zA-Z0-9])"));
    static const QRegularExpression reM(QStringLiteral("(\\d+(?:[.,]\\d+)?)\\s*[mM](?![a-zA-Z0-9])"));
    const QString s = modelPathOrName;

    auto mB = reB.match(s);
    if (mB.hasMatch())
    {
        QString num = mB.captured(1);
        num.replace(',', '.');
        return num.toDouble();
    }
    auto mM = reM.match(s);
    if (mM.hasMatch())
    {
        QString num = mM.captured(1);
        num.replace(',', '.');
        return num.toDouble() / 1000.0;
    }
    return 0.0;
}

inline NativeSamplerSettings defaultSamplerForSize(double sizeB)
{
    NativeSamplerSettings s;
    if (sizeB > 0.0 && sizeB < 3.0)
    {
        // <3B (500M, 1B, 2B): короткие стабильные ответы
        s.temperature = 0.70f;
        s.topK = 40;
        s.topP = 0.90f;
        s.minP = 0.05f;
        s.repeatPenalty = 1.12f;
        s.repeatLastN = 64;
        s.frequencyPenalty = 0.0f;
        s.presencePenalty = 0.0f;
        s.maxTokens = 512;
    }
    else if (sizeB > 0.0 && sizeB < 7.0)
    {
        // 3B–7B: баланс
        s.temperature = 0.70f;
        s.topK = 40;
        s.topP = 0.90f;
        s.minP = 0.05f;
        s.repeatPenalty = 1.10f;
        s.repeatLastN = 64;
        s.frequencyPenalty = 0.0f;
        s.presencePenalty = 0.0f;
        s.maxTokens = 1024;
    }
    else
    {
        // 7B+ (или не распарсилось): длинные качественные ответы
        s.temperature = 0.65f;
        s.topK = 50;
        s.topP = 0.92f;
        s.minP = 0.05f;
        s.repeatPenalty = 1.10f;
        s.repeatLastN = 64;
        s.frequencyPenalty = 0.0f;
        s.presencePenalty = 0.0f;
        s.maxTokens = 2048;
    }
    return s;
}
