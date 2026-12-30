#include "AssistantMessageWidget.h"
#include "chat/message/WrappingTextBrowser.h"
#include "chat/message/CodeBlockWidget.h"
#include "markdown/MarkdownRenderer.h"
#include "util/IconFactory.h"
#include "app/Theme.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QTimer>
#include <QSizePolicy>
#include <QSettings>

AssistantMessageWidget::AssistantMessageWidget(const QString &timeStr, QWidget *parent)
    : QWidget(parent), m_timeStr(timeStr)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto *root = new QHBoxLayout(this);
    root->setContentsMargins(0, 6, 0, 6);
    root->setSpacing(12);

    auto *avatar = new QLabel();
    avatar->setFixedSize(36, 36);
    avatar->setAlignment(Qt::AlignCenter);
    avatar->setStyleSheet("background:#151720; border:1px solid #252938; border-radius:18px;");
    avatar->setPixmap(IconFactory::aiAvatar(24));
    root->addWidget(avatar, 0, Qt::AlignTop);

    m_bubble = new QFrame();
    m_bubble->setMinimumWidth(0);
    m_bubble->setMaximumWidth(960);
    m_bubble->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Preferred);
    m_bubble->setObjectName("assistantBubble");
    m_bubble->setStyleSheet(
        QStringLiteral("QFrame#assistantBubble { background:%1; border:1px solid %2; border-radius:%3px; }")
            .arg(Theme::BgCard, Theme::BgCardBorder)
            .arg(Theme::RadiusCard));

    m_lay = new QVBoxLayout(m_bubble);
    m_lay->setContentsMargins(16, 12, 16, 10);
    m_lay->setSpacing(8);

    m_typingLbl = new QLabel(QStringLiteral("Думаю."));
    m_typingLbl->setStyleSheet("color:#8E93A2; font-size:13px; background:transparent; border:none;");
    m_typingLbl->setVisible(false);
    m_lay->addWidget(m_typingLbl);

    root->addWidget(m_bubble, 0, Qt::AlignTop);
    root->addStretch(1);
}

void AssistantMessageWidget::setTypingText(const QString &text)
{
    if (!m_typingLbl)
        return;
    if (text.startsWith(QStringLiteral("Думаю")))
    {
        startThinking();
        return;
    }
    m_typingLbl->setText(text);
    m_typingLbl->setVisible(true);
}

void AssistantMessageWidget::startThinking()
{
    if (!m_typingLbl)
    {
        m_typingLbl = new QLabel(QStringLiteral("Думаю."), this);
        m_typingLbl->setStyleSheet("color:#8E93A2; font-size:13px; background:transparent; border:none;");
        m_lay->insertWidget(0, m_typingLbl);
    }
    m_typingLbl->setVisible(true);
    m_thinkingDots = 1;
    m_typingLbl->setText(QStringLiteral("Думаю."));

    if (!m_thinkingTimer)
    {
        m_thinkingTimer = new QTimer(this);
        m_thinkingTimer->setInterval(320);
        connect(m_thinkingTimer, &QTimer::timeout, this, [this]()
                {
            if (!m_typingLbl) return;
            m_thinkingDots = (m_thinkingDots + 1) % 4;
            m_typingLbl->setText(QStringLiteral("Думаю") +
                                 QString(m_thinkingDots, QLatin1Char('.'))); });
    }
    m_thinkingTimer->start();
}

void AssistantMessageWidget::stopThinking()
{
    if (m_thinkingTimer)
        m_thinkingTimer->stop();
}

void AssistantMessageWidget::hideTyping()
{
    stopThinking();
    if (m_typingLbl)
        m_typingLbl->setVisible(false);
}

void AssistantMessageWidget::renderTextNow()
{
    if (!m_textLbl)
        return;
    m_textLbl->setRichText(markdownToHtml(m_textBuf));
    m_textLbl->ensurePolished();
}

void AssistantMessageWidget::appendText(const QString &s)
{
    if (s.isEmpty())
        return;
    if (!m_textLbl)
    {
        m_textLbl = new WrappingTextBrowser();
        m_textLbl->setObjectName(QStringLiteral("assistantText"));
        m_textLbl->setTextInteractionFlags(Qt::TextSelectableByMouse);
        QSettings settings(QStringLiteral("SkvizyGPT"), QStringLiteral("SkvizyGPT"));
        const int px = qBound(12, settings.value(QStringLiteral("ui/fontSize"), 15).toInt(), 24);
        m_textLbl->setStyleSheet(QStringLiteral(
            "color:%1; font-size:%2px; background:transparent; border:none;")
                                     .arg(Theme::TextPrimary)
                                     .arg(px));
        m_lay->addWidget(m_textLbl);
        m_textBuf.clear();
    }
    m_textBuf += s;

    if (!m_renderTimer)
    {
        m_renderTimer = new QTimer(this);
        m_renderTimer->setSingleShot(true);
        m_renderTimer->setInterval(40);
        connect(m_renderTimer, &QTimer::timeout, this, [this]()
                { renderTextNow(); });
    }
    if (!m_renderTimer->isActive())
        m_renderTimer->start();
}

