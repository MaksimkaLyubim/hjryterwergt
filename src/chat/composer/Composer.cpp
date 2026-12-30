#include "Composer.h"
#include "app/Theme.h"

#include <QFont>
#include <QFontMetrics>
#include <QKeyEvent>
#include <QResizeEvent>
#include <QWheelEvent>
#include <QMimeData>
#include <QUrl>
#include <QTextDocument>
#include <QTextOption>
#include <QSettings>
#include <QTextBlock>
#include <QTextBlockFormat>
#include <QTextCursor>
#include <QTextLayout>
#include <QAbstractTextDocumentLayout>
#include <QVariant>
#include <QPainter>
#include <QPaintEvent>
#include <QPalette>
#include <QScrollBar>
#include <QLinearGradient>
#include <QtMath>

namespace
{
    constexpr int kMinH = 34;  // 24 + 10 padding — чуть компактнее
    constexpr int kMaxH = 200; // 190 (HTML max-height) + 10 padding
    constexpr int kPaddingTop = 3;
    constexpr int kPaddingBot = 7;
    constexpr int kPaddingV = kPaddingTop + kPaddingBot;
    constexpr int kFadeHeight = 58;
    constexpr qreal kLineMult = 1.55; // HTML line-height
}

Composer::Composer(QWidget *parent) : QPlainTextEdit(parent)
{
    setPlaceholderText(QStringLiteral("Напиши сообщение..."));
    setObjectName(QStringLiteral("composerInput"));

    // Keep composer typography in sync with the saved chat message size.
    QSettings s(QStringLiteral("SkvizyGPT"), QStringLiteral("SkvizyGPT"));
    const int px = qBound(12, s.value(QStringLiteral("ui/fontSize"), 15).toInt(), 24);
    QFont f;
    f.setFamilies({QStringLiteral("Inter"),
                   QStringLiteral("Segoe UI"),
                   QStringLiteral("Arial")});
    f.setPixelSize(px);
    f.setWeight(QFont::Normal);
    f.setStyleStrategy(QFont::PreferAntialias);
    setFont(f);
    document()->setDefaultFont(f);

    setFrameShape(QFrame::NoFrame);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);

    // padding: 3px 2px 7px 2px — как в HTML textarea
    setViewportMargins(2, kPaddingTop, 2, kPaddingBot);
    document()->setDocumentMargin(0);

    // HTML textarea::placeholder { color:#999; }
    QPalette pal = palette();
    pal.setColor(QPalette::PlaceholderText, QColor("#999999"));
    setPalette(pal);

    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setStyleSheet(QStringLiteral(
        "QPlainTextEdit { background:%1; color:%2; border:none; "
        "selection-background-color:%3; }")
        .arg(Theme::BgInput, Theme::TextPrimary, Theme::BgHover));

    connect(this, &QPlainTextEdit::textChanged, this, [this]()
            {
        if (m_formatting) return;
        applyDocumentFormatting();
        updateHeight();
        ensureCursorVisible();
        if (onTextChanged) onTextChanged(); });

    connect(verticalScrollBar(), &QScrollBar::valueChanged, this, [this](int)
            {
        updateFade();
        viewport()->update(); });

    applyDocumentFormatting();
    updateHeight();
}

void Composer::applyDocumentFormatting()
{
    if (m_formatting)
        return;
    m_formatting = true;

    const int px = font().pixelSize();
    const QFontMetrics fm(font());
    const int lineH = qMax(1, qRound(px > 0 ? px * kLineMult : fm.lineSpacing() * 1.25));

    QTextBlockFormat fmt;
    fmt.setLineHeight(lineH, QTextBlockFormat::FixedHeight);

    for (QTextBlock b = document()->begin(); b.isValid(); b = b.next())
    {
        const QTextBlockFormat bf = b.blockFormat();
        if (bf.lineHeightType() == QTextBlockFormat::FixedHeight &&
            qRound(bf.lineHeight()) == lineH)
            continue;
        QTextCursor c(b);
        c.setBlockFormat(fmt);
    }

    m_formatting = false;
}

