#pragma once
#include <QPixmap>
#include <QColor>

class IconFactory
{
public:
    // Иконка программы (титлбар / окно)
    static QPixmap appLogo(int size);

    // Иконка ИИ (аватар ассистента и выпадающий список моделей)
    static QPixmap aiAvatar(int size);

    static QPixmap user(int size, const QColor &color = QColor("#9CA3AF"));
    static QPixmap chevronDown(int size, const QColor &color = QColor("#9CA3AF"));
    static QPixmap bolt(int size, const QColor &color = Qt::white);
    static QPixmap pulse(int size, const QColor &color = QColor("#A78BFA"));
    static QPixmap sendPlane(int size, const QColor &color = Qt::white);
    static QPixmap stopSquare(int size, const QColor &color = Qt::white);
    static QPixmap copyIcon(int size, const QColor &color = QColor("#9CA3AF"));
    static QPixmap checkIcon(int size, const QColor &color = QColor("#22C55E"));
    static QPixmap clipIcon(int size, const QColor &color = QColor("#9CA3AF"));
    static QPixmap fileIcon(int size, const QColor &color = QColor("#A78BFA"));
    static QPixmap imageIcon(int size, const QColor &color = QColor("#38BDF8"));
    static QPixmap brushIcon(int size, const QColor &color = QColor("#F59E0B"));
    static QPixmap closeSmall(int size, const QColor &color = QColor("#E6E8EF"));
    static QPixmap undoIcon(int size, const QColor &color = QColor("#E6E8EF"));
    static QPixmap trashIcon(int size, const QColor &color = QColor("#EF4444"));
    static QPixmap pencilIcon(int size, const QColor &color = QColor("#9CA3AF"));
    static QPixmap settingsGear(int size, const QColor &color = Qt::white);
    static QPixmap moreDots(int size, const QColor &color = QColor("#9CA3AF"));
    static QPixmap arrowUp(int size, const QColor &color = Qt::white);
    static QPixmap plus(int size, const QColor &color = Qt::white);
    static QPixmap search(int size, const QColor &color = QColor("#9CA3AF"));
    static QPixmap chatBubble(int size, const QColor &color = QColor("#9CA3AF"));
    static QPixmap moon(int size, const QColor &color = QColor("#9CA3AF"));
    static QPixmap filterIcon(int size, const QColor &color = QColor("#9CA3AF"));
    static QPixmap pinIcon(int size, const QColor &color = QColor("#9CA3AF"));
    static QPixmap chevronRight(int size, const QColor &color = QColor("#9CA3AF"));
    static QPixmap home(int size, const QColor &color = QColor("#9CA3AF"));
    static QPixmap palette(int size, const QColor &color = QColor("#9CA3AF"));
    static QPixmap robot(int size, const QColor &color = QColor("#9CA3AF"));
    static QPixmap globe(int size, const QColor &color = QColor("#9CA3AF"));
    static QPixmap info(int size, const QColor &color = QColor("#9CA3AF"));
};
