#pragma once
#include <QString>

struct GgufInfo
{
    QString path;
    QString architecture;
    QString name;
    quint32 contextLength = 0;
    quint32 blockCount = 0;
    quint32 embeddingLength = 0;
    quint32 fileType = 0;
    bool hasChatTemplate = false;
    bool valid = false;

    QString quantizationName() const;
    QString paramSizeLabel() const;
    QString badgeType() const;
    bool isSmall() const;
    bool isCodeModel() const;
    QString recommendationNote() const;
};

namespace GgufMetadata
{
    GgufInfo read(const QString &path);
}
