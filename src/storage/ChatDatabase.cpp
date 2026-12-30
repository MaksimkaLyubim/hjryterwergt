#include "storage/ChatDatabase.h"
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QVariant>
#include <QStandardPaths>
#include <QDir>
#include <QDateTime>
#include <QJsonDocument>
#include <QUuid>
#include <QDebug>

static QString jsonToString(const QJsonObject &obj)
{
    if (obj.isEmpty())
        return QString();
    return QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

static QJsonObject stringToJson(const QString &s)
{
    if (s.isEmpty())
        return QJsonObject();
    const QJsonDocument d = QJsonDocument::fromJson(s.toUtf8());
    return d.isObject() ? d.object() : QJsonObject();
}

ChatDatabase &ChatDatabase::instance()
{
    static ChatDatabase s;
    return s;
}

ChatDatabase::ChatDatabase() : QObject(nullptr) {}

ChatDatabase::~ChatDatabase() { close(); }

QString ChatDatabase::databasePath() const
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    return dir + QStringLiteral("/chats.db");
}

QSqlDatabase ChatDatabase::db() const
{
    return QSqlDatabase::database(QStringLiteral("skvizy_chats"), false);
}

bool ChatDatabase::isOpen() const { return m_open; }

bool ChatDatabase::open(QString *error)
{
    if (m_open)
        return true;

    m_path = databasePath();

    if (!QSqlDatabase::drivers().contains(QStringLiteral("QSQLITE")))
    {
        if (error)
            *error = QStringLiteral("Драйвер SQLite не загружен. Проверьте файл sqldrivers/qsqlite.dll рядом с SkvizyGPT.exe.");
        qWarning() << "ChatDatabase: QSQLITE driver not loaded. Available:" << QSqlDatabase::drivers();
        return false;
    }

    QSqlDatabase d;
    if (QSqlDatabase::contains(QStringLiteral("skvizy_chats")))
        d = QSqlDatabase::database(QStringLiteral("skvizy_chats"), false);
    else
        d = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QStringLiteral("skvizy_chats"));
    d.setDatabaseName(m_path);
    if (!d.open())
    {
        if (error)
            *error = QStringLiteral("SQLite: ") + d.lastError().text();
        qWarning() << "ChatDatabase: open failed:" << d.lastError().text();
        return false;
    }

    // pragma: WAL для конкурентного чтения, foreign_keys для каскадов
    QSqlQuery q(d);
    q.exec(QStringLiteral("PRAGMA journal_mode=WAL"));
    q.exec(QStringLiteral("PRAGMA foreign_keys=ON"));
    q.exec(QStringLiteral("PRAGMA synchronous=NORMAL"));

    if (!migrate())
    {
        if (error)
            *error = QStringLiteral("Не удалось применить миграции БД.");
        d.close();
        return false;
    }

    m_open = true;
    return true;
}

void ChatDatabase::close()
{
    if (!m_open)
        return;
    {
        QSqlDatabase d = db();
        if (d.isValid() && d.isOpen())
            d.close();
    }
    if (QSqlDatabase::contains(QStringLiteral("skvizy_chats")))
        QSqlDatabase::removeDatabase(QStringLiteral("skvizy_chats"));
    m_open = false;
}

