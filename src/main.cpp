#include <QApplication>
#include <QFont>
#include <QStyleFactory>
#include <QPalette>
#include <QTranslator>
#include <QLibraryInfo>
#include <QLocale>
#include <QColor>
#include "app/MainWindow.h"
#include "app/Theme.h"
#include "widgets/AppContextMenuFilter.h"

int main(int argc, char **argv)
{
    QApplication app(argc, argv);

    // ── Тема: всегда тёмная (как было до настроек) ──
    Theme::apply(true);

    QApplication::setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    Theme::applyPalette(app, true);
    app.setStyleSheet(Theme::globalQss(true));

    // ── Русские стандартные строки Qt ──
    QLocale::setDefault(QLocale(QLocale::Russian, QLocale::Russia));
    QTranslator qtTranslator;
    const QString trPath = QLibraryInfo::path(QLibraryInfo::TranslationsPath);
    if (qtTranslator.load(QStringLiteral("qtbase_ru"), trPath))
        app.installTranslator(&qtTranslator);

    QCoreApplication::setOrganizationName(QStringLiteral("SkvizyGPT"));
    QCoreApplication::setApplicationName(QStringLiteral("SkvizyGPT"));

    // ── Шрифт: Segoe UI 10pt, ОБЫЧНОЙ жирности (Normal) ──
    // QSettings (ui/fontWeight, ui/fontFamily, ui/scale) игнорируются —
    // чтобы настройки, сохранённые ранее, не портили шрифт.
    QFont appFont(QStringLiteral("Segoe UI"), 10);
    appFont.setWeight(QFont::Normal);
    app.setFont(appFont);

    app.installEventFilter(new AppContextMenuFilter(&app));

    MainWindow w;
    w.show();
    return app.exec();
}
