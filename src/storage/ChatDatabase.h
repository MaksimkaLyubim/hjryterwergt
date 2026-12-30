#pragma once
#include <QObject>
#include <QString>
#include <QList>
#include <QJsonArray>
#include <QJsonObject>

class QSqlDatabase;

struct ChatInfo
{
    QString id;
    QString title;
    QString model;
    qint64 createdAt = 0;
    qint64 lastActivity = 0;
    bool pinned = false;
};

struct MessageInfo
{
    qint64 id = 0;
    QString chatId;
    QString role;           // user / assistant / system / tool
    QString content;        // что уходит в модель
    QString displayContent; // что показываем пользователю
    qint64 timestamp = 0;   // ms since epoch
    int tokens = 0;
    QJsonObject meta; // произвольные доп.данные
    bool hidden = false;
};

class ChatDatabase : public QObject
{
    Q_OBJECT
public:
    static ChatDatabase &instance();

    bool open(QString *error = nullptr);
    void close();
    bool isOpen() const;
    QString databasePath() const;

    // Чаты
    QString createChat(const QString &title, const QString &model);
    bool updateChatTitle(const QString &chatId, const QString &title);
    bool updateChatModel(const QString &chatId, const QString &model);
    bool updateChatActivity(const QString &chatId);
    bool setChatPinned(const QString &chatId, bool pinned);
    bool deleteChat(const QString &chatId);
    QList<ChatInfo> listChats() const;
    ChatInfo getChat(const QString &chatId) const;

    // Сообщения
    qint64 addMessage(const QString &chatId, const QString &role,
                      const QString &content, const QString &displayContent,
                      qint64 timestampMs, const QJsonObject &meta = {});
    bool deleteMessage(qint64 messageId);
    bool deleteLastAssistant(const QString &chatId);
    bool deleteLastUserAndAssistant(const QString &chatId);
    QList<MessageInfo> getMessages(const QString &chatId) const;
    MessageInfo getLastMessage(const QString &chatId, const QString &role = QString()) const;
    bool isLastOfRole(qint64 messageId, const QString &role) const;
    // Atomic replace: delete all messages for chat + insert new list, in a transaction.
    bool replaceChatMessages(const QString &chatId, const QList<MessageInfo> &messages);

signals:
    void errorOccurred(const QString &message);

private:
    ChatDatabase();
    ~ChatDatabase() override;

    bool migrate();
    QSqlDatabase db() const;
    QString m_path;
    bool m_open = false;
};
