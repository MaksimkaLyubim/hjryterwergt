#include "engine/NativeInferenceWorker.h"
#include "engine/NativeModelManager.h"

#include <utility>

NativeInferenceWorker::NativeInferenceWorker(NativeModelManager *manager,
                                             QString prompt,
                                             int threads,
                                             int context,
                                             const NativeSamplerSettings &samplerSettings,
                                             QObject *parent)
    : QThread(parent),
      m_manager(manager),
      m_prompt(std::move(prompt)),
      m_threads(threads),
      m_context(context),
      m_samplerSettings(samplerSettings)
{
}

void NativeInferenceWorker::requestStop()
{
    m_stop.store(true);
}

void NativeInferenceWorker::run()
{
    int generated = 0;
    double speed = 0.0;
    QString error;
    NativeGenerationStats stats;

    if (!m_manager)
    {
        error = QStringLiteral("Движок недоступен.");
    }
    else
    {
        m_manager->generate(
            m_prompt,
            m_threads,
            m_context,
            m_samplerSettings,
            m_stop,
            [this](const QString &piece)
            { emit tokenReady(piece); },
            []() {},
            &generated,
            &speed,
            &stats,
            &error);
    }

    QJsonObject statsObj;
    statsObj[QStringLiteral("promptTokens")] = stats.promptTokens;
    statsObj[QStringLiteral("cachedPrefixTokens")] = stats.cachedPrefixTokens;
    statsObj[QStringLiteral("prefillTokens")] = stats.prefillTokens;
    statsObj[QStringLiteral("prefillMs")] = static_cast<qint64>(stats.prefillMs);
    statsObj[QStringLiteral("ttftMs")] = static_cast<qint64>(stats.ttftMs);
    statsObj[QStringLiteral("generatedTokens")] = stats.generatedTokens;
    statsObj[QStringLiteral("tokensPerSecond")] = stats.tokensPerSecond;
    statsObj[QStringLiteral("contextSize")] = stats.contextSize;
    statsObj[QStringLiteral("gpuLayers")] = stats.gpuLayers;

    emit statsReady(statsObj);
    emit completed(error, generated, speed);
}
