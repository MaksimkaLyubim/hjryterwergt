#include "markdown/MarkdownRenderer.h"
#include <QStringList>
#include <QRegularExpression>

static QString escapeHtml(const QString &s)
{
    QString out = s;
    out.replace("&", "&amp;");
    out.replace("<", "&lt;");
    out.replace(">", "&gt;");
    out.replace("\"", "&quot;");
    out.replace("'", "&#39;");
    return out;
}

static QString sanitizeUrl(const QString &url)
{
    const QString trimmed = url.trimmed();
    const QString lower = trimmed.toLower();
    if (lower.startsWith("http://") || lower.startsWith("https://") ||
        lower.startsWith("mailto:") || lower.startsWith("ftp://"))
    {
        return escapeHtml(trimmed);
    }
    return QString(); // javascript:, data:, file:, relative — не пропускаем
}

static QString formatInline(QString text)
{
    QStringList codeHtml;
    QRegularExpression codeRe("`([^`]+)`");
    int idx = 0;

    while (true)
    {
        auto m = codeRe.match(text);
        if (!m.hasMatch())
            break;
        QString escaped = escapeHtml(m.captured(1));
        QString html = QString(
                           "<span style=\"background-color:#232736; color:#E5C07B; "
                           "font-family:Consolas,monospace; font-size:12.5px;\">&nbsp;%1&nbsp;</span>")
                           .arg(escaped);
        QString token = QString("@@CODE%1@@").arg(idx++);
        codeHtml.append(html);
        text.replace(m.capturedStart(), m.capturedLength(), token);
    }

    // Ссылки — до общего escape, потому что нам нужны оригинальные "[]" и "()"
    QRegularExpression linkRe("\\[([^\\]]+)\\]\\(([^)]+)\\)");
    QStringList linkHtml;
    QStringList linkOrig;
    {
        QRegularExpressionMatchIterator it = linkRe.globalMatch(text);
        while (it.hasNext())
        {
            auto m = it.next();
            linkOrig.append(m.captured(0));
            const QString label = escapeHtml(m.captured(1));
            const QString url = sanitizeUrl(m.captured(2));
            if (url.isEmpty())
            {
                linkHtml.append(label); // unsafe URL — оставить только текст
            }
            else
            {
                linkHtml.append(QStringLiteral(
                                    "<a href=\"%1\" style=\"color:#7C4DFF; text-decoration:none;\">%2</a>")
                                    .arg(url, label));
            }
        }
        for (int i = 0; i < linkOrig.size(); ++i)
        {
            text.replace(linkOrig[i], QString("@@LINK%1@@").arg(i));
        }
    }

    text = escapeHtml(text);

    text.replace(QRegularExpression("\\*\\*([^*]+)\\*\\*"), "<b>\\1</b>");
    text.replace(QRegularExpression("__([^_]+)__"), "<b>\\1</b>");
    text.replace(QRegularExpression("(?<!\\*)\\*([^*\\n]+)\\*(?!\\*)"), "<i>\\1</i>");
    text.replace(QRegularExpression("~~([^~]+)~~"), "<s>\\1</s>");

    for (int i = 0; i < linkOrig.size(); ++i)
    {
        text.replace(QString("@@LINK%1@@").arg(i), linkHtml[i]);
    }
    for (int i = 0; i < codeHtml.size(); ++i)
    {
        text.replace(QString("@@CODE%1@@").arg(i), codeHtml[i]);
    }
    return text;
}

