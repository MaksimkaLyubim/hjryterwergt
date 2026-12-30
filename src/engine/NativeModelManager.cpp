#include "engine/NativeModelManager.h"

#include "llama.h"

#include <QByteArray>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QReadLocker>
#include <QWriteLocker>
#include <QStringDecoder>
#include <QSettings>
#include <QtGlobal>

#include <algorithm>
#include <limits>
#include <vector>

#ifndef SKVIZY_DEFAULT_GPU_LAYERS
#define SKVIZY_DEFAULT_GPU_LAYERS 6
#endif

#ifndef SKVIZY_DEFAULT_CPU_THREADS
#define SKVIZY_DEFAULT_CPU_THREADS 6
#endif

namespace
{
    struct AtomicFlagReset
    {
        std::atomic_bool &flag;
        ~AtomicFlagReset() { flag.store(false); }
    };
}

NativeModelManager::NativeModelManager(QObject *parent)
    : QObject(parent)
{
    QSettings appSettings(QStringLiteral("SkvizyGPT"), QStringLiteral("SkvizyGPT"));
    m_flashAttnSetting = appSettings.value(QStringLiteral("native/flashAttn"), false).toBool();
}

NativeModelManager::~NativeModelManager()
{
    QMutexLocker lock(&m_mutex);
    releaseModelLocked();
    if (m_backendInitialized)
    {
        llama_backend_free();
        m_backendInitialized = false;
    }
}

void NativeModelManager::releaseContextLocked()
{
    if (m_context)
    {
        llama_free(m_context);
        m_context = nullptr;
    }
    m_contextSize = 0;
    m_requestedContextSize = 0;
    m_threads = 0;
    m_cachedTokens.clear();
}

void NativeModelManager::releaseModelLocked()
{
    releaseContextLocked();
    if (m_model)
    {
        llama_model_free(m_model);
        m_model = nullptr;
    }
    m_modelPath.clear();
    m_gpuLayers = 0;
    {
        QWriteLocker stateLock(&m_stateLock);
        m_modelPathSnapshot.clear();
        m_modelSizeSnapshot = 0;
        m_modelLoadedSnapshot.store(false);
    }
}

bool NativeModelManager::ensureContextLocked(int threads,
                                             int contextSize,
                                             int minimumTokens,
                                             QString *error)
{
    if (!m_model)
    {
        if (error) *error = QStringLiteral("GGUF-модель не загружена.");
        return false;
    }

    const int safeThreads = qMax(1, threads > 0 ? threads : SKVIZY_DEFAULT_CPU_THREADS);
    const int requestedContext = qMax(512, contextSize);
    const int requiredContext = qMax(requestedContext, minimumTokens + 64);

    QSettings appSettings(QStringLiteral("SkvizyGPT"), QStringLiteral("SkvizyGPT"));
    const bool faPref = appSettings.value(QStringLiteral("native/flashAttn"), false).toBool();
    m_flashAttnSetting = faPref;

    if (m_context && m_threads == safeThreads &&
        m_requestedContextSize == requestedContext &&
        m_contextSize >= requiredContext &&
        m_contextFlashAttn == faPref)
        return true;

    releaseContextLocked();

    auto tryInit = [&](uint32_t batchSize, bool flashAttn) -> llama_context *
    {
        llama_context_params params = llama_context_default_params();
        params.n_ctx = static_cast<uint32_t>(requiredContext);
        params.n_batch = batchSize;
        params.n_ubatch = qMin(batchSize, static_cast<uint32_t>(512));
        params.n_threads = safeThreads;
        params.n_threads_batch = safeThreads;
        params.flash_attn_type = flashAttn
            ? LLAMA_FLASH_ATTN_TYPE_ENABLED
            : LLAMA_FLASH_ATTN_TYPE_DISABLED;
        return llama_init_from_model(m_model, params);
    };

    // Track the Flash Attention setting the context was actually created with.
    bool usedFlashAttn = false;
    const uint32_t desiredBatch = static_cast<uint32_t>(qMin(requiredContext, 2048));

    m_context = tryInit(desiredBatch, faPref);
    if (m_context) usedFlashAttn = faPref;

    if (!m_context && desiredBatch > 512)
    {
        m_context = tryInit(1024, faPref);
        if (m_context) usedFlashAttn = faPref;
    }
    if (!m_context && desiredBatch > 512)
    {
        m_context = tryInit(512, faPref);
        if (m_context) usedFlashAttn = faPref;
    }
    if (!m_context && faPref)
    {
        m_context = tryInit(512, false);
        if (m_context) usedFlashAttn = false;
    }

    if (!m_context)
    {
        m_modelLoadedSnapshot.store(false);
        if (error)
        {
            *error = QStringLiteral("Не удалось создать контекст модели ни с размером пакета 2048/1024/512. "
                                    "Попробуйте уменьшить размер контекста или GPU layers.");
        }
        return false;
    }

    m_contextFlashAttn = usedFlashAttn;

    const int actualContext = static_cast<int>(llama_n_ctx(m_context));
    m_threads = safeThreads;
    m_contextSize = actualContext > 0 ? actualContext : requiredContext;
    m_requestedContextSize = requestedContext;

    if (error && actualContext > 0 && actualContext < requiredContext)
        error->clear();
    return true;
}

