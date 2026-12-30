#pragma once
#include <QWidget>
#include <QVector>
#include "chat/attachment/ChatAttachment.h"

class UserMessageWidget : public QWidget
{
public:
    explicit UserMessageWidget(const QString &text,
                               const QString &timeStr,
                               const QVector<ChatAttachment> &attachments = {},
                               QWidget *parent = nullptr);

    void setMessageId(qint64 id) { m_messageId = id; }
    qint64 messageId() const { return m_messageId; }

private:
    qint64 m_messageId = 0;
};
