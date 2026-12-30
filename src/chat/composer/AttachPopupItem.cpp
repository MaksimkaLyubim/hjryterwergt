#include "AttachPopupItem.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QMouseEvent>

AttachPopupItem::AttachPopupItem(const QPixmap &icon,
                                 const QString &title,
                                 const QString &subtitle,
                                 std::function<void()> onClick,
                                 QWidget *parent)
    : QFrame(parent), m_onClick(std::move(onClick))
{
    setCursor(Qt::PointingHandCursor);
    setFixedSize(300, 58);
    setStyleSheet("QFrame { background:transparent; border:none; border-radius:8px; }");

    auto *lay = new QHBoxLayout(this);
    lay->setContentsMargins(12, 6, 14, 6);
    lay->setSpacing(12);

    auto *ic = new QLabel();
    ic->setPixmap(icon);
    ic->setFixedSize(26, 26);
    ic->setAlignment(Qt::AlignCenter);
    ic->setStyleSheet("background:transparent; border:none;");
    ic->setAttribute(Qt::WA_TransparentForMouseEvents, true);

    auto *textCol = new QVBoxLayout();
    textCol->setContentsMargins(0, 0, 0, 0);
    textCol->setSpacing(2);

    auto *tLbl = new QLabel(title);
    tLbl->setStyleSheet(
        "color:#E6E8EF; font-size:13px; font-weight:600; background:transparent; border:none;");
    tLbl->setAttribute(Qt::WA_TransparentForMouseEvents, true);

    auto *sLbl = new QLabel(subtitle);
    sLbl->setStyleSheet("color:#8E93A2; font-size:11px; background:transparent; border:none;");
    sLbl->setAttribute(Qt::WA_TransparentForMouseEvents, true);

    textCol->addWidget(tLbl);
    textCol->addWidget(sLbl);

    lay->addWidget(ic, 0, Qt::AlignVCenter);
    lay->addLayout(textCol, 1);
}

bool AttachPopupItem::event(QEvent *e)
{
    if (e->type() == QEvent::Enter)
        setStyleSheet("QFrame { background:#212534; border:none; border-radius:8px; }");
    else if (e->type() == QEvent::Leave)
        setStyleSheet("QFrame { background:transparent; border:none; border-radius:8px; }");
    return QFrame::event(e);
}

void AttachPopupItem::mouseReleaseEvent(QMouseEvent *e)
{
    const bool hit = (e->button() == Qt::LeftButton && rect().contains(e->position().toPoint()));
    QFrame::mouseReleaseEvent(e);
    if (hit && m_onClick)
    {
        auto cb = std::move(m_onClick);
        m_onClick = nullptr;
        if (cb)
            cb();
    }
}
