#include "AttachmentChip.h"
#include "app/Theme.h"
#include "util/IconFactory.h"

#include <QLabel>
#include <QPushButton>
#include <QMenu>
#include <QAction>
#include <QMouseEvent>
#include <QContextMenuEvent>

AttachmentChip::AttachmentChip(int index,
                               const ChatAttachment &att,
                               std::function<void(int)> onEdit,
                               std::function<void(int)> onReplace,
                               std::function<void(int)> onRemove,
                               QWidget *parent)
    : QFrame(parent),
      m_index(index),
      m_isImage(att.kind == ChatAttachment::ImageFile),
      m_onEdit(std::move(onEdit)),
      m_onReplace(std::move(onReplace)),
      m_onRemove(std::move(onRemove))
{
    setFixedSize(64, 64);
    setCursor(Qt::PointingHandCursor);
    setStyleSheet("QFrame { background:#1D2030; border:1px solid #3A4158; border-radius:12px; }");
    setContextMenuPolicy(Qt::CustomContextMenu);

    if (m_isImage)
    {
        auto *imgLbl = new QLabel(this);
        imgLbl->setFixedSize(48, 48);
        imgLbl->setAlignment(Qt::AlignCenter);
        imgLbl->setStyleSheet("background:#111219; border:none; border-radius:8px;");
        if (!att.thumb.isNull())
            imgLbl->setPixmap(att.thumb.scaled(48, 48, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        imgLbl->move(8, 8);
        imgLbl->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        imgLbl->setContextMenuPolicy(Qt::NoContextMenu);
    }
    else
    {
        auto *fileIconLbl = new QLabel(this);
        fileIconLbl->setPixmap(IconFactory::fileIcon(28, QColor("#A78BFA")));
        fileIconLbl->setAlignment(Qt::AlignCenter);
        fileIconLbl->setStyleSheet("background:transparent; border:none;");
        fileIconLbl->setGeometry(8, 8, 48, 48);
        fileIconLbl->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        fileIconLbl->setContextMenuPolicy(Qt::NoContextMenu);
        setToolTip(att.fileName);
    }

    auto *delBtn = new QPushButton(this);
    delBtn->setFixedSize(18, 18);
    delBtn->setCursor(Qt::PointingHandCursor);
    delBtn->setIcon(QIcon(IconFactory::closeSmall(10, Qt::white)));
    delBtn->setIconSize(QSize(10, 10));
    delBtn->setStyleSheet(
        "QPushButton { background:#EF4444; border:none; border-radius:9px; }"
        "QPushButton:hover { background:#F87171; }");
    delBtn->move(44, 2);
    delBtn->setContextMenuPolicy(Qt::NoContextMenu);

    connect(delBtn, &QPushButton::clicked, this, [this]()
            {
        if (m_onRemove) m_onRemove(m_index); });

    connect(this, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos)
            { showContextMenu(pos); });
}

void AttachmentChip::mouseDoubleClickEvent(QMouseEvent *e)
{
    if (e->button() == Qt::LeftButton && m_isImage)
    {
        if (m_onEdit)
            m_onEdit(m_index);
        return;
    }
    QFrame::mouseDoubleClickEvent(e);
}

void AttachmentChip::showContextMenu(const QPoint &pos)
{
    QMenu menu(this);
    menu.setAttribute(Qt::WA_TranslucentBackground, true);
    menu.setStyleSheet(Theme::contextMenuStyle());

    if (m_isImage)
    {
        QAction *editAct = menu.addAction(QStringLiteral("Редактировать изображение"));
        connect(editAct, &QAction::triggered, this, [this]()
                {
            if (m_onEdit) m_onEdit(m_index); });
    }
    QAction *replaceAct = menu.addAction(QStringLiteral("Заменить..."));
    connect(replaceAct, &QAction::triggered, this, [this]()
            {
        if (m_onReplace) m_onReplace(m_index); });
    QAction *delAct = menu.addAction(QStringLiteral("Удалить"));
    connect(delAct, &QAction::triggered, this, [this]()
            {
        if (m_onRemove) m_onRemove(m_index); });

    menu.exec(mapToGlobal(pos));
}