bool NativeModelManager::loadModel(const QString &modelPath,
                                   int threads,
                                   int contextSize,
                                   int gpuLayers,
                                   QString *error)
{
    m_modelOperationPending.store(true);
    AtomicFlagReset operationReset{m_modelOperationPending};
    QMutexLocker lock(&m_mutex);

    const QString absolutePath = QFileInfo(modelPath).absoluteFilePath();
    if (absolutePath.isEmpty() || !QFileInfo::exists(absolutePath))
    {
        if (error)
            *error = "Файл GGUF не найден: " + absolutePath;
        return false;
    }

    if (!m_backendInitialized)
    {
        llama_backend_init();
        m_backendInitialized = true;
    }

    if (m_model && m_modelPath == absolutePath && m_gpuLayers == gpuLayers)
    {
        const bool ok = ensureContextLocked(threads, contextSize, 0, error);
        if (ok)
        {
            QWriteLocker stateLock(&m_stateLock);
            m_modelPathSnapshot = m_modelPath;
            m_modelSizeSnapshot = static_cast<quint64>(llama_model_size(m_model));
            m_modelLoadedSnapshot.store(true);
        }
        return ok;
    }

    releaseModelLocked();

    llama_model_params modelParams = llama_model_default_params();
    modelParams.n_gpu_layers = gpuLayers;

    const QByteArray pathBytes = absolutePath.toUtf8();
    m_model = llama_model_load_from_file(pathBytes.constData(), modelParams);
    if (!m_model)
    {
        if (error)
        {
            *error = "Не удалось загрузить GGUF-модель. Проверьте файл, свободную RAM/VRAM "
                     "и доступность Vulkan backend.";
        }
        return false;
    }

    m_modelPath = absolutePath;
    m_gpuLayers = gpuLayers;

    if (!ensureContextLocked(threads, contextSize, 0, error))
    {
        releaseModelLocked();
        return false;
    }

    {
        QWriteLocker stateLock(&m_stateLock);
        m_modelPathSnapshot = m_modelPath;
        m_modelSizeSnapshot = static_cast<quint64>(llama_model_size(m_model));
        m_modelLoadedSnapshot.store(true);
    }
    return true;
}

void NativeModelManager::setFlashAttention(bool enabled)
{
    if (m_flashAttnSetting == enabled)
        return;

    QMutexLocker lock(&m_mutex);
    m_flashAttnSetting = enabled;
    releaseContextLocked();
}

bool NativeModelManager::unloadModel(QString *error)
{
    Q_UNUSED(error);
    m_modelOperationPending.store(true);
    AtomicFlagReset operationReset{m_modelOperationPending};
    QMutexLocker lock(&m_mutex);
    releaseModelLocked();
    return true;
}

bool NativeModelManager::isModelLoaded() const
{
    return m_modelLoadedSnapshot.load();
}

bool NativeModelManager::isBusy() const
{
    return m_modelOperationPending.load() || m_generationActive.load();
}

