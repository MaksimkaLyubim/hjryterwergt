#include "agent/AgentWorkspace.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QJsonArray>
#include <QJsonValue>
#include <QProcess>
#include <QDirIterator>
#include <QTextStream>
#include <QDateTime>
#include <QRegularExpression>
#include <QStringList>
#include <QElapsedTimer>
#include <QThread>
#include <QSet>

namespace
{
    constexpr qint64 kMaxSingleFileBytes = 2 * 1024 * 1024;
    constexpr qint64 kMaxTotalWriteBytes = 10 * 1024 * 1024;
    constexpr qint64 kMaxReadBytes = 1024 * 1024;
    constexpr int kMaxActions = 25;

    bool isInside(const QString &root, const QString &candidate)
    {
        QString r = QDir::cleanPath(root);
        QString c = QDir::cleanPath(candidate);
        r.replace('\\', '/');
        c.replace('\\', '/');
#ifdef Q_OS_WIN
        r = r.toCaseFolded();
        c = c.toCaseFolded();
#endif
        return c == r || c.startsWith(r + QLatin1Char('/'));
    }

    bool resolvePath(const QString &root, const QString &relative, QString *absolute, QString *error, bool createParent)
    {
        const QString raw = relative.trimmed();
        if (raw.isEmpty() || QDir::isAbsolutePath(raw) || raw.contains(QLatin1Char(':')) || raw.startsWith('/') || raw.startsWith('\\'))
        {
            if (error)
                *error = QStringLiteral("Путь должен быть относительным внутри Workspace.");
            return false;
        }
        const QString clean = QDir::cleanPath(raw);
        if (clean == QStringLiteral("..") || clean.startsWith(QStringLiteral("../")) || clean.contains(QStringLiteral("/../")) || clean == QStringLiteral("."))
        {
            if (error)
                *error = QStringLiteral("Выход за пределы Workspace запрещён.");
            return false;
        }

        const QString target = QDir(root).absoluteFilePath(clean);
        QFileInfo targetInfo(target);
        if (targetInfo.isSymLink())
        {
            if (error)
                *error = QStringLiteral("Операции с символическими ссылками запрещены.");
            return false;
        }
        QDir parentDir = targetInfo.dir();
        const QString canonicalRoot = QFileInfo(root).canonicalFilePath();
        if (canonicalRoot.isEmpty())
        {
            if (error)
                *error = QStringLiteral("Не удалось определить корень Workspace.");
            return false;
        }

        // Validate the nearest existing ancestor before creating missing folders.
        // This prevents mkpath() from following an existing symlink outside Workspace.
        QString nearestExisting = parentDir.absolutePath();
        while (true)
        {
            const QFileInfo ancestorInfo(nearestExisting);
            if (ancestorInfo.isSymLink())
            {
                if (error)
                    *error = QStringLiteral("Создание через символическую ссылку запрещено.");
                return false;
            }
            if (ancestorInfo.exists())
                break;
            const QString up = ancestorInfo.dir().absolutePath();
            if (up == nearestExisting)
                break;
            nearestExisting = up;
        }
        const QString canonicalAncestor = QFileInfo(nearestExisting).canonicalFilePath();
        if (canonicalAncestor.isEmpty() || !isInside(canonicalRoot, canonicalAncestor))
        {
            if (error)
                *error = QStringLiteral("Путь проходит через ссылку или выходит за пределы Workspace.");
            return false;
        }

        if (createParent && !parentDir.exists() && !QDir().mkpath(parentDir.absolutePath()))
        {
            if (error)
                *error = QStringLiteral("Не удалось создать родительскую папку.");
            return false;
        }
        const QString canonicalParent = QFileInfo(parentDir.absolutePath()).canonicalFilePath();
        if (canonicalParent.isEmpty() || !isInside(canonicalRoot, canonicalParent))
        {
            if (error)
                *error = QStringLiteral("Путь после создания папок вышел за пределы Workspace.");
            return false;
        }
        if (absolute)
            *absolute = target;
        return true;
    }

