#include "util/IconFactory.h"
#include <QPainter>
#include <QPainterPath>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QLinearGradient>

static QPixmap loadImageScaled(const QStringList &candidates, int size)
{
    for (const QString &p : candidates)
    {
        if (QFileInfo::exists(p))
        {
            QPixmap raw(p);
            if (!raw.isNull())
            {
                return raw.scaled(size, size, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            }
        }
    }
    return QPixmap();
}

QPixmap IconFactory::aiAvatar(int size)
{
    const QString appDir = QCoreApplication::applicationDirPath();
    const QString cwd = QDir::currentPath();

    QStringList candidates = {
        appDir + "/assets/iconskvizy.png",
        appDir + "/iconskvizy.png",
        appDir + "/../../src/assets/iconskvizy.png",
        appDir + "/../../../src/assets/iconskvizy.png",
        cwd + "/src/assets/iconskvizy.png",
        cwd + "/assets/iconskvizy.png",
        "C:/OllamaCompanion/src/assets/iconskvizy.png"};

    QPixmap pm = loadImageScaled(candidates, size);
    if (!pm.isNull())
        return pm;

    // Фолбэк, если файл не найден: фиолетовая искра
    QPixmap fb(size, size);
    fb.fill(Qt::transparent);
    QPainter p(&fb);
    p.setRenderHint(QPainter::Antialiasing, true);

    QRectF r(0.5, 0.5, size - 1.0, size - 1.0);
    QLinearGradient grad(r.topLeft(), r.bottomRight());
    grad.setColorAt(0.0, QColor("#9066FF"));
    grad.setColorAt(0.55, QColor("#7C4DFF"));
    grad.setColorAt(1.0, QColor("#4F2CC9"));

    p.setPen(Qt::NoPen);
    p.setBrush(grad);
    p.drawRoundedRect(r, size * 0.28, size * 0.28);

    qreal s = size / 24.0;
    p.translate(size * 0.5, size * 0.5);
    p.scale(s, s);
    p.translate(-12.0, -12.0);

    QPainterPath spark;
    spark.moveTo(13.8, 3.2);
    spark.lineTo(6.2, 12.8);
    spark.lineTo(11.2, 12.8);
    spark.lineTo(10.0, 20.8);
    spark.lineTo(17.8, 11.0);
    spark.lineTo(12.8, 11.0);
    spark.closeSubpath();

    p.setBrush(Qt::white);
    p.setPen(Qt::NoPen);
    p.drawPath(spark);
    return fb;
}

QPixmap IconFactory::appLogo(int size)
{
    const QString appDir = QCoreApplication::applicationDirPath();
    QStringList candidates = {
        appDir + "/assets/logo.png",
        appDir + "/logo.png",
        appDir + "/../../src/assets/logo.png",
        QDir::currentPath() + "/logo.png"};

    QPixmap pm = loadImageScaled(candidates, size);
    if (!pm.isNull())
        return pm;

    // Фолбэк: градиентный значок с молнией для окна программы
    QPixmap out(size, size);
    out.fill(Qt::transparent);
    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing, true);

    QRectF r(0.5, 0.5, size - 1.0, size - 1.0);
    QLinearGradient grad(r.topLeft(), r.bottomRight());
    grad.setColorAt(0.0, QColor("#3B82F6"));
    grad.setColorAt(1.0, QColor("#7C4DFF"));

    p.setPen(Qt::NoPen);
    p.setBrush(grad);
    p.drawRoundedRect(r, size * 0.26, size * 0.26);

    qreal s = size / 24.0;
    p.translate(size * 0.5, size * 0.5);
    p.scale(s, s);
    p.translate(-12.0, -12.0);

    QPainterPath b;
    b.moveTo(13.5, 2.5);
    b.lineTo(5.0, 13.5);
    b.lineTo(11.5, 13.5);
    b.lineTo(10.2, 21.5);
    b.lineTo(19.0, 10.5);
    b.lineTo(12.5, 10.5);
    b.closeSubpath();
    p.setBrush(Qt::white);
    p.drawPath(b);

    return out;
}

