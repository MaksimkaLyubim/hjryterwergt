#include "CodeBlockWidget.h"
#include "code/CodeHighlighter.h"
#include "util/IconFactory.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QTextCursor>
#include <QTextDocument>
#include <QFontMetrics>
#include <QSizePolicy>
#include <QApplication>
#include <QClipboard>
#include <QTimer>
#include <QWheelEvent>
#include <QScrollBar>
#include <QLabel>

namespace
{

    // Plain-text editor that passes wheel events to its parent when
    // scrolled to the edges — so the outer chat scroll still works.
    class CodeTextEdit : public QPlainTextEdit
    {
    public:
        explicit CodeTextEdit(QWidget *parent = nullptr) : QPlainTextEdit(parent)
        {
            setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
            setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        }

    protected:
        void wheelEvent(QWheelEvent *e) override
        {
            int delta = e->angleDelta().y();
            QScrollBar *sb = verticalScrollBar();
            const bool atTop = sb->value() == sb->minimum();
            const bool atBottom = sb->value() == sb->maximum();
            if ((delta > 0 && atTop) || (delta < 0 && atBottom))
            {
                e->ignore();
                return;
            }
            sb->setValue(sb->value() - delta / 2);
            e->accept();
        }
    };

} // namespace

CodeBlockWidget::CodeBlockWidget(const QString &lang, QWidget *parent) : QFrame(parent)
{
    setMinimumWidth(0);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    setObjectName("codeBlock");
    setStyleSheet(
        "QFrame#codeBlock { background:#111219; border:1px solid #232736; border-radius:10px; }");

    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(0);

    auto *header = new QFrame();
    header->setStyleSheet(
        "background:#151720; border-top-left-radius:9px; border-top-right-radius:9px; "
        "border-bottom:1px solid #232736;");
    auto *hLay = new QHBoxLayout(header);
    hLay->setContentsMargins(12, 5, 8, 5);

    auto *langLbl = new QLabel(lang.isEmpty() ? QStringLiteral("code") : lang);
    langLbl->setStyleSheet(
        "color:#A78BFA; font-family:Consolas; font-size:12px; font-weight:bold; "
        "background:transparent; border:none;");

    m_copyBtn = new QPushButton(QStringLiteral("  Copy"));
    m_copyBtn->setIcon(QIcon(IconFactory::copyIcon(14, QColor("#9CA3AF"))));
    m_copyBtn->setCursor(Qt::PointingHandCursor);
    m_copyBtn->setStyleSheet(
        "QPushButton { background:transparent; color:#9CA3AF; border:none; padding:2px 6px; font-size:12px; }"
        "QPushButton:hover { color:#FFFFFF; }");

    hLay->addWidget(langLbl);
    hLay->addStretch();
    hLay->addWidget(m_copyBtn);

    auto *edit = new CodeTextEdit();
    edit->setReadOnly(true);
    edit->setMinimumWidth(0);
    edit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    edit->setLineWrapMode(QPlainTextEdit::NoWrap);
    edit->setFont(QFont("Consolas", 10));
    edit->setFrameShape(QFrame::NoFrame);
    edit->document()->setDocumentMargin(4);
    edit->setStyleSheet(
        "QPlainTextEdit { background:#111219; color:#E6EDF3; border:none; "
        "border-left:2px solid #3A3F55; padding:8px 10px; "
        "border-bottom-left-radius:9px; border-bottom-right-radius:9px; "
        "selection-background-color:#3B425A; }");
    edit->setFixedHeight(38);

    m_edit = edit;
    m_highlighter = new CodeHighlighter(m_edit->document());

    lay->addWidget(header);
    lay->addWidget(m_edit);

    connect(m_copyBtn, &QPushButton::clicked, this, [this]()
            {
        QApplication::clipboard()->setText(m_edit->toPlainText());
        m_copyBtn->setText(QStringLiteral("  Copied"));
        m_copyBtn->setIcon(QIcon(IconFactory::checkIcon(14, QColor("#22C55E"))));
        QTimer::singleShot(1500, m_copyBtn, [this]()
        {
            m_copyBtn->setText(QStringLiteral("  Copy"));
            m_copyBtn->setIcon(QIcon(IconFactory::copyIcon(14, QColor("#9CA3AF"))));
        }); });
}

void CodeBlockWidget::appendText(const QString &text)
{
    if (text.isEmpty())
        return;
    QTextCursor cur(m_edit->document());
    cur.movePosition(QTextCursor::End);
    cur.insertText(text);
    adjustHeight();
}

void CodeBlockWidget::adjustHeight()
{
    int lines = qMax(1, m_edit->document()->blockCount());
    if (lines == m_lastLines)
        return;
    m_lastLines = lines;
    int lineH = QFontMetrics(m_edit->font()).lineSpacing();
    int h = lines * lineH + 22;
    const int maxH = 420;
    m_edit->setFixedHeight(qBound(38, h, maxH));
}