void AssistantMessageWidget::appendChunk(const QString &chunk)
{
    if (chunk.isEmpty())
        return;
    hideTyping();

    m_buf += chunk;

    while (!m_buf.isEmpty())
    {
        if (m_state == State::Text)
        {
            int idx = m_buf.indexOf(QStringLiteral("```"));
            if (idx != -1)
            {
                if (idx > 0)
                    appendText(m_buf.left(idx));
                m_buf.remove(0, idx + 3);
                m_textLbl = nullptr;
                m_textBuf.clear();
                m_state = State::CodeLang;
                continue;
            }
            else
            {
                int keep = 0;
                if (m_buf.endsWith(QStringLiteral("``")))
                    keep = 2;
                else if (m_buf.endsWith(QLatin1Char('`')))
                    keep = 1;
                if (m_buf.size() > keep)
                {
                    appendText(m_buf.left(m_buf.size() - keep));
                    m_buf = m_buf.right(keep);
                }
                break;
            }
        }
        else if (m_state == State::CodeLang)
        {
            int nl = m_buf.indexOf(QLatin1Char('\n'));
            if (nl != -1)
            {
                QString lang = m_buf.left(nl).trimmed();
                if (lang.endsWith(QLatin1Char('\r')))
                    lang.chop(1);
                m_buf.remove(0, nl + 1);
                m_currentCode = new CodeBlockWidget(lang);
                m_lay->addWidget(m_currentCode);
                m_state = State::CodeBody;
                continue;
            }
            else if (m_buf.size() > 24)
            {
                QString lang = m_buf.trimmed();
                m_buf.clear();
                m_currentCode = new CodeBlockWidget(lang);
                m_lay->addWidget(m_currentCode);
                m_state = State::CodeBody;
                break;
            }
            else
            {
                break;
            }
        }
        else if (m_state == State::CodeBody)
        {
            int idx = m_buf.indexOf(QStringLiteral("```"));
            if (idx != -1)
            {
                if (idx > 0 && m_currentCode)
                    m_currentCode->appendText(m_buf.left(idx));
                m_buf.remove(0, idx + 3);
                if (m_buf.startsWith(QStringLiteral("\r\n")))
                    m_buf.remove(0, 2);
                else if (m_buf.startsWith(QLatin1Char('\n')))
                    m_buf.remove(0, 1);
                m_currentCode = nullptr;
                m_textLbl = nullptr;
                m_textBuf.clear();
                m_state = State::Text;
                continue;
            }
            else
            {
                int keep = 0;
                if (m_buf.endsWith(QStringLiteral("``")))
                    keep = 2;
                else if (m_buf.endsWith(QLatin1Char('`')))
                    keep = 1;
                if (m_buf.size() > keep)
                {
                    if (m_currentCode)
                        m_currentCode->appendText(m_buf.left(m_buf.size() - keep));
                    m_buf = m_buf.right(keep);
                }
                break;
            }
        }
    }
}

void AssistantMessageWidget::finish(const QString &statsHtml)
{
    hideTyping();

    if (!m_buf.isEmpty())
    {
        if (m_state == State::CodeBody && m_currentCode)
            m_currentCode->appendText(m_buf);
        else if (m_state == State::Text)
            appendText(m_buf);
        m_buf.clear();
    }
    m_currentCode = nullptr;

    if (m_renderTimer)
        m_renderTimer->stop();
    renderTextNow();

    auto *footer = new QHBoxLayout();
    footer->setContentsMargins(0, 4, 0, 0);
    footer->setSpacing(4);

    auto *timeLbl = new QLabel(m_timeStr);
    timeLbl->setStyleSheet("color:#707585; font-size:11px; background:transparent; border:none;");
    footer->addWidget(timeLbl);
    footer->addStretch();
    if (!statsHtml.isEmpty())
    {
        auto *statsLbl = new QLabel(statsHtml);
        statsLbl->setStyleSheet("color:#8E93A2; font-size:11px; background:transparent; border:none;");
        footer->addWidget(statsLbl);
    }
    m_lay->addLayout(footer);
}