QPixmap IconFactory::user(int size, const QColor &color)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    qreal s = size / 24.0;
    p.scale(s, s);
    p.setBrush(color);
    p.setPen(Qt::NoPen);
    p.drawEllipse(QPointF(12, 8.2), 3.6, 3.6);
    QPainterPath body;
    body.moveTo(4.5, 20.5);
    body.cubicTo(4.5, 15.8, 7.8, 14.0, 12.0, 14.0);
    body.cubicTo(16.2, 14.0, 19.5, 15.8, 19.5, 20.5);
    body.closeSubpath();
    p.drawPath(body);
    return pm;
}

QPixmap IconFactory::chevronDown(int size, const QColor &color)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(color, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    qreal s = size / 16.0;
    p.scale(s, s);
    p.drawLine(QPointF(4.5, 6.5), QPointF(8.0, 10.0));
    p.drawLine(QPointF(8.0, 10.0), QPointF(11.5, 6.5));
    return pm;
}

QPixmap IconFactory::bolt(int size, const QColor &color)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    qreal s = size / 24.0;
    p.scale(s, s);
    QPainterPath path;
    path.moveTo(13.5, 2.5);
    path.lineTo(5.0, 13.5);
    path.lineTo(11.5, 13.5);
    path.lineTo(10.2, 21.5);
    path.lineTo(19.0, 10.5);
    path.lineTo(12.5, 10.5);
    path.closeSubpath();
    p.setBrush(color);
    p.setPen(Qt::NoPen);
    p.drawPath(path);
    return pm;
}

QPixmap IconFactory::pulse(int size, const QColor &color)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(color, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    qreal s = size / 20.0;
    p.scale(s, s);
    QPainterPath path;
    path.moveTo(1.5, 10.0);
    path.lineTo(5.0, 10.0);
    path.lineTo(7.0, 5.5);
    path.lineTo(9.8, 14.5);
    path.lineTo(12.2, 8.5);
    path.lineTo(14.0, 10.0);
    path.lineTo(18.5, 10.0);
    p.drawPath(path);
    return pm;
}

QPixmap IconFactory::sendPlane(int size, const QColor &color)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    qreal s = size / 24.0;
    p.scale(s, s);
    QPainterPath path;
    path.moveTo(3.5, 4.5);
    path.lineTo(21.0, 12.0);
    path.lineTo(3.5, 19.5);
    path.lineTo(7.0, 12.0);
    path.closeSubpath();
    p.setBrush(color);
    p.setPen(Qt::NoPen);
    p.drawPath(path);
    return pm;
}

QPixmap IconFactory::stopSquare(int size, const QColor &color)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    qreal s = size / 24.0;
    p.scale(s, s);
    p.setBrush(color);
    p.setPen(Qt::NoPen);
    p.drawRoundedRect(QRectF(6.5, 6.5, 11.0, 11.0), 2.2, 2.2);
    return pm;
}

QPixmap IconFactory::copyIcon(int size, const QColor &color)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(color, 1.5);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    qreal s = size / 16.0;
    p.scale(s, s);
    p.drawRoundedRect(QRectF(5.5, 5.5, 8.0, 8.5), 1.5, 1.5);
    p.drawRoundedRect(QRectF(2.5, 2.5, 8.0, 8.5), 1.5, 1.5);
    return pm;
}

QPixmap IconFactory::checkIcon(int size, const QColor &color)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(color, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    qreal s = size / 16.0;
    p.scale(s, s);
    p.drawLine(QPointF(3.5, 8.5), QPointF(6.8, 11.8));
    p.drawLine(QPointF(6.8, 11.8), QPointF(12.5, 5.0));
    return pm;
}

QPixmap IconFactory::clipIcon(int size, const QColor &color)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(color, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    qreal s = size / 20.0;
    p.scale(s, s);
    QPainterPath path;
    path.moveTo(14.5, 6.5);
    path.lineTo(7.5, 13.5);
    path.cubicTo(6.2, 14.8, 7.8, 16.5, 9.2, 15.2);
    path.lineTo(16.2, 8.2);
    path.cubicTo(17.8, 6.6, 15.2, 4.0, 13.5, 5.7);
    path.lineTo(6.2, 13.0);
    path.cubicTo(3.8, 15.4, 7.4, 19.0, 9.8, 16.6);
    path.lineTo(15.5, 10.9);
    p.drawPath(path);
    return pm;
}