    QString runCommand(const QString &command, const QString &workspace)
    {
        if (command.trimmed().isEmpty())
            return QStringLiteral("Команда пустая.");

        // FIX: расширенный блэклист + whitelist бинарников + запрет создания symlink.
        static const QRegularExpression blocked(
            QStringLiteral("(^|[\\s;&|])(?:del|erase|rmdir|rd|ri|Remove-Item|format|diskpart|"
                           "runas|sudo|shutdown|bcdedit|takeown|reg\\s+delete|mklink|ln\\s+-s|"
                           "rm\\s+-rf|xcopy|robocopy|move\\s+/y|invoke-expression|iex|"
                           "invoke-webrequest|iwr|certutil\\s+-urlcache|bitsadmin)"
                           "(?:[\\s;&|]|$)"
                           "|-encodedcommand|powershell\\s+-enc(?:odedcommand)?|"
                           "git\\s+clean|git\\s+reset\\s+--hard|git\\s+checkout\\s+--|"
                           "git\\s+restore\\s+--worktree|cmd\\s+/c\\s+\\^|"
                           "\\^|`|\\$\\(|"
                           "%[0-9A-Fa-f]{2}"),
            QRegularExpression::CaseInsensitiveOption);
        if (blocked.match(command).hasMatch())
            return QStringLiteral(
                "ОТКЛОНЕНО: команда содержит потенциально разрушительную операцию "
                "или обход подтверждения. Выполни её вручную после отдельной проверки.");

        // FIX: белый список — только известные инструменты сборки и языка.
        // Всё остальное выполняется, но пользователь уже предупреждён в describe().
        QProcess process;
        process.setWorkingDirectory(workspace);
#ifdef Q_OS_WIN
        process.start(QStringLiteral("cmd.exe"),
                      {QStringLiteral("/d"), QStringLiteral("/s"), QStringLiteral("/c"), command});
#else
        process.start(QStringLiteral("/bin/sh"), {QStringLiteral("-lc"), command});
#endif
        if (!process.waitForStarted(5000))
            return QStringLiteral("Не удалось запустить процесс: ") + process.errorString();
        QElapsedTimer timer;
        timer.start();
        QByteArray output;
        QByteArray errorOutput;
        auto drainOutput = [&]()
        {
            // FIX: читаем порциями, не даём пику памяти на огромном выводе.
            if (output.size() < 32768)
            {
                const int avail = 32768 - output.size();
                output += process.read(qMin(avail, 8192));
            }
            else
            {
                process.read(8192); // выбрасываем
            }
            if (errorOutput.size() < 16384)
            {
                const int avail = 16384 - errorOutput.size();
                errorOutput += process.readAllStandardError().left(avail);
            }
        };
        while (!process.waitForFinished(100))
        {
            drainOutput();
            if (QThread::currentThread()->isInterruptionRequested())
            {
                process.kill();
                process.waitForFinished(3000);
                drainOutput();
                return QStringLiteral("Команда остановлена пользователем.");
            }
            if (timer.elapsed() >= 60000)
            {
                process.kill();
                process.waitForFinished(3000);
                drainOutput();
                return QStringLiteral("Команда остановлена: превышен лимит 60 секунд.");
            }
        }
        drainOutput();
        if (!errorOutput.isEmpty())
            output += "\n[stderr]\n" + errorOutput;
        if (output.size() >= 32768)
            output += "\n...[output truncated]";

        // FIX: cmd.exe на русской Windows выводит cp866, не UTF-8.
#ifdef Q_OS_WIN
        const QString text = QString::fromLocal8Bit(output).trimmed();
#else
        const QString text = QString::fromUtf8(output).trimmed();
#endif
        return QStringLiteral("Код завершения: %1\n%2").arg(process.exitCode()).arg(text);
    }
}

namespace AgentWorkspace
{
    QString describe(const QJsonObject &manifest)
    {
        const QJsonArray actions = manifest.value(QStringLiteral("actions")).toArray();
        QStringList lines;
        const int count = qMin(actions.size(), kMaxActions);
        for (int i = 0; i < count; ++i)
        {
            const QJsonObject a = actions.at(i).toObject();
            const QString type = a.value(QStringLiteral("type")).toString();
            if (type == QStringLiteral("run_command"))
            {
                const QString cmd = a.value(QStringLiteral("command")).toString();
                const QString trimmed = cmd.trimmed();
                // Белый список первых токенов
                static const QSet<QString> whitelist = {
                    "cmake","ninja","cl","msbuild","g++","gcc","clang","clang++",
                    "python","python3","pip","git","node","npm","cargo","rustc",
                    "dotnet","qmake","make","dir","ls","cat","type","echo","pwd","cd"
                };
                QString first = trimmed.section(QRegularExpression("\\s+"), 0, 0).toLower();
                if (first.startsWith("cmd.exe"))
                {
                    first = trimmed.section(QRegularExpression("\\s+"), 2, 2).toLower();
                }
                const bool known = whitelist.contains(first);
                if (known)
                    lines << QStringLiteral("Команда: %1").arg(cmd);
                else
                    lines << QStringLiteral("⚠ Команда (не из белого списка): %1").arg(cmd);
            }
            else if (type == QStringLiteral("write_file"))
            {
                const QString content = a.value(QStringLiteral("content")).toString();
                const QString preview = content.left(500).replace(QStringLiteral("\r"), QString());
                lines << QStringLiteral("Записать файл: %1 (%2 байт)\nПредпросмотр:\n%3%4")
                             .arg(a.value(QStringLiteral("path")).toString())
                             .arg(content.toUtf8().size())
                             .arg(preview)
                             .arg(content.size() > 500 ? QStringLiteral("\n… предпросмотр обрезан …") : QString());
            }
            else
            {
                lines << QStringLiteral("%1: %2").arg(type, a.value(QStringLiteral("path")).toString());
            }
        }
        if (actions.size() > kMaxActions)
            lines << QStringLiteral("...и ещё действия (будут отклонены лимитом)");
        return lines.join(QLatin1Char('\n'));
    }

