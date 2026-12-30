#pragma once
#include <QFrame>
#include <functional>
#include "chat/attachment/ChatAttachment.h"

class QPushButton;

class AttachmentChip : public QFrame
{
public:
    AttachmentChip(int index,
                   const ChatAttachment &att,
                   std::function<void(int)> onEdit,
                   std::function<void(int)> onReplace,
                   std::function<void(int)> onRemove,
                   QWidget *parent = nullptr);

protected:
    void mouseDoubleClickEvent(QMouseEvent *e) override;

private:
    void showContextMenu(const QPoint &pos);

    int m_index = 0;
    bool m_isImage = false;
    std::function<void(int)> m_onEdit;
    std::function<void(int)> m_onReplace;
    std::function<void(int)> m_onRemove;
};