bool ChatDatabase::migrate()
{
    QSqlQuery q(db());

    // schema_version
    if (!q.exec(QStringLiteral(
            "CREATE TABLE IF NOT EXISTS schema_version ("
            "  version INTEGER PRIMARY KEY,"
            "  applied_at INTEGER NOT NULL)")))
    {
        return false;
    }

    int version = 0;
    if (q.exec(QStringLiteral("SELECT MAX(version) FROM schema_version")) && q.next())
    {
        version = q.value(0).toInt();
    }

    if (version < 1)
    {
        // v1: базовые таблицы
        if (!q.exec(QStringLiteral(
                "CREATE TABLE IF NOT EXISTS chats ("
                "  id TEXT PRIMARY KEY,"
                "  title TEXT NOT NULL,"
                "  model TEXT NOT NULL DEFAULT '',"
                "  created_at INTEGER NOT NULL,"
                "  last_activity INTEGER NOT NULL,"
                "  pinned INTEGER NOT NULL DEFAULT 0)")))
            return false;

        if (!q.exec(QStringLiteral(
                "CREATE TABLE IF NOT EXISTS messages ("
                "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
                "  chat_id TEXT NOT NULL REFERENCES chats(id) ON DELETE CASCADE,"
                "  role TEXT NOT NULL,"
                "  content TEXT NOT NULL,"
                "  display_content TEXT,"
                "  timestamp INTEGER NOT NULL,"
                "  tokens INTEGER NOT NULL DEFAULT 0,"
                "  meta_json TEXT,"
                "  hidden INTEGER NOT NULL DEFAULT 0)")))
            return false;

        if (!q.exec(QStringLiteral(
                "CREATE INDEX IF NOT EXISTS idx_messages_chat ON messages(chat_id, id)")))
            return false;
        if (!q.exec(QStringLiteral(
                "CREATE INDEX IF NOT EXISTS idx_chats_activity ON chats(last_activity DESC)")))
            return false;

        q.prepare(QStringLiteral("INSERT INTO schema_version(version, applied_at) VALUES (1, ?)"));
        q.addBindValue(QDateTime::currentMSecsSinceEpoch());
        if (!q.exec())
            return false;
        version = 1;
    }

    // Будущие миграции: if (version < 2) { ... ; version = 2; }
    return true;
}

QString ChatDatabase::createChat(const QString &title, const QString &model)
{
    if (!m_open)
        return QString();
    const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    QSqlQuery q(db());
    q.prepare(QStringLiteral(
        "INSERT INTO chats(id, title, model, created_at, last_activity, pinned) "
        "VALUES (?, ?, ?, ?, ?, 0)"));
    q.addBindValue(id);
    q.addBindValue(title.isEmpty() ? QStringLiteral("Новый чат") : title);
    q.addBindValue(model);
    q.addBindValue(now);
    q.addBindValue(now);
    if (!q.exec())
    {
        emit errorOccurred(QStringLiteral("Не удалось создать чат: ") + q.lastError().text());
        return QString();
    }
    return id;
}

bool ChatDatabase::updateChatTitle(const QString &chatId, const QString &title)
{
    if (!m_open || chatId.isEmpty())
        return false;
    QSqlQuery q(db());
    q.prepare(QStringLiteral("UPDATE chats SET title=? WHERE id=?"));
    q.addBindValue(title.isEmpty() ? QStringLiteral("Новый чат") : title.left(120));
    q.addBindValue(chatId);
    return q.exec();
}

bool ChatDatabase::updateChatModel(const QString &chatId, const QString &model)
{
    if (!m_open || chatId.isEmpty())
        return false;
    QSqlQuery q(db());
    q.prepare(QStringLiteral("UPDATE chats SET model=? WHERE id=?"));
    q.addBindValue(model);
    q.addBindValue(chatId);
    return q.exec();
}

bool ChatDatabase::updateChatActivity(const QString &chatId)
{
    if (!m_open || chatId.isEmpty())
        return false;
    QSqlQuery q(db());
    q.prepare(QStringLiteral("UPDATE chats SET last_activity=? WHERE id=?"));
    q.addBindValue(QDateTime::currentMSecsSinceEpoch());
    q.addBindValue(chatId);
    return q.exec();
}

bool ChatDatabase::setChatPinned(const QString &chatId, bool pinned)
{
    if (!m_open || chatId.isEmpty())
        return false;
    QSqlQuery q(db());
    q.prepare(QStringLiteral("UPDATE chats SET pinned=? WHERE id=?"));
    q.addBindValue(pinned ? 1 : 0);
    q.addBindValue(chatId);
    return q.exec();
}

bool ChatDatabase::deleteChat(const QString &chatId)
{
    if (!m_open || chatId.isEmpty())
        return false;
    QSqlQuery q(db());
    q.prepare(QStringLiteral("DELETE FROM chats WHERE id=?"));
    q.addBindValue(chatId);
    return q.exec();
}