QString NativeModelManager::loadedModelPath() const
{
    QReadLocker stateLock(&m_stateLock);
    return m_modelPathSnapshot;
}

quint64 NativeModelManager::loadedModelSizeBytes() const
{
    QReadLocker stateLock(&m_stateLock);
    return m_modelSizeSnapshot;
}

int NativeModelManager::loadedGpuLayers() const
{
    QMutexLocker lock(&m_mutex);
    return m_gpuLayers;
}

bool NativeModelManager::formatChatPrompt(const QVector<QPair<QString, QString>> &messages,
                                          QString *prompt,
                                          QString *error) const
{
    if (!prompt)
    {
        if (error)
            *error = "Не задан выходной буфер для prompt.";
        return false;
    }

    if (isBusy() || !m_mutex.tryLock())
    {
        if (error)
            *error = "Модель сейчас занята загрузкой, выгрузкой или генерацией. Повторите отправку немного позже.";
        return false;
    }
    struct MutexUnlocker
    {
        QMutex *mutex;
        ~MutexUnlocker() { mutex->unlock(); }
    } unlocker{&m_mutex};

    if (!m_model)
    {
        if (error)
            *error = "Сначала загрузите GGUF-модель.";
        return false;
    }

    if (messages.isEmpty())
    {
        if (error)
            *error = "История диалога пуста.";
        return false;
    }

    QVector<QByteArray> roles;
    QVector<QByteArray> contents;
    roles.reserve(messages.size());
    contents.reserve(messages.size());

    std::vector<llama_chat_message> chat;
    chat.reserve(static_cast<size_t>(messages.size()));

    size_t totalBytes = 0;
    for (const auto &message : messages)
    {
        roles.push_back(message.first.toUtf8());
        contents.push_back(message.second.toUtf8());
        totalBytes += static_cast<size_t>(roles.back().size() + contents.back().size());
    }

    for (int i = 0; i < messages.size(); ++i)
    {
        llama_chat_message item{};
        item.role = roles[i].constData();
        item.content = contents[i].constData();
        chat.push_back(item);
    }

    const char *templateText = llama_model_chat_template(m_model, nullptr);

    // FIX: llama_chat_apply_template возвращает -required_length при переполнении.
    // Пробуем увеличить буфер и повторить, а не падать сразу.
    size_t capacity = qMax<size_t>(4096, totalBytes * 4 + 1024);
    QByteArray output;

    int32_t result = 0;
    for (int attempt = 0; attempt < 3; ++attempt)
    {
        if (capacity > static_cast<size_t>(std::numeric_limits<int32_t>::max() / 2))
        {
            if (error)
                *error = "Слишком большой prompt для chat-template API.";
            return false;
        }
        output.resize(static_cast<int>(capacity));
        result = llama_chat_apply_template(
            templateText,
            chat.data(),
            chat.size(),
            true,
            output.data(),
            output.size());

        if (result >= 0 && result < output.size())
            break;

        if (result < 0)
        {
            // -required_length
            const int64_t required = -static_cast<int64_t>(result);
            if (required <= static_cast<int64_t>(capacity))
            {
                if (error)
                    *error = "Не удалось применить шаблон диалога этой GGUF-модели. "
                             "Возможно, шаблон отсутствует или не поддерживается версией b13722.";
                return false;
            }
            capacity = static_cast<size_t>(required) + 1;
            continue;
        }
        // result >= output.size() — но по контракту должно быть < 0, страховка:
        capacity = static_cast<size_t>(result) + 1;
    }

    if (result < 0 || result >= output.size())
    {
        if (error)
            *error = "Не удалось сформировать prompt по chat template модели.";
        return false;
    }

    output.resize(result);
    *prompt = QString::fromUtf8(output);
    return true;
}

