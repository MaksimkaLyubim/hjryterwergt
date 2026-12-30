#pragma once
#include <QMainWindow>
#include <QFrame>
#include <QLabel>
#include <QPushButton>
#include <QStackedWidget>
#include <QNetworkAccessManager>
#include <QPointer>
#include <QTimer>
#include <QFileSystemWatcher>
#include <QThread>
#include <QSet>
#include <QHash>
#include <QStringList>
#include <QVBoxLayout>
#include <QScrollArea>
#include <QDateTime>
#include <QPropertyAnimation>
#include <QWidget>
#include <cstdint>
#include <functional>
#include "widgets/RoundedPopupFrame.h"
#include "chat/ChatPage.h"
#include "engine/NativeModelManager.h"
#include "util/GgufMetadata.h"
#include "app/Theme.h"

class QHBoxLayout;
class QLineEdit;
class ChatSidebarRow;
class SidebarResizeHandle;

class MainWindow : public QMainWindow
{
public:
    MainWindow();
    ~MainWindow() override;

protected:
    void showEvent(QShowEvent *e) override;
    void resizeEvent(QResizeEvent *e) override;
    void changeEvent(QEvent *e) override;
    void closeEvent(QCloseEvent *e) override;
    bool eventFilter(QObject *watched, QEvent *event) override;
#ifdef Q_OS_WIN
    bool nativeEvent(const QByteArray &eventType, void *message, qintptr *result) override;
#endif

private:
    QWidget *buildTitleBar();
    QWidget *buildHeaderBar();
    QWidget *buildChatSidebar();

    void applyRoundedCorners();
    void updateWindowShape();
    void fetchModels();
    void loadNativeModels();
    void importNativeModels();
    void rebuildPagesForModels();
    void switchModel(const QString &newModel);
    void preloadModel(const QString &model);
    void unloadModel(const QString &model, std::function<void()> onDone = nullptr);
    void setOnlineStatus(bool online);
    void showModelPopup();
    void showQuickMenu(QWidget *anchor);
    void showSettingsDialog();

    void loadSamplerProfileForModel(const QString &model);
    void saveSamplerProfileForModel(const QString &model);
    void reloadSettingsAfterDialog();

    void updateSystemStats();
    void setLoadingStatus(bool loading);
    void updateModelLabel();
    void applyModelBadgeToLabel();
    void loadChatIndex();
    void saveChatIndex() const;
    void refreshChatList();
    void createChat(const QString &model = QString(), const QString &title = QStringLiteral("Новый чат"));
    void activateChat(const QString &chatId);
    void renameChat(const QString &chatId);
    void deleteChatById(const QString &chatId);
    void pinChat(const QString &chatId, bool pinned);
    void showChatContextMenu(const QString &chatId, const QPoint &globalPos);
    void toggleSection(const QString &sectionId);
    void renameCurrentChat();
    void toggleChatSidebar();
    void applyChatSidebarState(bool animateWidth = false);
    void checkModelInventory(bool notify = true);
    void showInternalToast(const QString &text, bool success = true);

    QNetworkAccessManager *m_nam = nullptr;
    NativeModelManager *m_nativeManager = nullptr;
    QPointer<QThread> m_nativeOperationThread;
    quint64 m_nativeOperationSerial = 0;
    QString m_pendingNativeModel;
    bool m_pendingNativeUnload = false;
    std::function<void()> m_pendingNativeUnloadCallback;
    QFrame *m_rootFrame = nullptr;
    QVBoxLayout *m_rootFrameLay = nullptr;
    QFrame *m_topWrap = nullptr;
    QPushButton *m_closeBtn = nullptr;
    QStackedWidget *m_stack = nullptr;

    QFrame *m_chatSidebar = nullptr;
    QVBoxLayout *m_sideLay = nullptr;
    QHBoxLayout *m_sidebarHeaderRow = nullptr;
    QPushButton *m_sidebarToggleBtn = nullptr;
    QLabel *m_sidebarTitleLbl = nullptr;
    QPushButton *m_newChatBtn = nullptr;
    QPushButton *m_settingsBtn = nullptr;
    QPropertyAnimation *m_sidebarAnimation = nullptr;
    bool m_sidebarCollapsed = false;
    bool m_sidebarAutoCollapsed = false;
    bool m_sidebarAutoCollapseDismissed = false;
    static constexpr int kSidebarExpandedWidth = Theme::SidebarWidth;
    static constexpr int kSidebarCollapsedWidth = Theme::SidebarCollapsedWidth;

    QScrollArea *m_chatScroll = nullptr;
    QWidget *m_chatListContainer = nullptr;
    QVBoxLayout *m_chatListLay = nullptr;
    QHash<QString, ChatSidebarRow *> m_chatRowById;
    QSet<QString> m_chatPinned;
    QSet<QString> m_sectionCollapsed;
    QLineEdit *m_chatSearch = nullptr;
    QString m_chatFilter = QStringLiteral("all");

    // Resizable sidebar
    SidebarResizeHandle *m_sidebarHandle = nullptr;
    int m_sidebarUserWidth = Theme::SidebarWidth;
    QSpacerItem *m_sidebarBottomStretch = nullptr;
    static constexpr int kSidebarMinWidth = 180;
    static constexpr int kSidebarMaxWidth = 400;
    QHash<QString, ChatPage *> m_pages;
    QHash<QString, QString> m_chatModels;
    QHash<QString, QString> m_chatTitles;
    QHash<QString, qint64> m_chatActivity;
    QString m_activeChatId;

    QFrame *m_modelPill = nullptr;
    QLabel *m_modelNameLbl = nullptr;
    QLabel *m_statusDot = nullptr;
    QLabel *m_statusLbl = nullptr;
    QLabel *m_cpuLbl = nullptr;
    QLabel *m_ramLbl = nullptr;
    QLabel *m_vramLbl = nullptr;

    QPointer<QFrame> m_modelPopup;
    QTimer *m_statsTimer = nullptr;
    QTimer *m_loadTimer = nullptr;
    QTimer *m_reconnectTimer = nullptr;
    QFileSystemWatcher *m_modelWatcher = nullptr;

    QStringList m_allModels;
    QString m_activeModel;
    QSet<QString> m_loadedModels;
    QSet<QString> m_missingModelPaths;
    QSet<QString> m_unavailableModelPaths;
    bool m_autoUnload = true;
    bool m_modelLoading = false;
    bool m_isOnline = false;
    bool m_nativeBackend = false;
    bool m_showSystemStats = true;
    int m_loadDots = 0;

    int m_numThread = 6;
    int m_numCtx = 4096;
    double m_temperature = 0.3;
    int m_gpuLayers = 6;
    NativeSamplerSettings m_samplerSettings;
    QString m_persona;
    QString m_customRules;

#ifdef _WIN32
    uint64_t m_prevIdle = 0;
    uint64_t m_prevKernel = 0;
    uint64_t m_prevUser = 0;
    bool m_prevCpuValid = false;
#endif
};