QPixmap IconFactory::fileIcon(int size, const QColor &color)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(color, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    qreal s = size / 20.0;
    p.scale(s, s);
    QPainterPath path;
    path.moveTo(5, 2.5);
    path.lineTo(12.5, 2.5);
    path.lineTo(16, 6);
    path.lineTo(16, 17.5);
    path.lineTo(5, 17.5);
    path.closeSubpath();
    p.drawPath(path);
    p.drawLine(QPointF(12.5, 2.5), QPointF(12.5, 6));
    p.drawLine(QPointF(12.5, 6), QPointF(16, 6));
    p.drawLine(QPointF(7.5, 10), QPointF(13.5, 10));
    p.drawLine(QPointF(7.5, 13), QPointF(12.5, 13));
    return pm;
}

QPixmap IconFactory::imageIcon(int size, const QColor &color)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(color, 1.6);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    qreal s = size / 20.0;
    p.scale(s, s);
    p.drawRoundedRect(QRectF(2.5, 4.0, 15.0, 12.0), 2.0, 2.0);
    p.setBrush(color);
    p.setPen(Qt::NoPen);
    p.drawEllipse(QPointF(6.8, 8.0), 1.3, 1.3);
    p.setPen(pen);
    QPainterPath mount;
    mount.moveTo(4.0, 14.5);
    mount.lineTo(8.0, 10.5);
    mount.lineTo(10.8, 13.0);
    mount.lineTo(13.5, 9.8);
    mount.lineTo(16.0, 14.5);
    p.drawPath(mount);
    return pm;
}

QPixmap IconFactory::home(int size, const QColor &color)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(color, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    qreal s = size / 24.0;
    p.scale(s, s);
    p.drawLine(QPointF(3.5, 11.5), QPointF(12.0, 4.0));
    p.drawLine(QPointF(12.0, 4.0), QPointF(20.5, 11.5));
    p.drawLine(QPointF(5.5, 11.5), QPointF(5.5, 19.5));
    p.drawLine(QPointF(18.5, 11.5), QPointF(18.5, 19.5));
    p.drawLine(QPointF(5.5, 19.5), QPointF(18.5, 19.5));
    p.drawLine(QPointF(10.0, 19.5), QPointF(10.0, 14.5));
    p.drawLine(QPointF(10.0, 14.5), QPointF(14.0, 14.5));
    p.drawLine(QPointF(14.0, 14.5), QPointF(14.0, 19.5));
    return pm;
}

QPixmap IconFactory::palette(int size, const QColor &color)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(color, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    qreal s = size / 24.0;
    p.scale(s, s);
    QPainterPath path;
    path.addEllipse(QPointF(12.0, 12.0), 8.5, 8.5);
    QPainterPath cut;
    cut.addEllipse(QPointF(16.0, 14.5), 2.6, 2.6);
    path = path.subtracted(cut);
    p.drawPath(path);
    p.setPen(Qt::NoPen);
    p.setBrush(color);
    p.drawEllipse(QPointF(8.0, 9.5), 1.4, 1.4);
    p.drawEllipse(QPointF(11.5, 7.5), 1.4, 1.4);
    p.drawEllipse(QPointF(15.0, 8.0), 1.4, 1.4);
    return pm;
}

QPixmap IconFactory::robot(int size, const QColor &color)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(color, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    qreal s = size / 24.0;
    p.scale(s, s);
    p.drawLine(QPointF(12.0, 4.0), QPointF(12.0, 7.0));
    p.setBrush(color);
    p.setPen(Qt::NoPen);
    p.drawEllipse(QPointF(12.0, 3.5), 1.2, 1.2);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(QRectF(5.0, 7.0, 14.0, 10.0), 2.5, 2.5);
    p.setBrush(color);
    p.setPen(Qt::NoPen);
    p.drawEllipse(QPointF(9.0, 12.0), 1.4, 1.4);
    p.drawEllipse(QPointF(15.0, 12.0), 1.4, 1.4);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    p.drawLine(QPointF(9.0, 14.5), QPointF(15.0, 14.5));
    p.drawLine(QPointF(9.0, 17.0), QPointF(9.0, 19.5));
    p.drawLine(QPointF(15.0, 17.0), QPointF(15.0, 19.5));
    return pm;
}

QPixmap IconFactory::globe(int size, const QColor &color)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(color, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    qreal s = size / 24.0;
    p.scale(s, s);
    p.drawEllipse(QPointF(12.0, 12.0), 8.5, 8.5);
    p.drawEllipse(QPointF(12.0, 12.0), 4.0, 8.5);
    p.drawLine(QPointF(3.5, 12.0), QPointF(20.5, 12.0));
    return pm;
}

