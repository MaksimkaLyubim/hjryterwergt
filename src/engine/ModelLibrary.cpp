#include "engine/ModelLibrary.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>

QString ModelLibrary::rootPath()
{
    QString p = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/models";
    QDir().mkpath(p);
    return p;
}
QStringList ModelLibrary::models()
{
    QDir d(rootPath());
    QStringList out;
    const auto files = d.entryInfoList({"*.gguf"}, QDir::Files, QDir::Name);
    for (const auto &f : files)
    {
        if (f.isReadable())
            out << f.absoluteFilePath();
    }
    return out;
}
QStringList ModelLibrary::importFiles(const QStringList &files, QStringList *errors)
{
    QStringList added;
    QDir d(rootPath());
    for (const QString &src : files)
    {
        QFileInfo fi(src);
        if (!fi.exists() || !fi.isFile() || fi.suffix().compare("gguf", Qt::CaseInsensitive) != 0)
        {
            if (errors)
                errors->append("Не GGUF-файл: " + src);
            continue;
        }
        QString dst = d.filePath(fi.fileName());
        if (QFileInfo::exists(dst))
        {
            QString base = fi.completeBaseName();
            QString ext = fi.suffix();
            int i = 2;
            do
            {
                dst = d.filePath(QString("%1 (%2).%3").arg(base).arg(i++).arg(ext));
            } while (QFileInfo::exists(dst));
        }
        if (QFile::copy(src, dst))
            added << dst;
        else if (errors)
            errors->append("Не удалось скопировать: " + src);
    }
    return added;
}
QString ModelLibrary::formatSize(qint64 b)
{
    const double gb = b / 1024.0 / 1024.0 / 1024.0;
    if (gb >= 1.0)
        return QString::number(gb, 'f', 2) + " GB";
    return QString::number(b / 1024.0 / 1024.0, 'f', 0) + " MB";
}
