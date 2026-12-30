#pragma once
#include <QString>
#include <QSettings>
#include <QApplication>
#include <QPalette>

namespace Theme
{

    // ── Цвета (изменяемые! не const) ──────────────────────────────
    inline QString BgMain = "#0B0C10";
    inline QString BgHeader = "#0E1015";
    inline QString BgCard = "#181A22";
    inline QString BgCardBorder = "#252938";
    inline QString BgCode = "#111219";
    inline QString BgCodeHeader = "#151720";
    inline QString BgPill = "#161822";
    inline QString BgPillBorder = "#282C3C";
    inline QString BgInput = "#151720";
    inline QString BgSidebar = "#10121A";
    inline QString BgHover = "#191D2A";
    inline QString BgSelected = "#242038";
    inline QString BorderSubtle = "#1F2334";
    inline QString BorderSelected = "#3C345B";
    inline QString Accent = "#7C4DFF";
    inline QString AccentHover = "#9066FF";
    inline QString AccentPress = "#6438DF";
    inline QString UserBubble = "#6E48B8";
    inline QString TextPrimary = "#E6E8EF";
    inline QString TextSecond = "#9CA3AF";
    inline QString TextMuted = "#707585";
    inline QString TextDisabled = "#5E6378";
    inline QString GreenOnline = "#22C55E";
    inline QString RedStop = "#EF4444";
    inline QString AmberLoad = "#F59E0B";

    inline constexpr int RadiusControl = 8;
    inline constexpr int RadiusCard = 12;
    inline constexpr int SidebarWidth = 240;
    inline constexpr int SidebarCollapsedWidth = 64;
    inline constexpr int SpacingCompact = 8;
    inline constexpr int SpacingStandard = 14;
    inline constexpr int FontCaption = 11;
    inline constexpr int FontBody = 13;
    inline constexpr int FontHeading = 16;

    // ── Загрузка темы из QSettings и применение ───────────────────
    // Вызывать в main.cpp ПОСЛЕ QApplication, ДО создания виджетов.
    // Смена темы на лету не работает (QSS виджетов хардкодятся при создании) —
    // для смены нужен перезапуск.
    inline bool isDarkFromSettings()
    {
        QSettings s(QStringLiteral("SkvizyGPT"), QStringLiteral("SkvizyGPT"));
        return s.value(QStringLiteral("ui/theme"), QStringLiteral("dark")).toString() != QStringLiteral("light");
    }

    inline void apply(bool dark)
    {
        if (dark)
        {
            BgMain = QStringLiteral("#0B0C10");
            BgHeader = QStringLiteral("#0E1015");
            BgCard = QStringLiteral("#181A22");
            BgCardBorder = QStringLiteral("#252938");
            BgCode = QStringLiteral("#111219");
            BgCodeHeader = QStringLiteral("#151720");
            BgPill = QStringLiteral("#161822");
            BgPillBorder = QStringLiteral("#282C3C");
            BgInput = QStringLiteral("#151720");
            BgSidebar = QStringLiteral("#10121A");
            BgHover = QStringLiteral("#191D2A");
            BgSelected = QStringLiteral("#242038");
            BorderSubtle = QStringLiteral("#1F2334");
            BorderSelected = QStringLiteral("#3C345B");
            Accent = QStringLiteral("#7C4DFF");
            AccentHover = QStringLiteral("#9066FF");
            AccentPress = QStringLiteral("#6438DF");
            UserBubble = QStringLiteral("#6E48B8");
            TextPrimary = QStringLiteral("#E6E8EF");
            TextSecond = QStringLiteral("#9CA3AF");
            TextMuted = QStringLiteral("#707585");
            TextDisabled = QStringLiteral("#5E6378");
            GreenOnline = QStringLiteral("#22C55E");
            RedStop = QStringLiteral("#EF4444");
            AmberLoad = QStringLiteral("#F59E0B");
        }
        else
        {
            // Светлая — частичная (некоторые QSS в виджетах остаются тёмными)
            BgMain = QStringLiteral("#F5F6F8");
            BgHeader = QStringLiteral("#FFFFFF");
            BgCard = QStringLiteral("#FFFFFF");
            BgCardBorder = QStringLiteral("#E1E4EB");
            BgCode = QStringLiteral("#F8F9FB");
            BgCodeHeader = QStringLiteral("#F0F2F6");
            BgPill = QStringLiteral("#FFFFFF");
            BgPillBorder = QStringLiteral("#D6DAE5");
            BgInput = QStringLiteral("#FFFFFF");
            BgSidebar = QStringLiteral("#F0F1F5");
            BgHover = QStringLiteral("#E8EAF0");
            BgSelected = QStringLiteral("#EDE4FF");
            BorderSubtle = QStringLiteral("#E1E4EB");
            BorderSelected = QStringLiteral("#B69CFF");
            Accent = QStringLiteral("#7C4DFF");
            AccentHover = QStringLiteral("#9066FF");
            AccentPress = QStringLiteral("#6438DF");
            UserBubble = QStringLiteral("#8E6CE0");
            TextPrimary = QStringLiteral("#1F2328");
            TextSecond = QStringLiteral("#57606A");
            TextMuted = QStringLiteral("#8C959F");
            TextDisabled = QStringLiteral("#AFB8C1");
            GreenOnline = QStringLiteral("#22A056");
            RedStop = QStringLiteral("#D14343");
            AmberLoad = QStringLiteral("#D99000");
        }
    }

