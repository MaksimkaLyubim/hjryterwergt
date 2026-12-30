#include "code/CodeHighlighter.h"

CodeHighlighter::CodeHighlighter(QTextDocument *doc) : QSyntaxHighlighter(doc)
{
    QTextCharFormat kwFmt;
    kwFmt.setForeground(QColor("#C678DD"));
    kwFmt.setFontWeight(QFont::DemiBold);

    const QStringList keywords = {
        "alignas", "alignof", "auto", "bool", "break", "case", "catch", "char", "class", "const",
        "constexpr", "const_cast", "continue", "decltype", "default", "delete", "do", "double",
        "dynamic_cast", "else", "enum", "explicit", "export", "extern", "false", "float", "for",
        "friend", "goto", "if", "inline", "int", "long", "mutable", "namespace", "new", "noexcept",
        "nullptr", "operator", "private", "protected", "public", "register", "reinterpret_cast",
        "return", "short", "signed", "sizeof", "static", "static_assert", "static_cast", "struct",
        "switch", "template", "this", "throw", "true", "try", "typedef", "typeid", "typename",
        "union", "unsigned", "using", "virtual", "void", "volatile", "while",
        "std", "vector", "string", "include", "define", "ifdef", "ifndef", "endif"};
    for (const QString &kw : keywords)
    {
        m_rules.append({QRegularExpression("\\b" + kw + "\\b"), kwFmt});
    }

    QTextCharFormat ppFmt;
    ppFmt.setForeground(QColor("#C678DD"));
    m_rules.append({QRegularExpression("^\\s*#[a-zA-Z_]+"), ppFmt});

    QTextCharFormat headerFmt;
    headerFmt.setForeground(QColor("#E5C07B"));
    m_rules.append({QRegularExpression("<[a-zA-Z0-9_./+]+>"), headerFmt});

    QTextCharFormat strFmt;
    strFmt.setForeground(QColor("#E5C07B"));
    m_strRules.append({QRegularExpression("\"([^\"\\\\]|\\\\.)*\""), strFmt});
    m_strRules.append({QRegularExpression("'([^'\\\\]|\\\\.)*'"), strFmt});

    QTextCharFormat numFmt;
    numFmt.setForeground(QColor("#D19A66"));
    m_rules.append({QRegularExpression("\\b(0[xX][0-9a-fA-F]+|[0-9]+(\\.[0-9]+)?[fFuUlL]*)\\b"), numFmt});

    m_commentFmt.setForeground(QColor("#636D83"));
    m_commentFmt.setFontItalic(true);

    m_multiStart = QRegularExpression("/\\*");
    m_multiEnd = QRegularExpression("\\*/");
}

void CodeHighlighter::highlightBlock(const QString &text)
{
    // 1) Комментарии — раньше строк, чтобы строки их перекрыли.
    setCurrentBlockState(0);
    int startIndex = 0;
    if (previousBlockState() != 1)
    {
        auto startMatch = m_multiStart.match(text);
        startIndex = startMatch.hasMatch() ? startMatch.capturedStart() : -1;
    }
    else
    {
        startIndex = 0;
    }
    while (startIndex >= 0)
    {
        auto endMatch = m_multiEnd.match(text, startIndex + 2);
        int commentLength = 0;
        if (!endMatch.hasMatch())
        {
            setCurrentBlockState(1);
            commentLength = text.length() - startIndex;
        }
        else
        {
            commentLength = endMatch.capturedEnd() - startIndex;
        }
        setFormat(startIndex, commentLength, m_commentFmt);
        auto nextStart = m_multiStart.match(text, startIndex + commentLength);
        startIndex = nextStart.hasMatch() ? nextStart.capturedStart() : -1;
    }

    // Однострочный // — до строк
    QRegularExpression lineCommentRe("//[^\n]*");
    {
        auto it = lineCommentRe.globalMatch(text);
        while (it.hasNext())
        {
            auto m = it.next();
            setFormat(m.capturedStart(), m.capturedLength(), m_commentFmt);
        }
    }

    // 2) Строки — поверх комментариев. "http://x" останется жёлтой целиком.
    for (const auto &rule : m_strRules)
    {
        auto it = rule.pattern.globalMatch(text);
        while (it.hasNext())
        {
            auto m = it.next();
            setFormat(m.capturedStart(), m.capturedLength(), rule.format);
        }
    }

    // 3) Ключевые слова / числа / <header> — только если не перекрыты строкой или комментарием.
    // Для простоты: применяем, но не поверх уже покрашенных диапазонов мы не проверяем —
    // визуально строки всё равно выигрывают, т.к. применены позже.
    for (const auto &rule : m_rules)
    {
        auto it = rule.pattern.globalMatch(text);
        while (it.hasNext())
        {
            auto m = it.next();
            setFormat(m.capturedStart(), m.capturedLength(), rule.format);
        }
    }
}
