#pragma once
#include <QFrame>
#include <QPixmap>
#include <functional>

class AttachPopupItem : public QFrame
{
public:
    AttachPopupItem(const QPixmap &icon,
                    const QString &title,
                    const QString &subtitle,
                    std::function<void()> onClick,
                    QWidget *parent = nullptr);

protected:
    bool event(QEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;

private:
    std::function<void()> m_onClick;
};