QString markdownToHtml(const QString &md, bool preserveNewlines)
{
    QStringList lines = md.split('\n');
    QString html;
    bool inUl = false;
    bool inOl = false;
    QStringList paragraphLines;
    auto tableCells = [](const QString &line)
    {
        QString row = line.trimmed();
        if (row.startsWith(QLatin1Char('|')))
            row.remove(0, 1);
        if (row.endsWith(QLatin1Char('|')))
            row.chop(1);

        QStringList cells;
        QString cell;
        bool inCode = false;
        for (int i = 0; i < row.size(); ++i)
        {
            const QChar ch = row[i];
            if (ch == QLatin1Char('`'))
                inCode = !inCode;
            if (ch == QLatin1Char('|') && !inCode)
            {
                cells.append(cell.trimmed());
                cell.clear();
            }
            else
            {
                cell += ch;
            }
        }
        cells.append(cell.trimmed());
        return cells;
    };
    auto isTableSeparator = [](const QStringList &cells)
    {
        if (cells.isEmpty())
            return false;
        const QRegularExpression separator(QStringLiteral("^:?-{3,}:?$"));
        for (const QString &cell : cells)
        {
            if (!separator.match(cell.trimmed()).hasMatch())
                return false;
        }
        return true;
    };

    auto closeList = [&]()
    {
        if (inUl)
        {
            html += "</ul>";
            inUl = false;
        }
        if (inOl)
        {
            html += "</ol>";
            inOl = false;
        }
    };

    auto flushParagraph = [&]()
    {
        if (!paragraphLines.isEmpty())
        {
            QString paragraph;
            for (int i = 0; i < paragraphLines.size(); ++i)
            {
                QString line = paragraphLines[i];
                const bool hardBreak = line.endsWith(QStringLiteral("  ")) ||
                                       line.endsWith(QLatin1Char('\\'));
                if (line.endsWith(QLatin1Char('\\')))
                    line.chop(1);
                else
                    line = line.trimmed();

                paragraph += formatInline(line);
                if (i + 1 < paragraphLines.size())
                {
                    // В user-message сохраняем исходные переносы.
                    // Для ответа модели одиночный \n — обычный пробел (стандартный markdown).
                    if (hardBreak || preserveNewlines)
                        paragraph += QStringLiteral("<br/>");
                    else
                        paragraph += QStringLiteral(" ");
                }
            }
            // margin-bottom: 2px вместо 5px — убирает визуальные «дырки»
            // между короткими параграфами (это и выглядело как <br> после 3-4 слов).
            html += "<p style=\"margin-top:0px; margin-bottom:2px;\">" +
                    paragraph + "</p>";
            paragraphLines.clear();
        }
    };

    for (int i = 0; i < lines.size(); ++i)
    {
        QString raw = lines[i];
        if (raw.endsWith(QLatin1Char('\r')))
            raw.chop(1);
        QString trimmed = raw.trimmed();

        if (trimmed.isEmpty())
        {
            flushParagraph();
            closeList();
            continue;
        }

        if (trimmed == "---" || trimmed == "***" || trimmed == "___")
        {
            flushParagraph();
            closeList();
            html += "<hr style=\"border:none; border-top:1px solid #30363D; margin:8px 0;\"/>";
            continue;
        }

        if (i + 1 < lines.size() && trimmed.contains(QLatin1Char('|')))
        {
            const QStringList headers = tableCells(raw);
            const QStringList separators = tableCells(lines[i + 1]);
            if (headers.size() > 1 && headers.size() == separators.size() &&
                isTableSeparator(separators))
            {
                flushParagraph();
                closeList();
                html += QStringLiteral(
                    "<table style=\"border-collapse:collapse; margin:6px 0;\">"
                    "<thead><tr>");
                for (const QString &header : headers)
                    html += QStringLiteral(
                                "<th style=\"border:1px solid #34394A; padding:5px 8px; "
                                "background:#1A1D28; text-align:left;\">") +
                            formatInline(header) + QStringLiteral("</th>");
                html += QStringLiteral("</tr></thead><tbody>");
                i += 2;
                while (i < lines.size() && lines[i].trimmed().contains(QLatin1Char('|')))
                {
                    const QStringList cells = tableCells(lines[i]);
                    html += QStringLiteral("<tr>");
                    for (int column = 0; column < headers.size(); ++column)
                    {
                        const QString cell = column < cells.size() ? cells[column] : QString();
                        html += QStringLiteral(
                                    "<td style=\"border:1px solid #34394A; padding:5px 8px;\">") +
                                formatInline(cell) + QStringLiteral("</td>");
                    }
                    html += QStringLiteral("</tr>");
                    ++i;
                }
                html += QStringLiteral("</tbody></table>");
                --i;
                continue;
            }
        }

        QRegularExpression headRe("^(#{1,3})\\s+(.*)$");
        auto hm = headRe.match(trimmed);
        if (hm.hasMatch())
        {
            flushParagraph();
            closeList();
            int level = hm.captured(1).length();
            QString htext = formatInline(hm.captured(2));
            if (level == 1)
                html += "<div style=\"font-size:16px; font-weight:700; color:#FFFFFF; margin:4px 0 6px 0;\">" + htext + "</div>";
            else if (level == 2)
                html += "<div style=\"font-size:15px; font-weight:700; color:#F0F2F8; margin:4px 0 5px 0;\">" + htext + "</div>";
            else
                html += "<div style=\"font-size:14px; font-weight:600; color:#E6E8EF; margin:3px 0 4px 0;\">" + htext + "</div>";
            continue;
        }

        if (trimmed.startsWith("> "))
        {
            flushParagraph();
            closeList();
            QString qtext = formatInline(trimmed.mid(2));
            html += "<div style=\"border-left:3px solid #7C4DFF; padding-left:10px; "
                    "margin:4px 0 6px 0; color:#B8BDCC;\">" +
                    qtext + "</div>";
            continue;
        }

        QRegularExpression ulRe("^[-*+]\\s+(.*)$");
        auto um = ulRe.match(trimmed);
        if (um.hasMatch())
        {
            flushParagraph();
            if (inOl)
            {
                html += "</ol>";
                inOl = false;
            }
            if (!inUl)
            {
                html += "<ul style=\"margin-top:3px; margin-bottom:6px; -qt-list-indent:1;\">";
                inUl = true;
            }
            html += "<li style=\"margin-top:1px; margin-bottom:2px;\">" +
                    formatInline(um.captured(1)) + "</li>";
            continue;
        }

        QRegularExpression olRe("^(\\d+)\\.\\s+(.*)$");
        auto om = olRe.match(trimmed);
        if (om.hasMatch())
        {
            flushParagraph();
            if (inUl)
            {
                html += "</ul>";
                inUl = false;
            }
            if (!inOl)
            {
                html += "<ol style=\"margin-top:3px; margin-bottom:6px; -qt-list-indent:1;\">";
                inOl = true;
            }
            html += "<li style=\"margin-top:1px; margin-bottom:2px;\">" +
                    formatInline(om.captured(2)) + "</li>";
            continue;
        }

        closeList();
        paragraphLines.append(raw);
    }

    flushParagraph();
    closeList();
    return html;
}