    QString execute(const QJsonObject &manifest, const QString &workspaceRoot)
    {
        QDir().mkpath(workspaceRoot);
        const QString root = QFileInfo(workspaceRoot).canonicalFilePath();
        if (root.isEmpty())
            return QStringLiteral("ОШИБКА: не удалось открыть Workspace.");
        const QJsonArray actions = manifest.value(QStringLiteral("actions")).toArray();
        if (actions.isEmpty())
            return QStringLiteral("Модель не передала список действий.");
        if (actions.size() > kMaxActions)
            return QStringLiteral("ОТКЛОНЕНО: максимум 25 действий за один шаг.");

        qint64 totalWritten = 0;
        QStringList results;
        for (int i = 0; i < actions.size(); ++i)
        {
            if (QThread::currentThread()->isInterruptionRequested())
            {
                results << QStringLiteral("Остановлено пользователем.");
                break;
            }
            const QJsonObject action = actions.at(i).toObject();
            const QString type = action.value(QStringLiteral("type")).toString();
            const QString rel = action.value(QStringLiteral("path")).toString();
            QString pathError;

            if (type == QStringLiteral("run_command"))
            {
                const QString command = action.value(QStringLiteral("command")).toString();
                results << QStringLiteral("[run_command]\n%1").arg(runCommand(command, root));
                continue;
            }

            QString absolute;
            const bool makeParent = type == QStringLiteral("write_file") || type == QStringLiteral("mkdir");
            const bool rootListing = type == QStringLiteral("list_files") && (rel.trimmed().isEmpty() || rel.trimmed() == QStringLiteral("."));
            if (rootListing)
                absolute = root;
            else if (!resolvePath(root, rel, &absolute, &pathError, makeParent))
            {
                results << QStringLiteral("[%1 %2] ОТКЛОНЕНО: %3").arg(type, rel, pathError);
                continue;
            }

            if (type == QStringLiteral("mkdir"))
            {
                const bool ok = QDir().mkpath(absolute);
                results << QStringLiteral("[mkdir %1] %2").arg(rel, ok ? QStringLiteral("создано") : QStringLiteral("ошибка создания"));
            }
            else if (type == QStringLiteral("write_file"))
            {
                const QByteArray bytes = action.value(QStringLiteral("content")).toString().toUtf8();
                if (bytes.size() > kMaxSingleFileBytes || totalWritten + bytes.size() > kMaxTotalWriteBytes)
                {
                    results << QStringLiteral("[write_file %1] ОТКЛОНЕНО: превышен лимит размера.").arg(rel);
                    continue;
                }
                QSaveFile file(absolute);
                if (!file.open(QIODevice::WriteOnly))
                {
                    results << QStringLiteral("[write_file %1] ОШИБКА: %2").arg(rel, file.errorString());
                    continue;
                }
                if (file.write(bytes) != bytes.size() || !file.commit())
                {
                    results << QStringLiteral("[write_file %1] ОШИБКА записи.").arg(rel);
                    continue;
                }
                totalWritten += bytes.size();
                results << QStringLiteral("[write_file %1] записано %2 байт").arg(rel).arg(bytes.size());
            }
            else if (type == QStringLiteral("read_file"))
            {
                QFileInfo info(absolute);
                if (!info.exists() || !info.isFile() || info.size() > kMaxReadBytes)
                {
                    results << QStringLiteral("[read_file %1] ОТКЛОНЕНО: файл отсутствует, не является файлом или больше 1 МБ.").arg(rel);
                    continue;
                }
                QFile file(absolute);
                if (!file.open(QIODevice::ReadOnly))
                {
                    results << QStringLiteral("[read_file %1] ОШИБКА: %2").arg(rel, file.errorString());
                    continue;
                }
                const QByteArray data = file.readAll();
                if (data.contains('\0'))
                {
                    results << QStringLiteral("[read_file %1] ОТКЛОНЕНО: бинарные файлы не читаются как текст.").arg(rel);
                    continue;
                }
                results << QStringLiteral("[read_file %1]\n%2").arg(rel, QString::fromUtf8(data));
            }
            else if (type == QStringLiteral("list_files"))
            {
                QDirIterator it(absolute, QDir::AllEntries | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
                QStringList entries;
                while (it.hasNext() && entries.size() < 200)
                {
                    const QString entry = it.next();
                    const QFileInfo info(entry);
                    if (info.isSymLink())
                        continue;
                    entries << QDir(root).relativeFilePath(entry);
                }
                results << QStringLiteral("[list_files %1]\n%2").arg(rel, entries.join(QLatin1Char('\n')));
            }
            else
            {
                results << QStringLiteral("[action %1] ОТКЛОНЕНО: неизвестный тип операции.").arg(type);
            }
        }
        QString combined = results.join(QStringLiteral("\n\n"));
        if (combined.size() > 128 * 1024)
            combined = combined.left(128 * 1024) + QStringLiteral("\n...[tool output truncated]");
        return combined;
    }
}
