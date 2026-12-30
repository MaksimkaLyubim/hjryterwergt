#pragma once
#include <QWidget>
#include <QVBoxLayout>

class QFrame;
class QLabel;
class WrappingTextBrowser;
class CodeBlockWidget;
class QTimer;

class AssistantMessageWidget : public QWidget
{
public:
    explicit AssistantMessageWidget(const QString &timeStr, QWidget *parent = nullptr);
    void appendChunk(const QString &chunk);
    void setTypingText(const QString &text);
    void finish(const QString &statsHtml = QString());

   void startThinking();
   void stopThinking();

   void setMessageId(qint64 id) { m_messageId = id; }
   qint64 messageId() const { return m_messageId; }

private:
    enum class State
    {
        Text,
        CodeLang,
        CodeBody
    };
    void hideTyping();
    void appendText(const QString &s);
    void renderTextNow();

    QFrame *m_bubble = nullptr;
    QVBoxLayout *m_lay = nullptr;
    QLabel *m_typingLbl = nullptr;
    WrappingTextBrowser *m_textLbl = nullptr;
    CodeBlockWidget *m_currentCode = nullptr;
    QString m_buf;
    QString m_textBuf;
    QString m_timeStr;
    State m_state = State::Text;
    QTimer *m_renderTimer = nullptr;
    QTimer *m_thinkingTimer = nullptr;
    int m_thinkingDots = 0;
    qint64 m_messageId = 0;
};