QList<ChatInfo> ChatDatabase::listChats() const
{
    QList<ChatInfo> result;
    if (!m_open)
        return result;
    QSqlQuery q(db());
    if (!q.exec(QStringLiteral(
            "SELECT id, title, model, created_at, last_activity, pinned "
            "FROM chats ORDER BY pinned DESC, last_activity DESC")))
    {
        return result;
    }
    while (q.next())
    {
        ChatInfo c;
        c.id = q.value(0).toString();
        c.title = q.value(1).toString();
        c.model = q.value(2).toString();
        c.createdAt = q.value(3).toLongLong();
        c.lastActivity = q.value(4).toLongLong();
        c.pinned = q.value(5).toInt() != 0;
        result.append(c);
    }
    return result;
}

ChatInfo ChatDatabase::getChat(const QString &chatId) const
{
    ChatInfo c;
    if (!m_open || chatId.isEmpty())
        return c;
    QSqlQuery q(db());
    q.prepare(QStringLiteral(
        "SELECT id, title, model, created_at, last_activity, pinned FROM chats WHERE id=?"));
    q.addBindValue(chatId);
    if (q.exec() && q.next())
    {
        c.id = q.value(0).toString();
        c.title = q.value(1).toString();
        c.model = q.value(2).toString();
        c.createdAt = q.value(3).toLongLong();
        c.lastActivity = q.value(4).toLongLong();
        c.pinned = q.value(5).toInt() != 0;
    }
    return c;
}

qint64 ChatDatabase::addMessage(const QString &chatId, const QString &role,
                                const QString &content, const QString &displayContent,
                                qint64 timestampMs, const QJsonObject &meta)
{
    if (!m_open || chatId.isEmpty())
        return 0;
    QSqlQuery q(db());
    q.prepare(QStringLiteral(
        "INSERT INTO messages(chat_id, role, content, display_content, timestamp, meta_json) "
        "VALUES (?, ?, ?, ?, ?, ?)"));
    q.addBindValue(chatId);
    q.addBindValue(role);
    q.addBindValue(content);
    q.addBindValue(displayContent);
    q.addBindValue(timestampMs > 0 ? timestampMs : QDateTime::currentMSecsSinceEpoch());
    q.addBindValue(jsonToString(meta));
    if (!q.exec())
    {
        emit errorOccurred(QStringLiteral("Не удалось сохранить сообщение: ") + q.lastError().text());
        return 0;
    }
    updateChatActivity(chatId);
    return q.lastInsertId().toLongLong();
}

bool ChatDatabase::replaceChatMessages(const QString &chatId,
                                      const QList<MessageInfo> &messages)
{
    if (!m_open || chatId.isEmpty())
        return false;

    QSqlDatabase d = db();
    if (!d.transaction())
        return false;

    QSqlQuery q(d);
    q.prepare(QStringLiteral("DELETE FROM messages WHERE chat_id=?"));
    q.addBindValue(chatId);
    if (!q.exec())
    {
        d.rollback();
        emit errorOccurred(QStringLiteral("Не удалось очистить сообщения: ") + q.lastError().text());
        return false;
    }

    q.prepare(QStringLiteral(
        "INSERT INTO messages(chat_id, role, content, display_content, timestamp, meta_json) "
        "VALUES (?, ?, ?, ?, ?, ?)"));
    for (const MessageInfo &m : messages)
    {
        q.addBindValue(chatId);
        q.addBindValue(m.role);
        q.addBindValue(m.content);
        q.addBindValue(m.displayContent);
        q.addBindValue(m.timestamp > 0 ? m.timestamp : QDateTime::currentMSecsSinceEpoch());
        q.addBindValue(jsonToString(m.meta));
        if (!q.exec())
        {
            d.rollback();
            emit errorOccurred(QStringLiteral("Не удалось сохранить сообщение: ") + q.lastError().text());
            return false;
        }
    }

    if (!d.commit())
    {
        d.rollback();
        return false;
    }
    updateChatActivity(chatId);
    return true;
}

bool ChatDatabase::deleteMessage(qint64 messageId)
{
    if (!m_open || messageId <= 0)
        return false;
    QSqlQuery q(db());
    q.prepare(QStringLiteral("DELETE FROM messages WHERE id=?"));
    q.addBindValue(messageId);
    return q.exec();
}

