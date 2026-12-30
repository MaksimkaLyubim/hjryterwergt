#include "util/GgufMetadata.h"
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QMap>
#include <cstring>

namespace
{
    struct PtrReader
    {
        const uchar *p;
        const uchar *end;
        bool ok = true;

        PtrReader(const uchar *data, qint64 size) : p(data), end(data + size) {}

        bool has(qint64 n) const { return n >= 0 && n <= qint64(end - p); }

        quint8 u8()
        {
            if (!has(1))
            {
                ok = false;
                return 0;
            }
            return *p++;
        }
        quint32 u32()
        {
            if (!has(4))
            {
                ok = false;
                return 0;
            }
            quint32 v = quint32(p[0]) | (quint32(p[1]) << 8) |
                        (quint32(p[2]) << 16) | (quint32(p[3]) << 24);
            p += 4;
            return v;
        }
        quint64 u64()
        {
            if (!has(8))
            {
                ok = false;
                return 0;
            }
            quint64 v = 0;
            for (int i = 7; i >= 0; --i)
                v = (v << 8) | p[i];
            p += 8;
            return v;
        }
        bool skip(quint64 n)
        {
            if (!ok)
                return false;
            if (n > quint64(end - p))
            {
                ok = false;
                return false;
            }
            p += static_cast<ptrdiff_t>(n);
            return true;
        }
        bool readString(QString *out, bool store)
        {
            const quint64 len = u64();
            if (!ok)
                return false;
            if (len > quint64(end - p))
            {
                ok = false;
                return false;
            }
            if (store && out)
            {
                if (len <= 16ULL * 1024 * 1024)
                {
                    *out = QString::fromUtf8(reinterpret_cast<const char *>(p), int(len));
                }
                else
                {
                    out->clear();
                }
            }
            p += static_cast<ptrdiff_t>(len);
            return true;
        }

        static int fixedSize(quint32 type)
        {
            switch (type)
            {
            case 0:
            case 1:
            case 7:
                return 1;
            case 2:
            case 3:
                return 2;
            case 4:
            case 5:
            case 6:
                return 4;
            case 10:
            case 11:
            case 12:
                return 8;
            default:
                return -1;
            }
        }

        bool skipArray(quint32 elemType, quint64 count, int depth = 0)
        {
            if (!ok)
                return false;
            if (depth > 4)
            {
                ok = false;
                return false;
            }

            if (elemType == 8)
            { // string[]
                if (count > quint64(end - p) / 8ULL)
                {
                    ok = false;
                    return false;
                }
                for (quint64 i = 0; i < count; ++i)
                {
                    const quint64 len = u64();
                    if (!ok)
                        return false;
                    if (len > quint64(end - p))
                    {
                        ok = false;
                        return false;
                    }
                    p += static_cast<ptrdiff_t>(len);
                }
                return true;
            }
            if (elemType == 9)
            { // nested array
                for (quint64 i = 0; i < count; ++i)
                {
                    const quint32 et = u32();
                    const quint64 cnt = u64();
                    if (!ok)
                        return false;
                    if (!skipArray(et, cnt, depth + 1))
                        return false;
                }
                return true;
            }

            const int sz = fixedSize(elemType);
            if (sz <= 0)
            {
                ok = false;
                return false;
            }
            const quint64 total = count * quint64(sz);
            if (count != 0 && total / quint64(sz) != count)
            {
                ok = false;
                return false;
            }
            return skip(total);
        }

        bool skipValue(quint32 type, int depth = 0)
        {
            const int sz = fixedSize(type);
            if (sz > 0)
                return skip(sz);
            if (type == 8)
                return readString(nullptr, false);
            if (type == 9)
            {
                const quint32 et = u32();
                const quint64 cnt = u64();
                if (!ok)
                    return false;
                return skipArray(et, cnt, depth + 1);
            }
            ok = false;
            return false;
        }
    };
}

