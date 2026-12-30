#pragma once

#include <QThread>
#include <QString>
#include <QJsonObject>
#include <atomic>
#include "engine/NativeModelManager.h"

class NativeInferenceWorker final : public QThread
{
    Q_OBJECT
public:
    NativeInferenceWorker(NativeModelManager *manager,
                          QString prompt,
                          int threads,
                          int context,
                          const NativeSamplerSettings &samplerSettings,
                          QObject *parent = nullptr);

    void requestStop();

signals:
    void tokenReady(const QString &piece);
    void completed(const QString &error, int generatedTokens, double tokensPerSecond);
    void statsReady(const QJsonObject &stats);

protected:
    void run() override;

private:
    NativeModelManager *m_manager = nullptr;
    QString m_prompt;
    int m_threads = 6;
    int m_context = 4096;
    NativeSamplerSettings m_samplerSettings;
    std::atomic_bool m_stop{false};
};
