#pragma once

#include <QString>
#include <QtGlobal>

// Removes Qwen-style reasoning blocks from the user-visible stream.
// Markers may arrive split across arbitrary token boundaries.
class ReasoningStreamFilter final
{
public:
    void reset()
    {
        m_buffer.clear();
        m_insideReasoning = false;
    }

    QString push(const QString &chunk)
    {
        m_buffer += chunk;
        return drain(false);
    }

    QString finish()
    {
        return drain(true);
    }

private:
    static qsizetype partialMarkerSuffixLength(const QString &text, const QString &marker)
    {
        const qsizetype maxLength = qMin(text.size(), marker.size() - 1);
        for (qsizetype length = maxLength; length > 0; --length) {
            if (text.endsWith(marker.left(length)))
                return length;
        }
        return 0;
    }

    QString drain(bool final)
    {
        static const QString openMarker = QStringLiteral("<think>");
        static const QString closeMarker = QStringLiteral("</think>");
        QString visible;

        while (!m_buffer.isEmpty()) {
            if (m_insideReasoning) {
                const qsizetype closeAt = m_buffer.indexOf(closeMarker);
                if (closeAt >= 0) {
                    m_buffer.remove(0, closeAt + closeMarker.size());
                    m_insideReasoning = false;
                    continue;
                }

                if (final) {
                    m_buffer.clear();
                    m_insideReasoning = false;   // FIX: не оставлять флаг после обрыва
                    break;
                }

                const qsizetype keep = partialMarkerSuffixLength(m_buffer, closeMarker);
                if (keep > 0)
                    m_buffer = m_buffer.right(keep);
                else
                    m_buffer.clear();
                break;
            }

            const qsizetype openAt = m_buffer.indexOf(openMarker);
            if (openAt >= 0) {
                visible += m_buffer.left(openAt);
                m_buffer.remove(0, openAt + openMarker.size());
                m_insideReasoning = true;
                continue;
            }

            if (final) {
                visible += m_buffer;
                m_buffer.clear();
                break;
            }

            const qsizetype keep = partialMarkerSuffixLength(m_buffer, openMarker);
            const qsizetype emitLength = m_buffer.size() - keep;
            if (emitLength > 0) {
                visible += m_buffer.left(emitLength);
                m_buffer.remove(0, emitLength);
            }
            break;
        }

        return visible;
    }

    QString m_buffer;
    bool m_insideReasoning = false;
};