    // ── Глобальные стили ──────────────────────────────────────────
    inline QString cardStyle(const QString &selector = QStringLiteral("QFrame#settingsCard"))
    {
        return QStringLiteral("%1{background:%2;border:1px solid %3;border-radius:%4px;}")
            .arg(selector)
            .arg(BgCard)
            .arg(BgCardBorder)
            .arg(RadiusCard);
    }

    inline QString contextMenuStyle()
    {
        return QStringLiteral(
                   "QMenu{background:%1;border:1px solid %2;border-radius:11px;padding:6px;color:%3;}"
                   "QMenu::item{height:26px;padding:7px 30px 7px 12px;border-radius:%4px;color:%3;font-size:%5px;}"
                   "QMenu::item:selected{background:%6;color:white;}"
                   "QMenu::item:disabled{color:%7;}"
                   "QMenu::separator{height:1px;background:%2;margin:5px 8px;}"
                   "QMenu::icon{padding-left:8px;}")
            .arg(BgCard)
            .arg(BorderSubtle)
            .arg(TextPrimary)
            .arg(RadiusControl)
            .arg(FontBody)
            .arg("#2B2247")
            .arg(TextDisabled);
    }

    inline QString popupStyle()
    {
        return QStringLiteral(
                   "QFrame{background:%1;border:1px solid %2;border-radius:%3px;}"
                   "QScrollArea{background:transparent;border:none;}"
                   "QLineEdit{background:%4;color:%5;border:1px solid %2;border-radius:%6px;padding:7px 9px;}"
                   "QLineEdit:focus{border:1px solid %7;}")
            .arg(BgCard)
            .arg(BgPillBorder)
            .arg(RadiusCard)
            .arg(BgInput)
            .arg(TextPrimary)
            .arg(RadiusControl)
            .arg(Accent);
    }

    inline QString primaryButtonStyle()
    {
        return QStringLiteral(
                   "QPushButton{background:%1;color:white;border:none;border-radius:%4px;padding:9px 22px;font-weight:700;}"
                   "QPushButton:hover{background:%2;}"
                   "QPushButton:pressed{background:%3;}")
            .arg(Accent)
            .arg(AccentHover)
            .arg(AccentPress)
            .arg(RadiusControl);
    }

