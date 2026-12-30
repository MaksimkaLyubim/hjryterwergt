#pragma once
#include <QWidget>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonObject>
#include <QPointer>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QVector>
#include <QComboBox>
#include <QPushButton> // FIX: было только через forward-decl в AssistantMessageWidget.h
#include <QFrame>      // FIX: явно, не полагаться на transitive include
#include <QScrollBar>  // FIX: для нового поля m_scrollBar
#include <QThread>     // FIX: для QPointer<QThread>
#include <functional>
#include "chat/attachment/ChatAttachment.h"
#include "chat/message/WrappingTextBrowser.h"
#include "chat/message/AssistantMessageWidget.h"
#include "chat/message/UserMessageWidget.h"
#include "chat/composer/Composer.h"
#include "engine/NativeInferenceWorker.h"
#include "chat/stream/ReasoningStreamFilter.h"
#include "chat/stream/AgentActionStreamFilter.h"

class NativeModelManager;

class ChatPage : public QWidget
{
public:
    QString modelName;
    QNetworkAccessManager *nam;

    std::function<void(bool running)> onGenerationStateChanged;
    std::function<void(const QString &error)> onError;
    std::function<void(const QString &title)> onTitleChanged;

    ChatPage(const QString &model, QNetworkAccessManager *netMgr, QWidget *parent = nullptr,
             bool nativeBackend = false, NativeModelManager *nativeManager = nullptr,
             const QString &chatId = QString(), const QString &chatTitle = QStringLiteral("Новый чат"));
    QString chatId() const { return m_chatId; }
    QString chatTitle() const { return m_chatTitle; }
    void setChatTitle(const QString &title);
    ~ChatPage() override;

    void setConfig(int threads, int ctx, double temperature = 0.3,
                   const NativeSamplerSettings &samplerSettings = NativeSamplerSettings());
    void setAssistantProfile(const QString &persona, const QString &customRules);
    void applyFontSize(int px);
    void sendMessage();
    void stopGeneration();
    void clearChat();
    void waitForGeneration();
    bool isGenerating() const { return !m_reply.isNull() || (m_nativeWorker && m_nativeWorker->isRunning()); }

protected:
    void dragEnterEvent(QDragEnterEvent *e) override;
    void dropEvent(QDropEvent *e) override;
    void resizeEvent(QResizeEvent *e) override;

private:
    void scrollBottom();
    void scrollIfNearBottom();
    QJsonArray historyForPrompt() const;
    void loadPersistentHistory();
    void savePersistentHistory() const;

    void showAttachMenu();
    void addAttachmentFromPath(const QString &path);
    void addImageAttachment(const QImage &img, const QString &name = "screenshot.png");
    void openImageEditor(int index);
    void replaceAttachment(int index);
    void removeAttachment(int index);
    void refreshAttachmentsStrip();
    void clearPendingAttachments();
    void chooseAgentWorkspace();
    void updateSendButtonState(bool generating);
    void handleAgentActions(const QJsonObject &manifest, quint64 generationId);

    QScrollArea *m_scroll = nullptr;
    QWidget *m_container = nullptr;
    QWidget *m_conversation = nullptr;
    QVBoxLayout *m_chatLay = nullptr;

    // FIX: scroll state — pinned-to-bottom без singleShot на каждый чанк
    QScrollBar *m_scrollBar = nullptr;
    bool m_pinnedToBottom = true;
    bool m_programmaticScroll = false;

    QFrame *m_composerFrame = nullptr;
    QWidget *m_attachStrip = nullptr;
    QHBoxLayout *m_attachStripLay = nullptr;
    QPushButton *m_attachBtn = nullptr;
    Composer *m_input = nullptr;
    QPushButton *m_sendBtn = nullptr;
    QComboBox *m_modeCombo = nullptr;
    // Three generation modes, separate from normal/plan/agent.
    enum class GenMode { Normal, Reasoning, Fast };
    GenMode m_genMode = GenMode::Normal;
    QPushButton *m_genModeBtn = nullptr;      // Обычный / Быстрый
    QPushButton *m_agentModeBtn = nullptr;    // Чат / План / Agent
    QPushButton *m_workspaceBtn = nullptr;
    QPointer<QFrame> m_answerPopup;
    QPointer<QFrame> m_agentPopup;
    QPointer<QFrame> m_attachPopup;
    void showAnswerModePopup();
    void showAgentModePopup();

    QVector<ChatAttachment> m_pendingAttachments;

    QJsonArray m_history;
    QJsonObject m_lastStats;
    QJsonObject m_nativeStats;
    QPointer<QNetworkReply> m_reply;
    NativeInferenceWorker *m_nativeWorker = nullptr;
    bool m_nativeBackend = false;
    NativeModelManager *m_nativeManager = nullptr;
    quint64 m_generationSerial = 0;
    QPointer<AssistantMessageWidget> m_currentAssistant;
    QByteArray m_rawBuf;
    QString m_fullResponse;
    ReasoningStreamFilter m_reasoningFilter;
    AgentActionStreamFilter m_agentActionFilter;
    QString m_agentWorkspace;
    QPointer<QThread> m_agentThread;
    bool m_suppressNextUserBubble = false;
    int m_agentIterations = 0;

    int m_numThread = 6;
    int m_numCtx = 4096;
    double m_temperature = 0.3;
    NativeSamplerSettings m_samplerSettings;
    QString m_persona;
    QString m_customRules;
    QString m_chatId;
    QString m_chatTitle = QStringLiteral("Новый чат");
};