bool NativeModelManager::generate(const QString &prompt,
                                  int threads,
                                  int contextSize,
                                  const NativeSamplerSettings &samplerSettings,
                                  const std::atomic_bool &stopRequested,
                                  const std::function<void(const QString &)> &onToken,
                                  const std::function<void()> &onPrefillComplete,
                                  int *generatedTokens,
                                  double *tokensPerSecond,
                                  NativeGenerationStats *stats,
                                  QString *error)
{
    if (generatedTokens)
        *generatedTokens = 0;
    if (tokensPerSecond)
        *tokensPerSecond = 0.0;
    if (stats)
        *stats = NativeGenerationStats();
    if (error)
        error->clear();

    QMutexLocker lock(&m_mutex);
    m_generationActive.store(true);
    AtomicFlagReset generationReset{m_generationActive};

    if (!m_model)
    {
        if (error)
            *error = "Модель не загружена в память. Выберите модель или загрузите её.";
        return false;
    }
    if (stopRequested.load())
    {
        if (error)
            *error = "Остановлено";
        return false;
    }

    const llama_vocab *vocab = llama_model_get_vocab(m_model);
    const QByteArray promptBytes = prompt.toUtf8();
    if (promptBytes.isEmpty())
    {
        if (error)
            *error = "Prompt пуст.";
        return false;
    }

    if (promptBytes.size() > std::numeric_limits<int32_t>::max())
    {
        if (error)
            *error = "Prompt превышает максимальный размер, поддерживаемый tokenizer API.";
        return false;
    }

    const int32_t tokenCountResult = llama_tokenize(
        vocab, promptBytes.constData(), static_cast<int32_t>(promptBytes.size()), nullptr, 0, true, true);
    if (tokenCountResult >= 0 || tokenCountResult == std::numeric_limits<int32_t>::min())
    {
        if (error)
            *error = "Не удалось определить размер токенизированного prompt.";
        return false;
    }
    const int32_t tokenCount = -tokenCountResult;

    std::vector<llama_token> tokens(static_cast<size_t>(tokenCount));
    const int32_t tokenized = llama_tokenize(
        vocab, promptBytes.constData(), static_cast<int32_t>(promptBytes.size()), tokens.data(), tokenCount, true, true);
    if (tokenized < 0)
    {
        if (error)
            *error = "Ошибка токенизации prompt.";
        return false;
    }
    tokens.resize(static_cast<size_t>(tokenized));

    if (!ensureContextLocked(threads, contextSize, tokenized, error))
        return false;
    m_modelLoadedSnapshot.store(true);

    llama_memory_t memory = llama_get_memory(m_context);
    if (!memory)
    {
        if (error)
            *error = "Не удалось получить память KV для контекста.";
        return false;
    }

    size_t commonPrefix = 0;
    const size_t maxPrefix = std::min(m_cachedTokens.size(), tokens.size());
    while (commonPrefix < maxPrefix &&
           m_cachedTokens[commonPrefix] == static_cast<int32_t>(tokens[commonPrefix]))
        ++commonPrefix;
    if (!tokens.empty() && commonPrefix >= tokens.size())
        --commonPrefix;

    if (commonPrefix == 0)
    {
        llama_memory_clear(memory, true);
        m_cachedTokens.clear();
    }
    else
    {
        const bool removed = llama_memory_seq_rm(memory, 0,
                                                 static_cast<llama_pos>(commonPrefix), -1);
        if (!removed)
        {
            llama_memory_clear(memory, true);
            m_cachedTokens.clear();
            commonPrefix = 0;
        }
        else
        {
            m_cachedTokens.resize(commonPrefix);
        }
    }

    const int batchCapacityForPrompt = qMin(m_contextSize, 2048);
    llama_batch batch = llama_batch_init(batchCapacityForPrompt, 0, 1);
    if (!batch.token || !batch.pos || !batch.n_seq_id || !batch.seq_id || !batch.logits)
    {
        llama_batch_free(batch);
        if (error)
            *error = "Не удалось выделить batch для обработки prompt.";
        return false;
    }

    llama_sampler *sampler = nullptr;
    auto cleanup = [&]()
    {
        if (sampler)
        {
            llama_sampler_free(sampler);
            sampler = nullptr;
        }
        llama_batch_free(batch);
    };

    int generated = 0;
    double speed = 0.0;
    QString localError;
    QElapsedTimer prefillTimer;
    prefillTimer.start();
    QElapsedTimer firstTokenTimer;
    firstTokenTimer.start();
    bool firstTokenSeen = false;

    do
    {
        const int batchCapacity = qMin(m_contextSize, 2048);
        int offset = static_cast<int>(commonPrefix);
        while (offset < tokenized)
        {
            if (stopRequested.load())
            {
                localError = "Остановлено";
                break;
            }

            const int count = qMin(batchCapacity, tokenized - offset);
            for (int i = 0; i < count; ++i)
            {
                const int sourceIndex = offset + i;
                batch.token[i] = tokens[static_cast<size_t>(sourceIndex)];
                batch.pos[i] = sourceIndex;
                batch.n_seq_id[i] = 1;
                batch.seq_id[i][0] = 0;
                batch.logits[i] = (sourceIndex == tokenized - 1);
            }
            batch.n_tokens = count;
            const int decodeResult = llama_decode(m_context, batch);
            if (decodeResult != 0)
            {
                localError = "Ошибка обработки входного контекста (llama_decode: " + QString::number(decodeResult) + ").";
                break;
            }
            offset += count;
        }
        if (!localError.isEmpty())
        {
            m_cachedTokens.clear();
            llama_memory_clear(memory, true);
            break;
        }
        m_cachedTokens.clear();
        m_cachedTokens.reserve(tokens.size() + 256);
        for (const llama_token token : tokens)
            m_cachedTokens.push_back(static_cast<int32_t>(token));

        const qint64 prefillMs = prefillTimer.elapsed();
        if (stats)
        {
            stats->promptTokens = tokenized;
            stats->cachedPrefixTokens = static_cast<int>(commonPrefix);
            stats->prefillTokens = tokenized - static_cast<int>(commonPrefix);
            stats->prefillMs = prefillMs;
            stats->contextSize = m_contextSize;
            stats->gpuLayers = m_gpuLayers;
        }
        if (qEnvironmentVariableIsSet("SKVIZY_DEBUG_PREFILL") || qEnvironmentVariableIsSet("SKVIZY_DEBUG"))
        {
            qDebug() << "Prefill promptTokens=" << tokenized
                     << "cached=" << static_cast<int>(commonPrefix)
                     << "prefillTokens=" << (tokenized - static_cast<int>(commonPrefix))
                     << "prefillMs=" << prefillMs;
        }
        if (onPrefillComplete)
            onPrefillComplete();

        auto samplerParams = llama_sampler_chain_default_params();
        sampler = llama_sampler_chain_init(samplerParams);
        if (!sampler)
        {
            localError = "Не удалось создать sampler.";
            break;
        }

        const int topK = qBound(0, samplerSettings.topK, 1000);
        const float topP = std::clamp(samplerSettings.topP, 0.01f, 1.0f);
        const float minP = std::clamp(samplerSettings.minP, 0.0f, 1.0f);
        const float requestedTemperature = std::clamp(samplerSettings.temperature, 0.0f, 2.0f);
        const int repeatLastN = qBound(0, samplerSettings.repeatLastN, 4096);
        const float repeatPenalty = std::clamp(samplerSettings.repeatPenalty, 0.5f, 2.0f);
        const float frequencyPenalty = std::clamp(samplerSettings.frequencyPenalty, -2.0f, 2.0f);
        const float presencePenalty = std::clamp(samplerSettings.presencePenalty, -2.0f, 2.0f);

        // FIX: penalties должны идти ДО top_k/top_p/min_p — это порядок llama.cpp по умолчанию.
        // Иначе top_k отсекает токены до штрафа, и repeat penalty почти не работает при малом top_k.
        if (repeatLastN > 0 && (repeatPenalty != 1.0f || frequencyPenalty != 0.0f || presencePenalty != 0.0f))
        {
            llama_sampler_chain_add(sampler, llama_sampler_init_penalties(
                                                 llama_vocab_n_tokens(vocab), repeatLastN, repeatPenalty, frequencyPenalty, presencePenalty));
        }
        if (topK > 0)
            llama_sampler_chain_add(sampler, llama_sampler_init_top_k(topK));
        if (topP < 0.9999f)
            llama_sampler_chain_add(sampler, llama_sampler_init_top_p(topP, 1));
        if (minP > 0.0f)
            llama_sampler_chain_add(sampler, llama_sampler_init_min_p(minP, 1));
        if (requestedTemperature <= 0.0001f)
        {
            llama_sampler_chain_add(sampler, llama_sampler_init_greedy());
        }
        else
        {
            llama_sampler_chain_add(sampler, llama_sampler_init_temp(requestedTemperature));
            const uint32_t seed = samplerSettings.seed == 0xFFFFFFFFu ? LLAMA_DEFAULT_SEED : samplerSettings.seed;
            llama_sampler_chain_add(sampler, llama_sampler_init_dist(seed));
        }
        for (const llama_token token : tokens)
            llama_sampler_accept(sampler, token);

        QElapsedTimer timer;
        timer.start();
        QStringDecoder decoder(QStringDecoder::Utf8);
        const int maxNewTokens = qMax(1, qMin(qBound(1, samplerSettings.maxTokens, 8192), m_contextSize - tokenized));

        for (int position = tokenized; position < tokenized + maxNewTokens; ++position)
        {
            if (stopRequested.load())
            {
                localError = "Остановлено";
                break;
            }

            const llama_token token = llama_sampler_sample(sampler, m_context, -1);
            if (llama_vocab_is_eog(vocab, token))
                break;

            if (!firstTokenSeen)
            {
                firstTokenSeen = true;
                const qint64 ttftMs = firstTokenTimer.elapsed();
                if (stats)
                    stats->ttftMs = ttftMs;
                if (qEnvironmentVariableIsSet("SKVIZY_DEBUG_PREFILL") || qEnvironmentVariableIsSet("SKVIZY_DEBUG"))
                    qDebug() << "Prefill time-to-first-token ms=" << ttftMs;
            }

            char piece[1024];
            int pieceSize = llama_token_to_piece(vocab, token, piece, sizeof(piece), 0, true);
            QByteArray pieceBytes;
            if (pieceSize > 0)
            {
                pieceBytes = QByteArray(piece, pieceSize);
            }
            else if (pieceSize < 0)
            {
                // FIX: буфер мал, выделяем по факту
                pieceBytes.resize(-pieceSize);
                pieceSize = llama_token_to_piece(vocab, token,
                                                 pieceBytes.data(), pieceBytes.size(), 0, true);
                if (pieceSize > 0)
                    pieceBytes.resize(pieceSize);
                else
                    pieceBytes.clear();
            }
            if (!pieceBytes.isEmpty() && onToken)
            {
                const QString decoded = decoder(pieceBytes);
                if (!decoded.isEmpty())
                    onToken(decoded);
            }

            ++generated;
            batch.token[0] = token;
            batch.pos[0] = position;
            batch.n_seq_id[0] = 1;
            batch.seq_id[0][0] = 0;
            batch.logits[0] = true;
            batch.n_tokens = 1;

            const int decodeResult = llama_decode(m_context, batch);
            if (decodeResult != 0)
            {
                localError = "Ошибка генерации токена (llama_decode: " + QString::number(decodeResult) + ").";
                m_cachedTokens.clear();
                llama_memory_clear(memory, true);
                break;
            }
            m_cachedTokens.push_back(static_cast<int32_t>(token));
        }

        const double seconds = timer.elapsed() / 1000.0;
        if (seconds > 0.001)
            speed = generated / seconds;

        if (stats)
        {
            stats->generatedTokens = generated;
            stats->tokensPerSecond = speed;
        }

        if (qEnvironmentVariableIsSet("SKVIZY_DEBUG_PREFILL") || qEnvironmentVariableIsSet("SKVIZY_DEBUG"))
        {
            qDebug() << "Generation tokens=" << generated
                     << "tokensPerSecond=" << speed;
        }
    } while (false);

    cleanup();

    if (generatedTokens)
        *generatedTokens = generated;
    if (tokensPerSecond)
        *tokensPerSecond = speed;
    if (error)
        *error = localError;
    return localError.isEmpty();
}
