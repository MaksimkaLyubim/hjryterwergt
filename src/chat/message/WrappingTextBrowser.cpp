#include "WrappingTextBrowser.h"

#include <QTextOption>
#include <QTextDocument>
#include <QAbstractTextDocumentLayout>
#include <QTimer>
#include <QtMath>

WrappingTextBrowser::WrappingTextBrowser(QWidget *parent)
    : QTextBrowser(parent)
{
    setFrameShape(QFrame::NoFrame);
    setOpenExternalLinks(false);
    setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::LinksAccessibleByMouse);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    // Fixed: чтобы layout строго использовал наш sizeHint() override
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    setMinimumHeight(1);

    QTextOption option = document()->defaultTextOption();
    option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    document()->setDefaultTextOption(option);
    document()->setDocumentMargin(0);
}

QSize WrappingTextBrowser::sizeHint() const
{
    return QSize(m_targetW, m_targetH);
}

QSize WrappingTextBrowser::minimumSizeHint() const
{
    return QSize(m_targetW, m_targetH);
}

void WrappingTextBrowser::setRichText(const QString &html)
{
    m_lastHtml = html;
    recomputeSize();
}

void WrappingTextBrowser::setMaxContentWidth(int maxW)
{
    maxW = qBound(200, maxW, 760);
    if (m_maxContentWidth == maxW)
        return;
    m_maxContentWidth = maxW;
    if (!m_lastHtml.isEmpty())
        recomputeSize();
}

void WrappingTextBrowser::recomputeSize()
{
    setUpdatesEnabled(false);

    setHtml(m_lastHtml);

    QAbstractTextDocumentLayout *dl = document()->documentLayout();
    if (!dl)
    {
        setUpdatesEnabled(true);
        return;
    }

    // 1. КРИТИЧНО: setTextWidth(-1) — "unwrapped mode".
    //    После этого idealWidth() возвращает реальную ширину самой длинной
    //    строки без переносов (а не ширину области документа 100000, как было).
    document()->setTextWidth(-1);
    const int idealW = qCeil(document()->idealWidth());

    // 2. Клампим: min 40 (совсем короткие «а»), max = m_maxContentWidth
    //    (динамический — из ChatPage::resizeEvent по ширине окна).
    const int minW = 40;
    const int targetW = qBound(minW, idealW + 4, m_maxContentWidth);

    // 3. Финальная ширина = targetW → измеряем высоту (с переносами)
    document()->setTextWidth(targetW);
    const QSizeF wrapped = dl->documentSize();
    const int targetH = qMax(1, qCeil(wrapped.height()) + 2);

    m_targetW = targetW;
    m_targetH = targetH;

    // 4. Жёстко фиксируем размер (иначе QTextBrowser перезатрёт через viewport)
    setFixedSize(targetW, targetH);
    updateGeometry();

    setUpdatesEnabled(true);
}

void WrappingTextBrowser::resizeEvent(QResizeEvent *event)
{
    QTextBrowser::resizeEvent(event);
    // Если viewport != m_targetW — значит layout навязал другой размер.
    // Пересчитываем, чтобы вернуть наш.
    if (width() != m_targetW || height() != m_targetH)
    {
        if (width() > 0)
            document()->setTextWidth(width());
    }
}

void WrappingTextBrowser::showEvent(QShowEvent *event)
{
    QTextBrowser::showEvent(event);
    if (!m_lastHtml.isEmpty())
        recomputeSize();
}