QPixmap IconFactory::info(int size, const QColor &color)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(color, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    qreal s = size / 24.0;
    p.scale(s, s);
    p.drawEllipse(QPointF(12.0, 12.0), 8.5, 8.5);
    p.setBrush(color);
    p.setPen(Qt::NoPen);
    p.drawEllipse(QPointF(12.0, 8.0), 1.1, 1.1);
    p.setPen(pen);
    p.drawLine(QPointF(12.0, 11.0), QPointF(12.0, 17.0));
    return pm;
}

QPixmap IconFactory::brushIcon(int size, const QColor &color)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(color, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    qreal s = size / 20.0;
    p.scale(s, s);
    p.drawLine(QPointF(14.5, 4.5), QPointF(8.0, 11.0));
    p.drawLine(QPointF(14.5, 4.5), QPointF(16.0, 6.0));
    p.drawLine(QPointF(12.5, 6.5), QPointF(14.0, 8.0));
    QPainterPath tip;
    tip.moveTo(7.5, 11.5);
    tip.cubicTo(5.5, 13.0, 5.5, 15.5, 4.0, 16.5);
    tip.cubicTo(6.5, 16.8, 8.8, 15.5, 9.2, 13.0);
    tip.closeSubpath();
    p.setBrush(color);
    p.setPen(Qt::NoPen);
    p.drawPath(tip);
    return pm;
}

QPixmap IconFactory::closeSmall(int size, const QColor &color)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(color, 1.8, Qt::SolidLine, Qt::RoundCap);
    p.setPen(pen);
    qreal s = size / 16.0;
    p.scale(s, s);
    p.drawLine(QPointF(4.5, 4.5), QPointF(11.5, 11.5));
    p.drawLine(QPointF(11.5, 4.5), QPointF(4.5, 11.5));
    return pm;
}

QPixmap IconFactory::undoIcon(int size, const QColor &color)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(color, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    qreal s = size / 20.0;
    p.scale(s, s);
    QPainterPath path;
    path.moveTo(7.5, 7.5);
    path.lineTo(4.5, 10.5);
    path.lineTo(7.5, 13.5);
    p.drawPath(path);
    QPainterPath arc;
    arc.moveTo(5.0, 10.5);
    arc.lineTo(11.5, 10.5);
    arc.cubicTo(15.0, 10.5, 16.0, 14.5, 13.0, 15.5);
    p.drawPath(arc);
    return pm;
}

QPixmap IconFactory::trashIcon(int size, const QColor &color)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(color, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    qreal s = size / 20.0;
    p.scale(s, s);
    p.drawLine(QPointF(4.5, 6.0), QPointF(15.5, 6.0));
    p.drawLine(QPointF(8.0, 6.0), QPointF(8.0, 4.0));
    p.drawLine(QPointF(12.0, 6.0), QPointF(12.0, 4.0));
    p.drawLine(QPointF(8.0, 4.0), QPointF(12.0, 4.0));
    p.drawRoundedRect(QRectF(6.0, 6.0, 8.0, 10.5), 1.2, 1.2);
    p.drawLine(QPointF(8.5, 8.5), QPointF(8.5, 14.0));
    p.drawLine(QPointF(11.5, 8.5), QPointF(11.5, 14.0));
    return pm;
}

QPixmap IconFactory::pencilIcon(int size, const QColor &color)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(color, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    qreal s = size / 20.0;
    p.scale(s, s);
    p.drawLine(QPointF(4.5, 15.5), QPointF(14.0, 6.0));
    p.drawLine(QPointF(14.0, 6.0), QPointF(16.0, 8.0));
    p.drawLine(QPointF(16.0, 8.0), QPointF(6.5, 17.5));
    p.drawLine(QPointF(6.5, 17.5), QPointF(4.5, 15.5));
    p.drawLine(QPointF(4.0, 16.0), QPointF(4.0, 18.5));
    p.drawLine(QPointF(4.0, 18.5), QPointF(6.5, 18.5));
    return pm;
}

QPixmap IconFactory::settingsGear(int size, const QColor &color)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.translate(size / 2.0, size / 2.0);

    p.setPen(Qt::NoPen);
    p.setBrush(color);
    for (int i = 0; i < 8; ++i)
    {
        p.save();
        p.rotate(i * 45.0);
        p.drawRoundedRect(QRectF(-size * 0.105, -size * 0.47, size * 0.21, size * 0.24), 2.0, 2.0);
        p.restore();
    }
    p.drawEllipse(QPointF(0, 0), size * 0.34, size * 0.34);

    p.setCompositionMode(QPainter::CompositionMode_Clear);
    p.drawEllipse(QPointF(0, 0), size * 0.145, size * 0.145);
    return pm;
}