void Composer::updateHeight()
{
    if (m_inHeightUpdate)
        return;
    m_inHeightUpdate = true;

    const int vpW = viewport()->width();
    if (vpW > 0)
        document()->setTextWidth(vpW);

    const QAbstractTextDocumentLayout *docLayout = document()->documentLayout();
    const QFontMetrics fm(font());
    const int px = font().pixelSize();
    const int lineH = qMax(1, qRound(px > 0 ? px * kLineMult : fm.lineSpacing() * 1.25));

    // Синхронный расчёт высоты: blockBoundingRect() вызывает ensureBlockLayout(),
    // который прямо сейчас вычисляет layout блока (с учётом FixedHeight 23px).
    int contentH = lineH;
    if (docLayout)
    {
        int bounds = 0;
        int lines = 0;
        for (QTextBlock b = document()->begin(); b.isValid(); b = b.next())
        {
            QTextLayout *l = b.layout();
            lines += l ? qMax(1, l->lineCount()) : 1;
            const QRectF r = docLayout->blockBoundingRect(b);
            bounds += (r.height() > 0) ? qCeil(r.height()) : lineH;
        }
        contentH = qMax(bounds,
                        qMax(lines * lineH,
                             qCeil(document()->size().height())));
    }

    const int targetH = qBound(kMinH, contentH + kPaddingV, kMaxH);
    if (height() != targetH)
        setFixedHeight(targetH);

    m_inHeightUpdate = false;
}

void Composer::updateFade()
{
    const bool shouldFade = verticalScrollBar()->value() > 3;
    if (m_fadeEnabled != shouldFade)
    {
        m_fadeEnabled = shouldFade;
        viewport()->update();
    }
}

void Composer::paintEvent(QPaintEvent *e)
{
    QPlainTextEdit::paintEvent(e);
    if (!m_fadeEnabled)
        return;

    // HTML mask: transparent 0, rgba(0,0,0,.16) 12px, #000 58px
    // → overlay: 255 bg at 0, 214 bg at 12px, 0 at 58px
    QPainter p(viewport());
    p.setRenderHint(QPainter::Antialiasing, false);

    const QColor bg(0x2f, 0x2f, 0x2f);
    QColor c0 = bg;
    c0.setAlpha(255);
    QColor c1 = bg;
    c1.setAlpha(214);
    QColor c2 = bg;
    c2.setAlpha(0);

    QLinearGradient grad(0, 0, 0, kFadeHeight);
    grad.setColorAt(0.0, c0);
    grad.setColorAt(12.0 / kFadeHeight, c1);
    grad.setColorAt(1.0, c2);

    p.fillRect(QRect(0, 0, viewport()->width(), kFadeHeight), grad);
}

void Composer::keyPressEvent(QKeyEvent *e)
{
    const bool isEnter =
        (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter);
    const bool hasMod =
        (e->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier)) != 0;

    // ТЗ п.6.4: Enter — отправить; Ctrl+Enter — новая строка.
    if (isEnter && !hasMod)
    {
        if (onSend)
            onSend();
        e->accept();
        return;
    }

    if (isEnter && hasMod)
    {
        insertPlainText(QStringLiteral("\n"));
        ensureCursorVisible();
        e->accept();
        return;
    }

    QPlainTextEdit::keyPressEvent(e);
}

void Composer::resizeEvent(QResizeEvent *e)
{
    QPlainTextEdit::resizeEvent(e);
    updateHeight();
    ensureCursorVisible();
}

void Composer::wheelEvent(QWheelEvent *e)
{
    QScrollBar *sb = verticalScrollBar();
    const int sbMax = sb ? sb->maximum() : 0;
    const int sbVal = sb ? sb->value() : 0;

    if (sbMax <= 0)
    {
        e->ignore();
        return;
    }

    const QPoint px = e->pixelDelta();
    const QPoint ang = e->angleDelta();
    int delta = 0;
    if (!px.isNull())
        delta = px.y();
    else if (ang.y() != 0)
        delta = ang.y() / 2;

    if (delta == 0)
    {
        e->ignore();
        return;
    }

    const int target = sbVal - delta;
    if (target >= 0 && target <= sbMax)
    {
        sb->setValue(target);
        e->accept();
        return;
    }

    sb->setValue(qBound(0, target, sbMax));
    e->ignore();
}

bool Composer::canInsertFromMimeData(const QMimeData *source) const
{
    if (!source)
        return false;
    if (source->hasImage() || source->hasUrls())
        return true;
    return QPlainTextEdit::canInsertFromMimeData(source);
}

void Composer::insertFromMimeData(const QMimeData *source)
{
    if (!source)
        return;

    if (source->hasImage())
    {
        QImage img = qvariant_cast<QImage>(source->imageData());
        if (!img.isNull())
        {
            if (onImagePasted)
                onImagePasted(img);
            return;
        }
    }

    if (source->hasUrls())
    {
        QStringList files;
        for (const QUrl &u : source->urls())
            if (u.isLocalFile())
                files << u.toLocalFile();
        if (!files.isEmpty())
        {
            if (onFilesPasted)
                onFilesPasted(files);
            return;
        }
    }

    QPlainTextEdit::insertFromMimeData(source);
}
