#pragma once
#include <QFrame>
#include <QPlainTextEdit>
#include <QPushButton>

class CodeHighlighter;

class CodeBlockWidget : public QFrame
{
public:
    explicit CodeBlockWidget(const QString &lang, QWidget *parent = nullptr);
    void appendText(const QString &text);

private:
    void adjustHeight();
    QPlainTextEdit *m_edit = nullptr;
    QPushButton *m_copyBtn = nullptr;
    CodeHighlighter *m_highlighter = nullptr;
    int m_lastLines = 0;
};
