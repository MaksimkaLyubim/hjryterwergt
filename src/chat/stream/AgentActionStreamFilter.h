#pragma once

#include <QString>
#include <QJsonObject>
#include <QJsonDocument>
#include <QtGlobal>

// Keeps the private tool-call envelope out of the visible assistant stream.
// The envelope may be split across arbitrary inference chunks.
class AgentActionStreamFilter final
{
public:
    void reset()
    {
        m_buffer.clear();
        m_actionJson.clear();
        m_inside = false;
        m_sawActionBlock = false;
    }

    QString push(const QString &chunk)
    {
        m_buffer += chunk;
        return drain(false);
    }

    QString finish()
    {
        const QString visible = drain(true);
        // An incomplete tool envelope is intentionally discarded, never shown as prose.
        if (m_inside) m_buffer.clear();
        return visible;
    }

    bool sawActionBlock() const { return m_sawActionBlock; }

    QJsonObject takeActions()
    {
        const QByteArray bytes = m_actionJson.toUtf8();
        m_actionJson.clear();
        const QJsonDocument doc = QJsonDocument::fromJson(bytes);
        return doc.isObject() ? doc.object() : QJsonObject();
    }

private:
    static qsizetype partialSuffix(const QString &text, const QString &marker)
    {
        const qsizetype maxLen = qMin(text.size(), marker.size() - 1);
        for (qsizetype n = maxLen; n > 0; --n)
            if (text.endsWith(marker.left(n))) return n;
        return 0;
    }

    QString drain(bool final)
    {
        static const QString open = QStringLiteral("<skvizy_agent_actions>");
        static const QString close = QStringLiteral("</skvizy_agent_actions>");
        QString visible;
        while (!m_buffer.isEmpty()) {
            if (m_inside) {
                const qsizetype end = m_buffer.indexOf(close);
                if (end < 0) {
                    if (final) m_buffer.clear();
                    break;
                }
                m_actionJson = m_buffer.left(end).trimmed();
                m_sawActionBlock = true;
                m_buffer.remove(0, end + close.size());
                m_inside = false;
                continue;
            }
            const qsizetype start = m_buffer.indexOf(open);
            if (start >= 0) {
                visible += m_buffer.left(start);
                m_buffer.remove(0, start + open.size());
                m_inside = true;
                continue;
            }
            if (final) {
                visible += m_buffer;
                m_buffer.clear();
                break;
            }
            const qsizetype keep = partialSuffix(m_buffer, open);
            const qsizetype emitCount = m_buffer.size() - keep;
            if (emitCount > 0) {
                visible += m_buffer.left(emitCount);
                m_buffer.remove(0, emitCount);
            }
            break;
        }
        return visible;
    }

    QString m_buffer;
    QString m_actionJson;
    bool m_inside = false;
    bool m_sawActionBlock = false;
};