GgufInfo GgufMetadata::read(const QString &path)
{
    GgufInfo info;
    info.path = path;

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return info;
    const qint64 fileSize = file.size();
    if (fileSize < 24)
        return info;

    uchar *data = file.map(0, fileSize);
    if (!data)
        return info;

    PtrReader r(data, fileSize);

    char magic[4];
    for (int i = 0; i < 4; ++i)
        magic[i] = char(r.u8());
    if (!r.ok || std::memcmp(magic, "GGUF", 4) != 0)
    {
        file.unmap(data);
        return info;
    }

    const quint32 version = r.u32();
    if (version < 2 || version > 3)
    {
        file.unmap(data);
        return info;
    }

    const quint64 tensorCount = r.u64();
    const quint64 kvCount = r.u64();
    Q_UNUSED(tensorCount);

    if (!r.ok || kvCount > 10'000'000ULL)
    {
        file.unmap(data);
        return info;
    }

    QMap<QString, QString> strings;
    QMap<QString, quint32> numbers;

    for (quint64 i = 0; i < kvCount && r.ok && r.p < r.end; ++i)
    {
        QString key;
        if (!r.readString(&key, true))
            break;
        const quint32 vtype = r.u32();
        if (!r.ok)
            break;

        const bool wantString =
            (key == QStringLiteral("general.architecture") ||
             key == QStringLiteral("general.name"));
        const bool wantTemplate = (key == QStringLiteral("tokenizer.chat_template"));
        const bool wantNumber =
            (key == QStringLiteral("general.file_type") ||
             key.endsWith(QStringLiteral(".context_length")) ||
             key.endsWith(QStringLiteral(".block_count")) ||
             key.endsWith(QStringLiteral(".embedding_length")));

        if (wantTemplate)
        {
            info.hasChatTemplate = true;
            r.skipValue(vtype);
        }
        else if (wantString)
        {
            if (vtype == 8)
            {
                QString val;
                r.readString(&val, true);
                if (r.ok)
                    strings.insert(key, val);
            }
            else
            {
                r.skipValue(vtype);
            }
        }
        else if (wantNumber)
        {
            if (vtype == 4 || vtype == 5)
            {
                const quint32 val = r.u32();
                if (r.ok)
                    numbers.insert(key, val);
            }
            else if (vtype == 10 || vtype == 11)
            {
                const quint64 val = r.u64();
                if (r.ok)
                    numbers.insert(key, val > 0xFFFFFFFFULL ? 0xFFFFFFFFu : quint32(val));
            }
            else
            {
                r.skipValue(vtype);
            }
        }
        else
        {
            r.skipValue(vtype);
        }
    }

    file.unmap(data);

    info.architecture = strings.value(QStringLiteral("general.architecture"));
    info.name = strings.value(QStringLiteral("general.name"));
    info.fileType = numbers.value(QStringLiteral("general.file_type"));

    if (!info.architecture.isEmpty())
    {
        info.contextLength = numbers.value(info.architecture + QStringLiteral(".context_length"));
        info.blockCount = numbers.value(info.architecture + QStringLiteral(".block_count"));
        info.embeddingLength = numbers.value(info.architecture + QStringLiteral(".embedding_length"));
    }
    else
    {
        for (auto it = numbers.constBegin(); it != numbers.constEnd(); ++it)
        {
            if (it.key().endsWith(QStringLiteral(".context_length")) && info.contextLength == 0)
                info.contextLength = it.value();
            else if (it.key().endsWith(QStringLiteral(".block_count")) && info.blockCount == 0)
                info.blockCount = it.value();
            else if (it.key().endsWith(QStringLiteral(".embedding_length")) && info.embeddingLength == 0)
                info.embeddingLength = it.value();
        }
    }

    info.valid = r.ok;
    return info;
}

static double parseParamCountB(const QString &text)
{
    static const QRegularExpression re(
        QStringLiteral("(\\d+(?:[.,]\\d+)?)\\s*b(?![a-z0-9])"),
        QRegularExpression::CaseInsensitiveOption);
    const auto m = re.match(text);
    if (!m.hasMatch())
        return 0.0;
    QString num = m.captured(1);
    num.replace(',', '.');
    return num.toDouble();
}

QString GgufInfo::paramSizeLabel() const
{
    const double b = parseParamCountB(QFileInfo(path).fileName() + QLatin1Char(' ') + name);
    if (b <= 0.0)
        return QString();
    if (b < 1.0)
        return QString::number(b * 1000.0, 'f', 0) + QStringLiteral("M");
    const bool integer = (b == static_cast<double>(static_cast<int>(b)));
    return QString::number(b, 'f', integer ? 0 : 1) + QStringLiteral("B");
}

QString GgufInfo::quantizationName() const
{
    const QString base = QFileInfo(path).completeBaseName().toLower();
    static const QRegularExpression re(
        QStringLiteral("(iq\\d+_[a-z0-9_]+|q\\d+_k_[msl]|q\\d+_k|q\\d+_\\d+|q\\d+|f16|f32|bf16)"),
        QRegularExpression::CaseInsensitiveOption);
    const auto m = re.match(base);
    if (m.hasMatch())
        return m.captured(1).toUpper();
    return QString();
}

bool GgufInfo::isSmall() const
{
    const double b = parseParamCountB(QFileInfo(path).fileName() + QLatin1Char(' ') + name);
    return b > 0.0 && b < 3.0;
}

bool GgufInfo::isCodeModel() const
{
    const QString n = (name + QLatin1Char(' ') + QFileInfo(path).fileName()).toLower();
    return n.contains(QStringLiteral("coder")) ||
           n.contains(QStringLiteral("code-")) ||
           n.contains(QStringLiteral("code_")) ||
           n.contains(QStringLiteral("-code"));
}

QString GgufInfo::badgeType() const
{
    const QString n = (name + QLatin1Char(' ') + QFileInfo(path).fileName()).toLower();
    if (isCodeModel())
        return QStringLiteral("code");
    if (n.contains(QStringLiteral("vision")) ||
        n.contains(QStringLiteral("llava")) ||
        n.contains(QStringLiteral("qwen2.5vl")) ||
        n.contains(QStringLiteral("qwen2-vl")) ||
        n.contains(QStringLiteral("minicpm-v")) ||
        (n.contains(QStringLiteral("gemma3")) && n.contains(QStringLiteral("vl"))))
        return QStringLiteral("vision");
    if (isSmall())
        return QStringLiteral("small");
    return QStringLiteral("chat");
}

QString GgufInfo::recommendationNote() const
{
    if (isCodeModel() && isSmall())
        return QStringLiteral("Это маленькая кодовая модель — слабо удерживает контекст диалога. Для общения выбери Qwen3-8B или Qwen2.5-7B-Instruct.");
    if (isCodeModel())
        return QStringLiteral("Кодовая модель. Для обычного диалога может отвечать суше и хуже держать контекст.");
    if (isSmall())
        return QStringLiteral("Модель менее 3B параметров — быстрая, но слабее на сложных задачах и длинном контексте.");
    return QString();
}
