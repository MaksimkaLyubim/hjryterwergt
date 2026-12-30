#pragma once
#include <QStringList>
#include <QPair>
class ModelLibrary {
public:
    static QString rootPath();
    static QStringList models();
    static QStringList importFiles(const QStringList &files, QStringList *errors=nullptr);
    static QString formatSize(qint64 bytes);
};
