#include "UserMessageWidget.h"
#include "chat/message/WrappingTextBrowser.h"
#include "markdown/MarkdownRenderer.h"
#include "util/IconFactory.h"
#include "app/Theme.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QFrame>
#include <QSizePolicy>
#include <QPixmap>
#include <QSettings>

UserMessageWidget::UserMessageWidget(const QString &text,
                                     const QString &timeStr,
                                     const QVector<ChatAttachment> &attachments,
                                     QWidget *parent)
    : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto *root = new QHBoxLayout(this);
    root->setContentsMargins(0, 6, 0, 6);
    root->setSpacing(12);

    root->addStretch();

    auto *col = new QVBoxLayout();
    col->setSpacing(4);
    col->setAlignment(Qt::AlignRight);

    auto *bubble = new QFrame();
    bubble->setObjectName(QStringLiteral("userBubble"));
    bubble->setMinimumWidth(0);
    bubble->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Preferred);
    bubble->setStyleSheet(QStringLiteral(
        "QFrame { background:%1; border-radius:16px; }")
        .arg(Theme::UserBubble));
    auto *bLay = new QVBoxLayout(bubble);
    bLay->setContentsMargins(14, 10, 14, 10);
    bLay->setSpacing(8);
    const int maxBubbleContentWidth = 760;

    for (const auto &att : attachments)
    {
        if (att.kind == ChatAttachment::ImageFile && !att.image.isNull())
        {
            auto *imgLbl = new QLabel();
            QPixmap pm = QPixmap::fromImage(att.image);
            if (pm.width() > 280 || pm.height() > 180)
                pm = pm.scaled(280, 180, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            imgLbl->setPixmap(pm);
            imgLbl->setStyleSheet(
                "background:transparent; border:1px solid rgba(255,255,255,0.18); "
                "border-radius:10px; padding:2px;");
            bLay->addWidget(imgLbl);
        }
        else if (att.kind == ChatAttachment::TextFile)
        {
            auto *fileLbl = new QLabel(QStringLiteral("📄 ") + att.fileName);
            fileLbl->setWordWrap(true);
            fileLbl->setMinimumWidth(0);
            fileLbl->setMaximumWidth(maxBubbleContentWidth);
            fileLbl->setStyleSheet(
                "background:rgba(0,0,0,0.25); color:#F0F2F8; border-radius:8px; "
                "padding:4px 10px; font-size:12px;");
            bLay->addWidget(fileLbl);
        }
    }

    if (!text.trimmed().isEmpty())
    {
        auto *lbl = new WrappingTextBrowser();
        lbl->setTextInteractionFlags(Qt::TextSelectableByMouse);
        QSettings settings(QStringLiteral("SkvizyGPT"), QStringLiteral("SkvizyGPT"));
        const int px = qBound(12, settings.value(QStringLiteral("ui/fontSize"), 15).toInt(), 24);
        lbl->setStyleSheet(QStringLiteral(
            "color:#FFFFFF; font-size:%1px; background:transparent; border:none;").arg(px));
        lbl->ensurePolished();

        // Shift+Enter newlines in the user's message are preserved as <br/>.
        lbl->setRichText(markdownToHtml(text, /*preserveNewlines=*/true));

        lbl->setMinimumWidth(0);
        lbl->setMaximumWidth(maxBubbleContentWidth);
        lbl->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);

        bLay->addWidget(lbl);
        bubble->setMaximumWidth(maxBubbleContentWidth + 28);
    }

    auto *timeLbl = new QLabel(timeStr);
    timeLbl->setAlignment(Qt::AlignRight);
    timeLbl->setStyleSheet("color:#707585; font-size:11px; background:transparent;");

    col->addWidget(bubble, 0, Qt::AlignRight);
    col->addWidget(timeLbl, 0, Qt::AlignRight);
    root->addLayout(col);

    auto *avatar = new QLabel();
    avatar->setFixedSize(36, 36);
    avatar->setAlignment(Qt::AlignCenter);
    avatar->setStyleSheet("background:#151720; border:1px solid #252938; border-radius:18px;");
    avatar->setPixmap(IconFactory::user(20, QColor("#A0A6B8")));
    root->addWidget(avatar, 0, Qt::AlignTop);
}