    // ── Глобальный QSS для main.cpp (по теме) ─────────────────────
    inline QString globalQss(bool dark)
    {
        if (dark)
        {
            return QStringLiteral(R"(
                QMenu { background-color: #171925; border: 1px solid #30344A;
                        border-radius: 10px; padding: 6px; }
                QMenu::item { padding: 8px 32px 8px 14px; border-radius: 6px;
                              color: #D7DBE8; font-size: 12.5px; }
                QMenu::item:selected { background-color: #2B2247; color: #FFFFFF; }
                QMenu::item:disabled { color: #5F657B; }
                QMenu::separator { height: 1px; background: #262A3C; margin: 5px 8px; }
                QToolTip { background-color: #171925; color: #E6E8EF;
                           border: 1px solid #343950; border-radius: 6px;
                           padding: 5px 8px; font-size: 11.5px; }
                QComboBox QAbstractItemView { background-color: #141622;
                    color: #E6E8EF; selection-background-color: #2B2247;
                    selection-color: #FFFFFF; border: 1px solid #30344A;
                    outline: 0; padding: 4px; }
                QScrollBar:vertical { background: transparent; width: 7px; margin: 2px; }
                QScrollBar::handle:vertical { background: #2B2F3E; border-radius: 3px;
                                              min-height: 26px; }
                QScrollBar::handle:vertical:hover { background: #3F465E; }
                QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
            )");
        }
        else
        {
            return QStringLiteral(R"(
                QMenu { background-color: #FFFFFF; border: 1px solid #D6DAE5;
                        border-radius: 10px; padding: 6px; }
                QMenu::item { padding: 8px 32px 8px 14px; border-radius: 6px;
                              color: #1F2328; font-size: 12.5px; }
                QMenu::item:selected { background-color: #EDE4FF; color: #1F2328; }
                QMenu::item:disabled { color: #AFB8C1; }
                QMenu::separator { height: 1px; background: #E1E4EB; margin: 5px 8px; }
                QToolTip { background-color: #FFFFFF; color: #1F2328;
                           border: 1px solid #D6DAE5; border-radius: 6px;
                           padding: 5px 8px; font-size: 11.5px; }
                QComboBox QAbstractItemView { background-color: #FFFFFF;
                    color: #1F2328; selection-background-color: #EDE4FF;
                    selection-color: #1F2328; border: 1px solid #D6DAE5;
                    outline: 0; padding: 4px; }
                QScrollBar:vertical { background: transparent; width: 7px; margin: 2px; }
                QScrollBar::handle:vertical { background: #C7CDD8; border-radius: 3px;
                                              min-height: 26px; }
                QScrollBar::handle:vertical:hover { background: #A5AEBC; }
                QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
            )");
        }
    }

    // ── Палитра для системных элементов (по теме) ─────────────────
    inline void applyPalette(QApplication &app, bool dark)
    {
        QPalette pal;
        if (dark)
        {
            pal.setColor(QPalette::Window, QColor("#0B0C10"));
            pal.setColor(QPalette::WindowText, QColor("#E6E8EF"));
            pal.setColor(QPalette::Base, QColor("#151720"));
            pal.setColor(QPalette::AlternateBase, QColor("#1A1D28"));
            pal.setColor(QPalette::ToolTipBase, QColor("#171925"));
            pal.setColor(QPalette::ToolTipText, QColor("#E6E8EF"));
            pal.setColor(QPalette::Text, QColor("#E6E8EF"));
            pal.setColor(QPalette::Button, QColor("#1B1E2C"));
            pal.setColor(QPalette::ButtonText, QColor("#E6E8EF"));
            pal.setColor(QPalette::BrightText, Qt::white);
            pal.setColor(QPalette::Highlight, QColor("#7C4DFF"));
            pal.setColor(QPalette::HighlightedText, Qt::white);
            pal.setColor(QPalette::PlaceholderText, QColor(156, 163, 175, 130));
            pal.setColor(QPalette::Disabled, QPalette::Text, QColor("#5E6378"));
            pal.setColor(QPalette::Disabled, QPalette::ButtonText, QColor("#5E6378"));
            pal.setColor(QPalette::Disabled, QPalette::WindowText, QColor("#5E6378"));
            pal.setColor(QPalette::Disabled, QPalette::Base, QColor("#11131C"));
        }
        else
        {
            pal.setColor(QPalette::Window, QColor("#F5F6F8"));
            pal.setColor(QPalette::WindowText, QColor("#1F2328"));
            pal.setColor(QPalette::Base, QColor("#FFFFFF"));
            pal.setColor(QPalette::AlternateBase, QColor("#F8F9FB"));
            pal.setColor(QPalette::ToolTipBase, QColor("#FFFFFF"));
            pal.setColor(QPalette::ToolTipText, QColor("#1F2328"));
            pal.setColor(QPalette::Text, QColor("#1F2328"));
            pal.setColor(QPalette::Button, QColor("#E8EAF0"));
            pal.setColor(QPalette::ButtonText, QColor("#1F2328"));
            pal.setColor(QPalette::BrightText, Qt::black);
            pal.setColor(QPalette::Highlight, QColor("#7C4DFF"));
            pal.setColor(QPalette::HighlightedText, Qt::white);
            pal.setColor(QPalette::PlaceholderText, QColor(87, 96, 106, 130));
            pal.setColor(QPalette::Disabled, QPalette::Text, QColor("#AFB8C1"));
            pal.setColor(QPalette::Disabled, QPalette::ButtonText, QColor("#AFB8C1"));
            pal.setColor(QPalette::Disabled, QPalette::WindowText, QColor("#AFB8C1"));
            pal.setColor(QPalette::Disabled, QPalette::Base, QColor("#F0F1F5"));
        }
        app.setPalette(pal);
    }
}