bool ChatDatabase::deleteLastAssistant(const QString &chatId)
{
    if (!m_open)
        return false;
    QSqlQuery q(db());
    q.prepare(QStringLiteral(
        "DELETE FROM messages WHERE id = ("
        "  SELECT id FROM messages WHERE chat_id=? AND role='assistant' "
        "  ORDER BY id DESC LIMIT 1)"));
    q.addBindValue(chatId);
    return q.exec();
}

bool ChatDatabase::deleteLastUserAndAssistant(const QString &chatId)
{
    if (!m_open)
        return false;

    QSqlDatabase d = db();
    if (!d.transaction())
        return false;

    QSqlQuery q(db());
    q.prepare(QStringLiteral(
        "DELETE FROM messages WHERE id IN ("
        "  SELECT id FROM messages WHERE chat_id=? AND role='assistant' ORDER BY id DESC LIMIT 1)"));
    q.addBindValue(chatId);
    if (!q.exec())
    {
        d.rollback();
        return false;
    }

    q.prepare(QStringLiteral(
        "DELETE FROM messages WHERE id IN ("
        "  SELECT id FROM messages WHERE chat_id=? AND role='user' ORDER BY id DESC LIMIT 1)"));
    q.addBindValue(chatId);
    if (!q.exec())
    {
        d.rollback();
        return false;
    }

    return d.commit();
}

QList<MessageInfo> ChatDatabase::getMessages(const QString &chatId) const
{
    QList<MessageInfo> result;
    if (!m_open || chatId.isEmpty())
        return result;
    QSqlQuery q(db());
    q.prepare(QStringLiteral(
        "SELECT id, chat_id, role, content, display_content, timestamp, tokens, meta_json, hidden "
        "FROM messages WHERE chat_id=? ORDER BY id ASC"));
    q.addBindValue(chatId);
    if (!q.exec())
        return result;
    while (q.next())
    {
        MessageInfo m;
        m.id = q.value(0).toLongLong();
        m.chatId = q.value(1).toString();
        m.role = q.value(2).toString();
        m.content = q.value(3).toString();
        m.displayContent = q.value(4).toString();
        m.timestamp = q.value(5).toLongLong();
        m.tokens = q.value(6).toInt();
        m.meta = stringToJson(q.value(7).toString());
        m.hidden = q.value(8).toInt() != 0;
        result.append(m);
    }
    return result;
}

MessageInfo ChatDatabase::getLastMessage(const QString &chatId, const QString &role) const
{
    MessageInfo m;
    if (!m_open || chatId.isEmpty())
        return m;
    QSqlQuery q(db());
    if (role.isEmpty())
    {
        q.prepare(QStringLiteral(
            "SELECT id, chat_id, role, content, display_content, timestamp, tokens, meta_json, hidden "
            "FROM messages WHERE chat_id=? ORDER BY id DESC LIMIT 1"));
    }
    else
    {
        q.prepare(QStringLiteral(
            "SELECT id, chat_id, role, content, display_content, timestamp, tokens, meta_json, hidden "
            "FROM messages WHERE chat_id=? AND role=? ORDER BY id DESC LIMIT 1"));
    }
    q.addBindValue(chatId);
    if (!role.isEmpty())
        q.addBindValue(role);
    if (q.exec() && q.next())
    {
        m.id = q.value(0).toLongLong();
        m.chatId = q.value(1).toString();
        m.role = q.value(2).toString();
        m.content = q.value(3).toString();
        m.displayContent = q.value(4).toString();
        m.timestamp = q.value(5).toLongLong();
        m.tokens = q.value(6).toInt();
        m.meta = stringToJson(q.value(7).toString());
        m.hidden = q.value(8).toInt() != 0;
    }
    return m;
}

bool ChatDatabase::isLastOfRole(qint64 messageId, const QString &role) const
{
    if (!m_open || messageId <= 0)
        return false;
    QSqlQuery q(db());
    q.prepare(QStringLiteral(
        "SELECT MAX(id) FROM messages WHERE chat_id=(SELECT chat_id FROM messages WHERE id=?) AND role=?"));
    q.addBindValue(messageId);
    q.addBindValue(role);
    if (q.exec() && q.next())
        return q.value(0).toLongLong() == messageId;
    return false;
}
