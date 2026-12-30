#pragma once
#include <QString>
#include <QImage>
#include <QByteArray>
#include <QPixmap>

struct ChatAttachment
{
    enum Kind
    {
        TextFile,
        ImageFile
    } kind = TextFile;
    QString fileName;
    QString textContent;
    QImage image;
    QByteArray encodedBytes;
    QPixmap thumb;
    qint64 fileSize = 0;
};