QPixmap IconFactory::moreDots(int size, const QColor &color)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);
    p.setBrush(color);
    const qreal r = size * 0.095;
    p.drawEllipse(QPointF(size * 0.22, size * 0.5), r, r);
    p.drawEllipse(QPointF(size * 0.50, size * 0.5), r, r);
    p.drawEllipse(QPointF(size * 0.78, size * 0.5), r, r);
    return pm;
}

QPixmap IconFactory::arrowUp(int size, const QColor &color)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(color, 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    qreal s = size / 24.0;
    p.scale(s, s);
    // SVG: M12 19V5 M5 12l7-7 7 7
    p.drawLine(QPointF(12, 19), QPointF(12, 5));
    p.drawLine(QPointF(5, 12), QPointF(12, 5));
    p.drawLine(QPointF(12, 5), QPointF(19, 12));
    return pm;
}

QPixmap IconFactory::plus(int size, const QColor &color)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(color, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.scale(size / 24.0, size / 24.0);
    p.drawLine(QPointF(12, 5), QPointF(12, 19));
    p.drawLine(QPointF(5, 12), QPointF(19, 12));
    return pm;
}

QPixmap IconFactory::search(int size, const QColor &color)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(color, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    p.scale(size / 24.0, size / 24.0);
    p.drawEllipse(QPointF(10.5, 10.5), 6.0, 6.0);
    p.drawLine(QPointF(15.0, 15.0), QPointF(20.0, 20.0));
    return pm;
}

QPixmap IconFactory::chatBubble(int size, const QColor &color)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(color, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    p.scale(size / 24.0, size / 24.0);
    QPainterPath path;
    path.addRoundedRect(QRectF(3.5, 4.5, 17.0, 12.5), 3.0, 3.0);
    p.drawPath(path);
    p.drawLine(QPointF(7.5, 17.0), QPointF(6.5, 20.5));
    p.drawLine(QPointF(6.5, 20.5), QPointF(11.0, 17.0));
    return pm;
}

QPixmap IconFactory::moon(int size, const QColor &color)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);
    p.setBrush(color);
    p.scale(size / 24.0, size / 24.0);
    QPainterPath path;
    path.addEllipse(QPointF(12.0, 12.0), 8.0, 8.0);
    QPainterPath cut;
    cut.addEllipse(QPointF(15.5, 9.0), 7.0, 7.0);
    p.drawPath(path.subtracted(cut));
    return pm;
}

QPixmap IconFactory::filterIcon(int size, const QColor &color)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(color, 1.6, Qt::SolidLine, Qt::RoundCap);
    p.setPen(pen);
    p.scale(size / 24.0, size / 24.0);
    p.drawLine(QPointF(4, 7), QPointF(20, 7));
    p.drawLine(QPointF(4, 12), QPointF(20, 12));
    p.drawLine(QPointF(4, 17), QPointF(20, 17));
    p.setPen(Qt::NoPen);
    p.setBrush(color);
    p.drawEllipse(QPointF(9, 7), 2.0, 2.0);
    p.drawEllipse(QPointF(15, 12), 2.0, 2.0);
    p.drawEllipse(QPointF(10, 17), 2.0, 2.0);
    return pm;
}

QPixmap IconFactory::pinIcon(int size, const QColor &color)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(color, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(Qt::NoPen);
    p.setBrush(color);
    p.scale(size / 24.0, size / 24.0);
    p.drawEllipse(QPointF(12.0, 6.0), 2.6, 2.6);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    p.drawLine(QPointF(12.0, 8.5), QPointF(12.0, 18.0));
    p.drawLine(QPointF(9.5, 18.0), QPointF(14.5, 18.0));
    return pm;
}

QPixmap IconFactory::chevronRight(int size, const QColor &color)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(color, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.scale(size / 16.0, size / 16.0);
    p.drawLine(QPointF(6.5, 4.5), QPointF(10.0, 8.0));
    p.drawLine(QPointF(10.0, 8.0), QPointF(6.5, 11.5));
    return pm;
}
