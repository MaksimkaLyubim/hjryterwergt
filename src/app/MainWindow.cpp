#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>
#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef DWMWA_BORDER_COLOR
#define DWMWA_BORDER_COLOR 34
#endif
#ifndef DWMWCP_DONOTROUND
#define DWMWCP_DONOTROUND 1
#endif
#endif

#include "app/MainWindow.h"
#include "app/Theme.h"
#include "util/IconFactory.h"
#include "dialogs/AISetupDialog.h"
#include "settings/SettingsDialog.h"
#include "engine/ModelLibrary.h"
#include "engine/NativeModelManager.h"
#include "storage/ChatDatabase.h"
#include "util/GgufMetadata.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QProcess>
#include <QCloseEvent>
#include <QResizeEvent>
#include <QShowEvent>
#include <QMenu>
#include <QDialog>
#include <QEventLoop>
#include <QGraphicsBlurEffect>
#include <QGraphicsOpacityEffect>
#include <QApplication>
#include <QSpinBox>
#include <QComboBox>
#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QScrollArea>
#include <QLineEdit>
#include <QPainter>
#include <QInputDialog>
#include <QShortcut>
#include <QKeySequence>
#include <QAction>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUuid>
#include <QTextEdit>
#include <QDateTime>
#include <QTimeZone>
#include <QLocale>
#include <QSysInfo>
#include <QFontMetrics>
#include <QMouseEvent>
#include <QEnterEvent>
#include <QEvent>
#include <QKeyEvent>
#include <QSettings>
#include <QFileDialog>
#include <QFile>
#include <QContextMenuEvent>
#include <QMessageBox>
#include <QFileInfo>
#include <QDir>
#include <QIcon>
#include <QMetaObject>
#include <QPointer>
#include <cmath>
#include <algorithm>
#include <utility>
#include <QScreen>
#include <QGuiApplication>
#include <QEasingCurve>
#include <QSet>
#include <QDebug>
#include <QPushButton>
#include <QToolButton>
#include <QFontComboBox>
#include <QFontDatabase>
#include <QSlider>

#ifndef SKVIZY_DEFAULT_GPU_LAYERS
#define SKVIZY_DEFAULT_GPU_LAYERS 6
#endif
#ifdef Q_OS_WIN
#include <psapi.h>
#include <dxgi1_4.h>
#endif

static QString friendlyModelName(const QString &raw)
{
    QString lower = raw.toLower();
    if (lower.contains("dolphin") || lower.contains("cyber"))
        return "Кибербезопасность";
    if (lower.contains("coder") || lower.contains("heretic"))
        return "C++ Разработчик";
    if (lower.contains("vl") || lower.contains("vision") || lower.contains("llava"))
        return "Анализ изображений (Vision)";
    if (lower.contains("llama"))
        return "Универсальный ИИ";
    return "Локальный ИИ";
}

static QString prettyModelTitle(const QString &path)
{
    QString base = QFileInfo(path).completeBaseName();
    base.replace('_', ' ');
    base = base.simplified();
    if (!base.isEmpty())
        base[0] = base[0].toUpper();
    return base;
}

class ModelPopupItem : public QFrame
{
public:
    ModelPopupItem(const QString &title, const QString &subtitle, bool active,
                   std::function<void()> onClick, QWidget *parent = nullptr)
        : QFrame(parent), m_onClick(std::move(onClick)), m_active(active)
    {
        setAttribute(Qt::WA_StyledBackground, true);
        setCursor(Qt::PointingHandCursor);
        setFixedSize(348, 60);
        applyStyle(false);

        auto *lay = new QHBoxLayout(this);
        lay->setContentsMargins(10, 8, 10, 8);
        lay->setSpacing(10);

        auto *iconLbl = new QLabel();
        iconLbl->setFixedSize(28, 28);
        iconLbl->setAlignment(Qt::AlignCenter);
        iconLbl->setPixmap(IconFactory::aiAvatar(24));
        iconLbl->setStyleSheet("background:transparent; border:none;");
        iconLbl->setAttribute(Qt::WA_TransparentForMouseEvents, true);

        auto *col = new QVBoxLayout();
        col->setContentsMargins(0, 0, 0, 0);
        col->setSpacing(2);

        auto *tLbl = new QLabel(title);
        tLbl->setStyleSheet(
            "color:#F0F2F8; font-size:13px; font-weight:600; background:transparent; border:none;");
        tLbl->setAttribute(Qt::WA_TransparentForMouseEvents, true);

        auto *sLbl = new QLabel(subtitle);
        sLbl->setStyleSheet(
            "color:#8E93A2; font-size:10.5px; background:transparent; border:none;");
        sLbl->setAttribute(Qt::WA_TransparentForMouseEvents, true);

        col->addWidget(tLbl);
        col->addWidget(sLbl);

        auto *checkLbl = new QLabel(QStringLiteral("✓"));
        checkLbl->setFixedSize(20, 20);
        checkLbl->setAlignment(Qt::AlignCenter);
        checkLbl->setStyleSheet(
            "background:#7C4DFF; color:white; border-radius:10px; "
            "font-size:11px; font-weight:800; border:none;");
        checkLbl->setVisible(active);
        checkLbl->setAttribute(Qt::WA_TransparentForMouseEvents, true);

        lay->addWidget(iconLbl, 0, Qt::AlignVCenter);
        lay->addLayout(col, 1);
        lay->addWidget(checkLbl, 0, Qt::AlignVCenter);
    }

protected:
    void mousePressEvent(QMouseEvent *e) override
    {
        if (e->button() == Qt::LeftButton)
            e->accept();
        else
            QFrame::mousePressEvent(e);
    }

    bool event(QEvent *e) override
    {
        if (e->type() == QEvent::Enter)
            applyStyle(true);
        else if (e->type() == QEvent::Leave)
            applyStyle(false);
        return QFrame::event(e);
    }

    void mouseReleaseEvent(QMouseEvent *e) override
    {
        if (e->button() == Qt::LeftButton && rect().contains(e->position().toPoint()))
        {
            if (m_onClick)
            {
                auto cb = std::move(m_onClick);
                m_onClick = nullptr;
                if (cb)
                    cb();
            }
        }
        QFrame::mouseReleaseEvent(e);
    }

private:
    void applyStyle(bool hover)
    {
        if (hover)
            setStyleSheet("QFrame { background:#1E2235; border:1px solid #353B55; border-radius:10px; }");
        else if (m_active)
            setStyleSheet("QFrame { background:#231D38; border:1px solid #4A3A75; border-radius:10px; }");
        else
            setStyleSheet("QFrame { background:transparent; border:1px solid transparent; border-radius:10px; }");
    }

    std::function<void()> m_onClick;
    bool m_active = false;
};

class ChatSidebarRow final : public QFrame
{
public:
    ChatSidebarRow(const QString &title, const QString &timeText,
                   bool active, const QString &chatId,
                   std::function<void()> onOpen,
                   std::function<void(const QPoint &)> onContextMenu,
                   std::function<void()> onRename,
                   std::function<void()> onDelete,
                   QWidget *parent = nullptr)
        : QFrame(parent),
          m_fullTitle(title),
          m_chatId(chatId),
          m_onOpen(std::move(onOpen)),
          m_onContextMenu(std::move(onContextMenu)),
          m_onRename(std::move(onRename)),
          m_onDelete(std::move(onDelete)),
          m_active(active)
    {
        setObjectName("chatSidebarRow");
        setFixedHeight(38);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setCursor(Qt::PointingHandCursor);
        setAttribute(Qt::WA_StyledBackground, true);

        auto *row = new QHBoxLayout(this);
        row->setContentsMargins(10, 0, 8, 0);
        row->setSpacing(6);

        m_iconLbl = new QLabel(this);
        m_iconLbl->setFixedSize(16, 16);
        m_iconLbl->setAlignment(Qt::AlignCenter);
        m_iconLbl->setStyleSheet("background:transparent; border:none;");
        m_iconLbl->setAttribute(Qt::WA_TransparentForMouseEvents, true);

        m_titleLbl = new QLabel(this);
        m_titleLbl->setMinimumWidth(0);
        m_titleLbl->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        m_titleLbl->setAttribute(Qt::WA_TransparentForMouseEvents, true);

        m_timeLbl = new QLabel(timeText, this);
        m_timeLbl->setStyleSheet(
            "color:#6E7388; font-size:11px; background:transparent; border:none;");
        m_timeLbl->setAttribute(Qt::WA_TransparentForMouseEvents, true);

        // Карандаш / корзина — видны только на hover
        m_renameBtn = new QToolButton(this);
        m_renameBtn->setIcon(QIcon(IconFactory::pencilIcon(14, QColor("#AEB4C5"))));
        m_renameBtn->setIconSize(QSize(14, 14));
        m_renameBtn->setFixedSize(24, 24);
        m_renameBtn->setCursor(Qt::PointingHandCursor);
        m_renameBtn->setToolTip(QStringLiteral("Переименовать"));
        m_renameBtn->setStyleSheet(
            "QToolButton { background:transparent; border:none; border-radius:6px; }"
            "QToolButton:hover { background:#2B2F42; }");
        m_renameBtn->hide();
        connect(m_renameBtn, &QToolButton::clicked, this, [this]()
                {
            if (m_onRename) m_onRename(); });

        m_deleteBtn = new QToolButton(this);
        m_deleteBtn->setIcon(QIcon(IconFactory::trashIcon(14, QColor("#EF4444"))));
        m_deleteBtn->setIconSize(QSize(14, 14));
        m_deleteBtn->setFixedSize(24, 24);
        m_deleteBtn->setCursor(Qt::PointingHandCursor);
        m_deleteBtn->setToolTip(QStringLiteral("Удалить"));
        m_deleteBtn->setStyleSheet(
            "QToolButton { background:transparent; border:none; border-radius:6px; }"
            "QToolButton:hover { background:#2B2F42; }");
        m_deleteBtn->hide();
        connect(m_deleteBtn, &QToolButton::clicked, this, [this]()
                {
            if (m_onDelete) m_onDelete(); });

        m_dot = new QLabel(this);
        m_dot->setFixedSize(6, 6);
        m_dot->setStyleSheet(
            "background:#A78BFA; border-radius:3px; border:none;");
        m_dot->setVisible(m_active);
        m_dot->setAttribute(Qt::WA_TransparentForMouseEvents, true);

        row->addWidget(m_iconLbl, 0, Qt::AlignVCenter);
        row->addWidget(m_titleLbl, 1, Qt::AlignVCenter);
        row->addWidget(m_timeLbl, 0, Qt::AlignVCenter);
        row->addWidget(m_renameBtn, 0, Qt::AlignVCenter);
        row->addWidget(m_deleteBtn, 0, Qt::AlignVCenter);
        row->addWidget(m_dot, 0, Qt::AlignVCenter);

        applyStyle();
        updateTitleElide();
    }

    void setActive(bool active)
    {
        if (m_active == active)
            return;
        m_active = active;
        applyStyle();
    }

    void setTitle(const QString &title)
    {
        m_fullTitle = title;
        updateTitleElide();
    }

    QString chatId() const { return m_chatId; }

protected:
    void mousePressEvent(QMouseEvent *e) override
    {
        if (e->button() == Qt::LeftButton && m_onOpen)
            m_onOpen();
        QFrame::mousePressEvent(e);
    }

    void contextMenuEvent(QContextMenuEvent *e) override
    {
        if (m_onContextMenu)
            m_onContextMenu(e->globalPos());
        e->accept();
    }

    void enterEvent(QEnterEvent *e) override
    {
        m_hovered = true;
        if (m_timeLbl)
            m_timeLbl->setVisible(false);
        if (m_renameBtn)
            m_renameBtn->setVisible(true);
        if (m_deleteBtn)
            m_deleteBtn->setVisible(true);
        applyStyle();
        QFrame::enterEvent(e);
    }

    void leaveEvent(QEvent *e) override
    {
        m_hovered = false;
        if (m_timeLbl)
            m_timeLbl->setVisible(true);
        if (m_renameBtn)
            m_renameBtn->setVisible(false);
        if (m_deleteBtn)
            m_deleteBtn->setVisible(false);
        applyStyle();
        QFrame::leaveEvent(e);
    }

    void resizeEvent(QResizeEvent *e) override
    {
        QFrame::resizeEvent(e);
        updateTitleElide();
    }

private:
    void applyStyle()
    {
        QString bg, border;
        if (m_active)
        {
            bg = "#2D2447";
            border = "#4A3A75";
        }
        else if (m_hovered)
        {
            bg = "#1B1E2C";
            border = "transparent";
        }
        else
        {
            bg = "transparent";
            border = "transparent";
        }

        setStyleSheet(QStringLiteral(
                          "QFrame#chatSidebarRow { background:%1; border:1px solid %2; "
                          "border-radius:10px; }")
                          .arg(bg, border));

        const QString titleColor =
            m_active ? QStringLiteral("#FFFFFF")
                     : (m_hovered ? QStringLiteral("#FFFFFF")
                                  : QStringLiteral("#D7DAE5"));
        if (m_titleLbl)
            m_titleLbl->setStyleSheet(QStringLiteral(
                                          "color:%1; background:transparent; border:none; font-size:12.5px;")
                                          .arg(titleColor));

        const QString iconColor =
            m_active ? QStringLiteral("#C4B5FD") : QStringLiteral("#8E93A2");
        if (m_iconLbl)
            m_iconLbl->setPixmap(IconFactory::chatBubble(15, QColor(iconColor)));
        if (m_dot)
            m_dot->setVisible(m_active);
    }

    void updateTitleElide()
    {
        if (!m_titleLbl)
            return;
        const int w = m_titleLbl->width();
        if (w > 4)
            m_titleLbl->setText(QFontMetrics(m_titleLbl->font())
                                    .elidedText(m_fullTitle, Qt::ElideRight, w));
        else
            m_titleLbl->setText(m_fullTitle);
    }

    QLabel *m_iconLbl = nullptr;
    QLabel *m_titleLbl = nullptr;
    QLabel *m_timeLbl = nullptr;
    QLabel *m_dot = nullptr;
    QToolButton *m_renameBtn = nullptr;
    QToolButton *m_deleteBtn = nullptr;
    QString m_fullTitle;
    QString m_chatId;
    std::function<void()> m_onOpen;
    std::function<void(const QPoint &)> m_onContextMenu;
    std::function<void()> m_onRename;
    std::function<void()> m_onDelete;
    bool m_active = false;
    bool m_hovered = false;
};

class SidebarSectionHeader final : public QFrame
{
public:
    SidebarSectionHeader(const QString &title, int count, bool collapsed,
                         std::function<void()> onToggle, QWidget *parent = nullptr)
        : QFrame(parent), m_onToggle(std::move(onToggle))
    {
        setCursor(Qt::PointingHandCursor);
        setFixedHeight(30);
        setStyleSheet(QStringLiteral("background:transparent;border:none;"));
        auto *lay = new QHBoxLayout(this);
        lay->setContentsMargins(8, 0, 8, 0);
        lay->setSpacing(6);

        auto *titleLabel = new QLabel(title, this);
        titleLabel->setStyleSheet(QStringLiteral(
            "color:#8E8EA8;font-size:12px;font-weight:700;background:transparent;border:none;"));
        titleLabel->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        lay->addWidget(titleLabel, 0, Qt::AlignVCenter);

        if (count > 0)
        {
            auto *badge = new QLabel(QString::number(count), this);
            badge->setFixedSize(20, 20);
            badge->setAlignment(Qt::AlignCenter);
            badge->setStyleSheet(QStringLiteral(
                "color:#C0C4D4;font-size:11px;font-weight:700;background:#2A2E3E;"
                "border-radius:10px;border:none;"));
            badge->setAttribute(Qt::WA_TransparentForMouseEvents, true);
            lay->addWidget(badge, 0, Qt::AlignVCenter);
        }

        lay->addStretch(1);
        auto *chevron = new QLabel(this);
        chevron->setPixmap(collapsed ? IconFactory::chevronRight(14, QColor("#6E7388"))
                                     : IconFactory::chevronDown(14, QColor("#6E7388")));
        chevron->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        lay->addWidget(chevron, 0, Qt::AlignVCenter);
    }

protected:
    void mousePressEvent(QMouseEvent *e) override
    {
        if (e->button() == Qt::LeftButton && m_onToggle)
            m_onToggle();
        QFrame::mousePressEvent(e);
    }

private:
    std::function<void()> m_onToggle;
};
class SidebarResizeHandle final : public QWidget
{
public:
    std::function<void(int)> onResize; // delta X (пиксели)
    std::function<void()> onResizeFinished;

    explicit SidebarResizeHandle(QWidget *parent = nullptr) : QWidget(parent)
    {
        setFixedWidth(6);
        setCursor(Qt::SizeHorCursor);
        setAttribute(Qt::WA_Hover, true);
        setMouseTracking(true);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        if (m_hovered || m_dragging)
        {
            QPainter p(this);
            p.fillRect(QRect(2, 6, 2, height() - 12), QColor("#4A3A75"));
        }
    }

    void enterEvent(QEnterEvent *e) override
    {
        m_hovered = true;
        update();
        QWidget::enterEvent(e);
    }

    void leaveEvent(QEvent *e) override
    {
        m_hovered = false;
        update();
        QWidget::leaveEvent(e);
    }

    void mousePressEvent(QMouseEvent *e) override
    {
        if (e->button() == Qt::LeftButton)
        {
            m_dragging = true;
            m_lastGlobalX = e->globalPosition().x();
            update();
            e->accept();
        }
    }

    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (!m_dragging)
            return;
        const qreal curX = e->globalPosition().x();
        const int delta = static_cast<int>(curX - m_lastGlobalX);
        m_lastGlobalX = curX;
        if (delta != 0 && onResize)
            onResize(delta);
        e->accept();
    }

    void mouseReleaseEvent(QMouseEvent *e) override
    {
        if (m_dragging && e->button() == Qt::LeftButton)
        {
            m_dragging = false;
            update();
            if (onResizeFinished)
                onResizeFinished();
            e->accept();
        }
    }

private:
    bool m_hovered = false;
    bool m_dragging = false;
    qreal m_lastGlobalX = 0;
};

MainWindow::MainWindow()
{
    setWindowFlags(Qt::Window | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setAttribute(Qt::WA_NoSystemBackground, true);
#ifdef SKVIZY_VERSION
    setWindowTitle(QStringLiteral("SkvizyGPT %1").arg(QStringLiteral(SKVIZY_VERSION)));
#else
    setWindowTitle(QStringLiteral("SkvizyGPT"));
#endif
    setWindowIcon(QIcon(IconFactory::appLogo(64)));
    qApp->installEventFilter(this);
    resize(1120, 720);
    setMinimumSize(820, 560);

    setStyleSheet(R"(
        QMainWindow { background:transparent; }
        QLabel { color:#E6E8EF; }
        QScrollArea { border:none; background:transparent; }
        QScrollBar:vertical { background:transparent; width:7px; margin:2px; }
        QScrollBar::handle:vertical { background:#2B2F3E; border-radius:3px; min-height:26px; }
        QScrollBar::handle:vertical:hover { background:#3F465E; }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height:0; }
        QScrollBar:horizontal { background:transparent; height:7px; margin:2px; }
        QScrollBar::handle:horizontal { background:#2B2F3E; border-radius:3px; min-width:26px; }
        QScrollBar::handle:horizontal:hover { background:#3F465E; }
        QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width:0; }
    )");

    m_nam = new QNetworkAccessManager(this);

    auto *central = new QWidget();
    central->setAttribute(Qt::WA_TranslucentBackground, true);
    central->setStyleSheet("background:transparent;");

    auto *outerLay = new QVBoxLayout(central);
    outerLay->setContentsMargins(0, 0, 0, 0);
    outerLay->setSpacing(0);

    m_rootFrame = new QFrame();
    m_rootFrame->setObjectName("windowRoot");
    m_rootFrame->setAttribute(Qt::WA_StyledBackground, true);

    m_rootFrameLay = new QVBoxLayout(m_rootFrame);
    m_rootFrameLay->setSpacing(0);

    m_topWrap = new QFrame();
    m_topWrap->setObjectName("topWrap");
    auto *topLay = new QVBoxLayout(m_topWrap);
    topLay->setContentsMargins(0, 0, 0, 0);
    topLay->setSpacing(0);
    topLay->addWidget(buildTitleBar());
    topLay->addWidget(buildHeaderBar());
    m_rootFrameLay->addWidget(m_topWrap);

    auto *workspace = new QWidget();
    workspace->setStyleSheet("background:transparent;");
    auto *workspaceLay = new QHBoxLayout(workspace);
    workspaceLay->setContentsMargins(10, 8, 10, 10);
    workspaceLay->setSpacing(10);

    QWidget *chatSidebar = buildChatSidebar();
    m_stack = new QStackedWidget();
    m_stack->setStyleSheet("background:transparent;");

    workspaceLay->setSpacing(4);
    workspaceLay->addWidget(chatSidebar);

    m_sidebarHandle = new SidebarResizeHandle();
    m_sidebarHandle->onResize = [this](int delta)
    {
        if (m_sidebarCollapsed || m_sidebarAutoCollapsed)
            return;
        if (m_sidebarAnimation)
            m_sidebarAnimation->stop();
        m_sidebarUserWidth = qBound(kSidebarMinWidth,
                                    m_sidebarUserWidth + delta,
                                    kSidebarMaxWidth);
        if (m_chatSidebar)
        {
            m_chatSidebar->setMinimumWidth(m_sidebarUserWidth);
            m_chatSidebar->setMaximumWidth(m_sidebarUserWidth);
        }
    };
    m_sidebarHandle->onResizeFinished = [this]()
    {
        QSettings s(QStringLiteral("SkvizyGPT"), QStringLiteral("SkvizyGPT"));
        s.setValue(QStringLiteral("ui/sidebarUserWidth"), m_sidebarUserWidth);
    };
    workspaceLay->addWidget(m_sidebarHandle);
    workspaceLay->addWidget(m_stack, 1);
    m_rootFrameLay->addWidget(workspace, 1);

    outerLay->addWidget(m_rootFrame);
    setCentralWidget(central);

    updateWindowShape();

    m_statsTimer = new QTimer(this);
    connect(m_statsTimer, &QTimer::timeout, this, [this]()
            { updateSystemStats(); });
    m_statsTimer->start(1500);

    m_loadTimer = new QTimer(this);
    m_loadTimer->setInterval(350);
    connect(m_loadTimer, &QTimer::timeout, this, [this]()
            {
        m_loadDots = (m_loadDots + 1) % 4;
        if (m_modelLoading && m_statusLbl) {
            m_statusLbl->setText("Загрузка" + QString(m_loadDots, '.'));
        } });

    m_reconnectTimer = new QTimer(this);
    m_reconnectTimer->setInterval(4000);
    connect(m_reconnectTimer, &QTimer::timeout, this, [this]()
            {
        if (!m_isOnline) fetchModels(); });

    QSettings settings("SkvizyGPT", "SkvizyGPT");
    const int savedThreadCount = settings.value("generation/cpuThreads", -1).toInt();
    if (savedThreadCount > 0)
        m_numThread = qBound(1, savedThreadCount, 64);
    else
        m_numThread = qMax(1, qMin(64, []
                                   {
#ifdef Q_OS_WIN
            DWORD length = 0;
            GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr, &length);
            if (length > 0)
            {
                QByteArray buffer(static_cast<int>(length), '\0');
                if (GetLogicalProcessorInformationEx(RelationProcessorCore,
                                                      reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(buffer.data()),
                                                      &length))
                {
                    int cores = 0;
                    const char *cursor = buffer.constData();
                    const char *end = cursor + length;
                    while (cursor < end)
                    {
                        const auto *info = reinterpret_cast<const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX *>(cursor);
                        if (info->Relationship == RelationProcessorCore)
                            ++cores;
                        cursor += info->Size;
                    }
                    if (cores > 0)
                        return cores;
                }
            }
#endif
            return qMax(1, QThread::idealThreadCount() / 2); }()));
    const int storedContext = settings.value("generation/contextSize", m_numCtx).toInt();
    m_numCtx = (storedContext == 2048 || storedContext == 4096 || storedContext == 8192) ? storedContext : 4096;
    const double storedTemperature = settings.value("generation/temperature", m_temperature).toDouble();
    m_temperature = (storedTemperature >= 0.0 && storedTemperature <= 2.0) ? storedTemperature : 0.3;
    m_autoUnload = settings.value("models/autoUnload", m_autoUnload).toBool();
    m_gpuLayers = qBound(-1, settings.value("native/gpuLayers", SKVIZY_DEFAULT_GPU_LAYERS).toInt(), 999);
    m_samplerSettings.temperature = static_cast<float>(m_temperature);
    m_samplerSettings.topK = qBound(0, settings.value("sampler/topK", 40).toInt(), 1000);
    m_samplerSettings.topP = qBound(0.01f, settings.value("sampler/topP", 0.90).toFloat(), 1.0f);
    m_samplerSettings.minP = qBound(0.0f, settings.value("sampler/minP", 0.05).toFloat(), 1.0f);
    m_samplerSettings.repeatPenalty = qBound(0.5f, settings.value("sampler/repeatPenalty", 1.10).toFloat(), 2.0f);
    m_samplerSettings.repeatLastN = qBound(0, settings.value("sampler/repeatLastN", 64).toInt(), 4096);
    m_samplerSettings.frequencyPenalty = qBound(-2.0f, settings.value("sampler/frequencyPenalty", 0.0).toFloat(), 2.0f);
    m_samplerSettings.presencePenalty = qBound(-2.0f, settings.value("sampler/presencePenalty", 0.0).toFloat(), 2.0f);
    m_samplerSettings.maxTokens = qBound(1, settings.value("sampler/maxTokens", 1024).toInt(), 8192);
    m_samplerSettings.seed = settings.value("sampler/seed", 0xFFFFFFFFu).toUInt();
    m_persona = settings.value("assistant/persona").toString();
    m_customRules = settings.value("assistant/customRules").toString();

    m_sidebarCollapsed = settings.value("ui/sidebarCollapsed", false).toBool();
    m_sidebarUserWidth = settings.value("ui/sidebarUserWidth", Theme::SidebarWidth).toInt();
    m_sidebarUserWidth = qBound(kSidebarMinWidth, m_sidebarUserWidth, kSidebarMaxWidth);
    applyChatSidebarState(false);

    {
        QString dbError;
        if (!ChatDatabase::instance().open(&dbError))
        {
            QMessageBox::warning(this, QStringLiteral("База данных"),
                                 QStringLiteral("Не удалось открыть базу чатов:\n") + dbError);
        }
    }
    loadChatIndex();
    {
        const QStringList collapsed =
            settings.value(QStringLiteral("ui/collapsedSections")).toStringList();
        m_sectionCollapsed = QSet<QString>(collapsed.begin(), collapsed.end());
    }
    auto *newChatShortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+N")), this);
    connect(newChatShortcut, &QShortcut::activated, this, [this]()
            {
        QString target = m_activeModel;
        if (target.isEmpty() && !m_allModels.isEmpty())
            target = m_allModels.first();
        createChat(target); });

    if (!settings.contains("backend"))
    {
        AISetupDialog setup(this);
        if (setup.exec() == QDialog::Accepted)
            m_nativeBackend = (setup.selectedBackend() == AISetupDialog::Native);
        else
            m_nativeBackend = true;
        settings.setValue("backend", m_nativeBackend ? "native" : "ollama");
    }
    else
    {
        m_nativeBackend = settings.value("backend").toString() != "ollama";
    }
    if (m_nativeBackend)
    {
        m_nativeManager = new NativeModelManager(this);
        loadNativeModels();
    }
    else
    {
        fetchModels();
    }
    updateSystemStats();
}

MainWindow::~MainWindow()
{
    for (auto *page : m_pages)
    {
        if (page)
        {
            page->stopGeneration();
            page->waitForGeneration();
        }
    }

    if (m_nativeOperationThread)
    {
        // FIX: сначала disconnect deleteLater, иначе ручной delete + отложенный deleteLater = UB
        disconnect(m_nativeOperationThread.data(), nullptr, m_nativeOperationThread.data(), nullptr);
        m_nativeOperationThread->wait();
        delete m_nativeOperationThread.data();
        m_nativeOperationThread = nullptr;
    }

    const auto pages = m_pages.values();
    m_pages.clear();
    for (ChatPage *page : pages)
    {
        if (page)
            delete page;
    }

    if (m_nativeManager)
    {
        delete m_nativeManager;
        m_nativeManager = nullptr;
    }
}

void MainWindow::updateWindowShape()
{
    bool maxed = isMaximized() || isFullScreen();

    if (maxed)
    {
        m_rootFrameLay->setContentsMargins(0, 0, 0, 0);
        m_rootFrame->setStyleSheet(QStringLiteral(
                                       "QFrame#windowRoot { background:%1; border:none; border-radius:0px; }")
                                       .arg(Theme::BgMain));
        m_topWrap->setStyleSheet(QStringLiteral(
                                     "QFrame#topWrap { background:%1; border:none; border-radius:0px; "
                                     "border-bottom:1px solid %2; }")
                                     .arg(Theme::BgHeader, Theme::BorderSubtle));
        if (m_closeBtn)
        {
            m_closeBtn->setStyleSheet(
                "QPushButton { background:transparent; color:#C5CAD8; border:none; font-size:13px; }"
                "QPushButton:hover { background:#E81123; color:white; }");
        }
    }
    else
    {
        m_rootFrameLay->setContentsMargins(1, 1, 1, 1);
        m_rootFrame->setStyleSheet(QStringLiteral(
                                       "QFrame#windowRoot { background:%1; border:1px solid %2; border-radius:14px; }")
                                       .arg(Theme::BgMain, Theme::BorderSubtle));
        m_topWrap->setStyleSheet(QStringLiteral(
                                     "QFrame#topWrap { background:%1; border:none; "
                                     "border-top-left-radius:13px; border-top-right-radius:13px; "
                                     "border-bottom:1px solid %2; }")
                                     .arg(Theme::BgHeader, Theme::BorderSubtle));
        if (m_closeBtn)
        {
            m_closeBtn->setStyleSheet(
                "QPushButton { background:transparent; color:#C5CAD8; border:none; font-size:13px; "
                "border-top-right-radius:13px; }"
                "QPushButton:hover { background:#E81123; color:white; border-top-right-radius:13px; }");
        }
    }
}

void MainWindow::showEvent(QShowEvent *e)
{
    QMainWindow::showEvent(e);
    updateWindowShape();
    applyRoundedCorners();
}

void MainWindow::resizeEvent(QResizeEvent *e)
{
    QMainWindow::resizeEvent(e);

    const bool wasAutoCollapsed = m_sidebarAutoCollapsed;
    constexpr int sidebarCollapseBreakpoint = 980;
    if (width() >= sidebarCollapseBreakpoint)
    {
        m_sidebarAutoCollapsed = false;
        m_sidebarAutoCollapseDismissed = false;
    }
    else if (!m_sidebarAutoCollapseDismissed)
    {
        m_sidebarAutoCollapsed = true;
    }

    if (wasAutoCollapsed != m_sidebarAutoCollapsed)
        applyChatSidebarState(false);
}

void MainWindow::changeEvent(QEvent *e)
{
    QMainWindow::changeEvent(e);
    if (e->type() == QEvent::WindowStateChange)
    {
        updateWindowShape();
        applyRoundedCorners();
    }
}

void MainWindow::applyRoundedCorners()
{
#ifdef Q_OS_WIN
    if (auto *hwnd = reinterpret_cast<HWND>(winId()))
    {
        BOOL dark = TRUE;
        DwmSetWindowAttribute(hwnd, 20, &dark, sizeof(dark));

        DWORD cornerPref = DWMWCP_DONOTROUND;
        DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &cornerPref, sizeof(cornerPref));

        COLORREF borderCol = RGB(38, 42, 59);
        DwmSetWindowAttribute(hwnd, DWMWA_BORDER_COLOR, &borderCol, sizeof(borderCol));

        MARGINS margins;
        if (isMaximized() || isFullScreen())
        {
            margins = {0, 0, 0, 0};
        }
        else
        {
            margins = {1, 1, 1, 1};
        }
        DwmExtendFrameIntoClientArea(hwnd, &margins);
    }
#endif
}

QWidget *MainWindow::buildTitleBar()
{
    auto *bar = new QFrame();
    bar->setFixedHeight(36);
    bar->setStyleSheet("background:transparent; border:none;");
    auto *lay = new QHBoxLayout(bar);
    lay->setContentsMargins(14, 0, 0, 0);
    lay->setSpacing(8);

    auto *iconLbl = new QLabel();
    iconLbl->setPixmap(IconFactory::appLogo(16));
    iconLbl->setStyleSheet("background:transparent; border:none;");

    auto *titleLbl = new QLabel("SkvizyGPT");
    titleLbl->setStyleSheet(
        "color:#C5CAD8; font-size:12px; font-weight:600; background:transparent; border:none;");

    lay->addWidget(iconLbl);
    lay->addWidget(titleLbl);
    lay->addStretch();

    auto makeWinBtn = [&](const QString &text, bool isClose)
    {
        auto *btn = new QPushButton(text);
        btn->setFixedSize(42, 36);
        btn->setCursor(Qt::PointingHandCursor);
        if (isClose)
        {
            btn->setStyleSheet(
                "QPushButton { background:transparent; color:#C5CAD8; border:none; font-size:13px; "
                "border-top-right-radius:13px; }"
                "QPushButton:hover { background:#E81123; color:white; border-top-right-radius:13px; }");
        }
        else
        {
            btn->setStyleSheet(
                "QPushButton { background:transparent; color:#C5CAD8; border:none; font-size:13px; }"
                "QPushButton:hover { background:#1E212C; color:white; }");
        }
        return btn;
    };

    auto *minBtn = makeWinBtn("—", false);
    auto *maxBtn = makeWinBtn("□", false);
    m_closeBtn = makeWinBtn("×", true);

    connect(minBtn, &QPushButton::clicked, this, [this]()
            { showMinimized(); });
    connect(maxBtn, &QPushButton::clicked, this, [this, maxBtn]()
            {
        if (isMaximized()) {
            showNormal();
            maxBtn->setText("□");
        } else {
            showMaximized();
            maxBtn->setText("❐");
        } });
    connect(m_closeBtn, &QPushButton::clicked, this, [this]()
            { close(); });

    lay->addWidget(minBtn);
    lay->addWidget(maxBtn);
    lay->addWidget(m_closeBtn);
    return bar;
}

QWidget *MainWindow::buildHeaderBar()
{
    auto *bar = new QFrame();
    bar->setFixedHeight(62);
    bar->setStyleSheet("background:transparent; border:none;");
    auto *lay = new QHBoxLayout(bar);
    lay->setContentsMargins(20, 0, 20, 10);
    lay->setSpacing(14);

    m_modelPill = new QFrame();
    m_modelPill->setFixedSize(300, 40);
    m_modelPill->setCursor(Qt::PointingHandCursor);
    m_modelPill->setStyleSheet(
        "QFrame { background:#161822; border:1px solid #282C3C; border-radius:20px; }"
        "QFrame:hover { border:1px solid #3B82F6; }");
    auto *pLay = new QHBoxLayout(m_modelPill);
    pLay->setContentsMargins(10, 0, 12, 0);
    pLay->setSpacing(8);

    auto *aiIcon = new QLabel();
    aiIcon->setPixmap(IconFactory::aiAvatar(24));
    aiIcon->setStyleSheet("background:transparent; border:none;");

    m_modelNameLbl = new QLabel("Загрузка...");
    m_modelNameLbl->setStyleSheet(
        "color:#F0F2F8; font-size:13.5px; font-weight:600; background:transparent; border:none;");

    auto *chev = new QLabel();
    chev->setPixmap(IconFactory::chevronDown(16, QColor("#9CA3AF")));
    chev->setStyleSheet("background:transparent; border:none;");

    pLay->addWidget(aiIcon);
    pLay->addWidget(m_modelNameLbl, 1);
    pLay->addWidget(chev);

    auto *pillBtn = new QPushButton(m_modelPill);
    pillBtn->setFlat(true);
    pillBtn->setCursor(Qt::PointingHandCursor);
    pillBtn->setStyleSheet("QPushButton { background:transparent; border:none; border-radius:20px; }");
    pillBtn->setGeometry(0, 0, 300, 40);
    connect(pillBtn, &QPushButton::clicked, this, [this]()
            { showModelPopup(); });

    // Статус Online/Offline/Загрузка... (фиксированная ширина 132px, чтобы текст не обрезался)
    auto *statusWrap = new QFrame();
    statusWrap->setFixedSize(132, 32);
    statusWrap->setStyleSheet("background:transparent; border:none;");
    auto *stLay = new QHBoxLayout(statusWrap);
    stLay->setContentsMargins(6, 0, 6, 0);
    stLay->setSpacing(6);

    m_statusDot = new QLabel();
    m_statusDot->setFixedSize(8, 8);
    m_statusDot->setStyleSheet("background:#EF4444; border-radius:4px;");

    m_statusLbl = new QLabel("Offline");
    m_statusLbl->setStyleSheet("color:#EF4444; font-size:12.5px;");

    stLay->addWidget(m_statusDot);
    stLay->addWidget(m_statusLbl);
    stLay->addStretch();

    auto *statusBtn = new QPushButton(statusWrap);
    statusBtn->setFlat(true);
    statusBtn->setCursor(Qt::PointingHandCursor);
    statusBtn->setStyleSheet("QPushButton { background:transparent; border:none; }");
    statusBtn->setGeometry(0, 0, 132, 32);
    statusBtn->setToolTip(m_nativeBackend ? "Встроенный движок" : "Нажмите, чтобы проверить подключение");
    connect(statusBtn, &QPushButton::clicked, this, [this]()
            { if (m_nativeBackend) loadNativeModels(); else fetchModels(); });

    lay->addWidget(m_modelPill);
    lay->addWidget(statusWrap);
    lay->addStretch();

    auto *statsPill = new QFrame();
    statsPill->setFixedHeight(38);
    statsPill->setStyleSheet(
        "QFrame { background:#141620; border:1px solid #232736; border-radius:19px; }");
    auto *sLay = new QHBoxLayout(statsPill);
    sLay->setContentsMargins(14, 0, 14, 0);
    sLay->setSpacing(10);

    auto *pulseLbl = new QLabel();
    pulseLbl->setPixmap(IconFactory::pulse(18, QColor("#A78BFA")));
    pulseLbl->setStyleSheet("background:transparent; border:none;");

    m_cpuLbl = new QLabel("CPU: 0%");
    m_cpuLbl->setStyleSheet("color:#D0D4E0; font-size:12.5px; background:transparent; border:none;");

    m_ramLbl = new QLabel("RAM: 0.0 GB");
    m_ramLbl->setStyleSheet("color:#D0D4E0; font-size:12.5px; background:transparent; border:none;");
    m_vramLbl = new QLabel("GPU: —");
    m_vramLbl->setStyleSheet("color:#D0D4E0; font-size:12.5px; background:transparent; border:none;");

    sLay->addWidget(pulseLbl);
    sLay->addWidget(m_cpuLbl);
    sLay->addWidget(m_ramLbl);
    sLay->addWidget(m_vramLbl);
    lay->addWidget(statsPill);

    auto *boltBtn = new QPushButton();
    boltBtn->setFixedSize(40, 40);
    boltBtn->setCursor(Qt::PointingHandCursor);
    boltBtn->setIcon(QIcon(IconFactory::bolt(20, Qt::white)));
    boltBtn->setIconSize(QSize(20, 20));
    boltBtn->setStyleSheet(
        "QPushButton { background:#7C4DFF; border:none; border-radius:12px; }"
        "QPushButton:hover { background:#9066FF; }"
        "QPushButton:pressed { background:#6438DF; }");
    connect(boltBtn, &QPushButton::clicked, this, [this, boltBtn]()
            { showQuickMenu(boltBtn); });
    lay->addWidget(boltBtn);

    return bar;
}

#ifdef Q_OS_WIN
bool MainWindow::nativeEvent(const QByteArray &eventType, void *message, qintptr *result)
{
    if (eventType == "windows_generic_MSG")
    {
        MSG *msg = static_cast<MSG *>(message);
        if (msg->message == WM_NCHITTEST)
        {
            int x = GET_X_LPARAM(msg->lParam);
            int y = GET_Y_LPARAM(msg->lParam);
            QPoint localPos = mapFromGlobal(QPoint(x, y));

            if (!isMaximized() && !isFullScreen())
            {
                const int border = 7;
                bool left = localPos.x() < border;
                bool right = localPos.x() >= width() - border;
                bool top = localPos.y() < border;
                bool bottom = localPos.y() >= height() - border;

                if (top && left)
                {
                    *result = HTTOPLEFT;
                    return true;
                }
                if (top && right)
                {
                    *result = HTTOPRIGHT;
                    return true;
                }
                if (bottom && left)
                {
                    *result = HTBOTTOMLEFT;
                    return true;
                }
                if (bottom && right)
                {
                    *result = HTBOTTOMRIGHT;
                    return true;
                }
                if (left)
                {
                    *result = HTLEFT;
                    return true;
                }
                if (right)
                {
                    *result = HTRIGHT;
                    return true;
                }
                if (top)
                {
                    *result = HTTOP;
                    return true;
                }
                if (bottom)
                {
                    *result = HTBOTTOM;
                    return true;
                }
            }

            if (localPos.y() <= 36 && localPos.x() < width() - 130)
            {
                *result = HTCAPTION;
                return true;
            }
        }
    }
    return QMainWindow::nativeEvent(eventType, message, result);
}
#endif

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (m_modelPopup)
    {
        if (event->type() == QEvent::KeyPress)
        {
            auto *keyEvent = static_cast<QKeyEvent *>(event);
            if (keyEvent->key() == Qt::Key_Escape)
            {
                m_modelPopup->hide();
                m_modelPopup->deleteLater();
                m_modelPopup = nullptr;
                return true;
            }
        }

        if (event->type() == QEvent::MouseButtonPress)
        {
            auto *mouseEvent = static_cast<QMouseEvent *>(event);
            if (auto *widget = qobject_cast<QWidget *>(watched))
            {
                if (!m_modelPopup->isAncestorOf(widget) &&
                    widget != m_modelPill &&
                    !m_modelPill->isAncestorOf(widget))
                {
                    m_modelPopup->hide();
                    m_modelPopup->deleteLater();
                    m_modelPopup = nullptr;
                }
            }
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::closeEvent(QCloseEvent *e)
{
    for (auto *page : m_pages)
    {
        if (page)
        {
            page->stopGeneration();
            page->waitForGeneration();
        }
    }
    if (m_nativeOperationThread)
        m_nativeOperationThread->wait();
    if (!m_nativeBackend)
    {
        for (const QString &m : m_loadedModels)
        {
            QProcess::startDetached("ollama", {"stop", m});
        }
    }
    QMainWindow::closeEvent(e);
}

void MainWindow::updateModelLabel()
{
    if (!m_modelNameLbl)
        return;
    QString friendly = m_nativeBackend ? prettyModelTitle(m_activeModel) : friendlyModelName(m_activeModel);
    if (friendly.isEmpty())
        friendly = "Локальный ИИ";
    QFontMetrics fm(m_modelNameLbl->font());
    QString elided = fm.elidedText(friendly, Qt::ElideRight, 225);
    m_modelNameLbl->setText(elided);
    m_modelNameLbl->setToolTip(friendly + "\nМодель: " + m_activeModel);
    applyModelBadgeToLabel();
}

void MainWindow::applyModelBadgeToLabel()
{
    if (!m_modelNameLbl)
        return;

    if (!m_nativeBackend || m_activeModel.isEmpty())
    {
        m_modelNameLbl->setToolTip(QString());
        return;
    }

    const GgufInfo info = GgufMetadata::read(m_activeModel);
    QStringList badges;
    if (!info.paramSizeLabel().isEmpty())
        badges << info.paramSizeLabel();
    if (!info.quantizationName().isEmpty())
        badges << info.quantizationName();
    if (info.isCodeModel())
        badges << QStringLiteral("код");

    const QString base = prettyModelTitle(m_activeModel);
    const QString label = badges.isEmpty()
                              ? base
                              : base + QStringLiteral(" · ") + badges.join(QStringLiteral(" · "));
    QFontMetrics fm(m_modelNameLbl->font());
    m_modelNameLbl->setText(fm.elidedText(label, Qt::ElideRight, 225));
    m_modelNameLbl->setToolTip(QDir::toNativeSeparators(m_activeModel) +
                               (info.recommendationNote().isEmpty()
                                    ? QString()
                                    : QStringLiteral("\n\n") + info.recommendationNote()));
}

void MainWindow::rebuildPagesForModels()
{
    if (m_chatModels.isEmpty())
    {
        const QString initialModel = m_allModels.isEmpty() ? QString() : m_allModels.first();
        createChat(initialModel);
    }

    for (auto it = m_chatModels.begin(); it != m_chatModels.end(); ++it)
    {
        const QString previousModel = it.value();
        QString model = previousModel;
        if (model.isEmpty() || (!m_allModels.isEmpty() && !m_allModels.contains(model)))
        {
            if (!m_allModels.isEmpty())
                model = m_allModels.first();
            it.value() = model;
            if (model != previousModel)
                ChatDatabase::instance().updateChatModel(it.key(), model);
        }
        if (m_pages.contains(it.key()))
        {
            m_pages.value(it.key())->modelName = model;
            continue;
        }
        auto *page = new ChatPage(model, m_nam, nullptr, m_nativeBackend, m_nativeManager,
                                  it.key(), m_chatTitles.value(it.key(), QStringLiteral("Новый чат")));
        page->setConfig(m_numThread, m_numCtx, m_temperature, m_samplerSettings);
        page->setAssistantProfile(m_persona, m_customRules);
        const QString id = it.key();
        page->onTitleChanged = [this, id](const QString &title)
        {
            m_chatTitles[id] = title;
            saveChatIndex();
            refreshChatList();
        };
        page->onGenerationStateChanged = [this, id](bool running)
        {
            if (!running)
                return;
            m_chatActivity[id] = QDateTime::currentMSecsSinceEpoch();
            ChatDatabase::instance().updateChatActivity(id);
            saveChatIndex();
            refreshChatList();
        };
        m_pages.insert(id, page);
        m_stack->addWidget(page);
    }
    refreshChatList();
    saveChatIndex();
    if (m_activeChatId.isEmpty() || !m_pages.contains(m_activeChatId))
    {
        const QString firstId = m_chatModels.keys().isEmpty() ? QString() : m_chatModels.keys().first();
        if (!firstId.isEmpty())
            activateChat(firstId);
    }
    else
    {
        m_stack->setCurrentWidget(m_pages.value(m_activeChatId));
        m_activeModel = m_chatModels.value(m_activeChatId, m_activeModel);
        updateModelLabel();
    }
}

void MainWindow::loadChatIndex()
{
    m_chatModels.clear();
    m_chatTitles.clear();
    m_chatActivity.clear();
    m_chatPinned.clear();
    m_activeChatId.clear();

    if (!ChatDatabase::instance().isOpen())
        return;

    const auto chats = ChatDatabase::instance().listChats();
    for (const auto &c : chats)
    {
        m_chatModels.insert(c.id, c.model);
        m_chatTitles.insert(c.id, c.title);
        m_chatActivity.insert(c.id, c.lastActivity);
        if (c.pinned)
            m_chatPinned.insert(c.id);
    }
    QSettings s("SkvizyGPT", "SkvizyGPT");
    m_activeChatId = s.value("ui/activeChatId").toString();
    if (!m_chatModels.contains(m_activeChatId) && !m_chatModels.isEmpty())
        m_activeChatId = m_chatModels.keys().first();
}

void MainWindow::saveChatIndex() const
{
    QSettings s("SkvizyGPT", "SkvizyGPT");
    s.setValue("ui/activeChatId", m_activeChatId);
}

void MainWindow::refreshChatList()
{
    if (!m_chatListLay)
        return;

    while (QLayoutItem *it = m_chatListLay->takeAt(0))
    {
        if (QWidget *w = it->widget())
            w->deleteLater();
        delete it;
    }
    m_chatRowById.clear();

    const QString query = m_chatSearch ? m_chatSearch->text().trimmed() : QString();
    const bool searching = !query.isEmpty();

    if (m_chatModels.isEmpty())
    {
        auto *empty = new QLabel(QStringLiteral("Нет диалогов"));
        empty->setAlignment(Qt::AlignCenter);
        empty->setStyleSheet(
            "color:#6E7388; font-size:12px; padding:20px; "
            "border:none; background:transparent;");
        m_chatListLay->addWidget(empty);
        m_chatListLay->addStretch(1);
        return;
    }

    const QDate today = QDate::currentDate();
    const QDate yesterday = today.addDays(-1);

    QStringList ids;
    for (auto it = m_chatModels.constBegin(); it != m_chatModels.constEnd(); ++it)
    {
        const QString &id = it.key();
        if (!query.isEmpty() &&
            !m_chatTitles.value(id).contains(query, Qt::CaseInsensitive))
            continue;
        const bool pinned = m_chatPinned.contains(id);
        if (m_chatFilter == QStringLiteral("pinned") && !pinned)
            continue;
        if (m_chatFilter == QStringLiteral("regular") && pinned)
            continue;
        ids << id;
    }

    std::sort(ids.begin(), ids.end(), [this](const QString &a, const QString &b)
              {
        const bool pa = m_chatPinned.contains(a);
        const bool pb = m_chatPinned.contains(b);
        if (pa != pb) return pa > pb;
        const qint64 ta = m_chatActivity.value(a, 0);
        const qint64 tb = m_chatActivity.value(b, 0);
        if (ta != tb) return ta > tb;
        return m_chatTitles.value(a).localeAwareCompare(m_chatTitles.value(b)) < 0; });

    if (ids.isEmpty())
    {
        auto *empty = new QLabel(QStringLiteral("Ничего не найдено"));
        empty->setAlignment(Qt::AlignCenter);
        empty->setStyleSheet(
            "color:#6E7388; font-size:12px; padding:20px; "
            "border:none; background:transparent;");
        m_chatListLay->addWidget(empty);
        m_chatListLay->addStretch(1);
        return;
    }

    QStringList pinnedIds, todayIds, yesterdayIds, earlierIds;
    for (const QString &id : ids)
    {
        if (m_chatPinned.contains(id))
        {
            pinnedIds << id;
        }
        else
        {
            const QDate d = QDateTime::fromMSecsSinceEpoch(
                                m_chatActivity.value(id))
                                .date();
            if (d == today)
                todayIds << id;
            else if (d == yesterday)
                yesterdayIds << id;
            else
                earlierIds << id;
        }
    }

    auto addSection = [this, searching, today, yesterday](
                          const QString &key, const QString &title,
                          const QStringList &sectionIds, bool showBadge)
    {
        if (sectionIds.isEmpty())
            return;
        // При активном поиске — секции всегда раскрыты
        const bool collapsed = m_sectionCollapsed.contains(key) && !searching;
        auto *hdr = new SidebarSectionHeader(
            title, showBadge ? sectionIds.size() : 0, collapsed,
            [this, key]()
            { toggleSection(key); });
        m_chatListLay->addWidget(hdr);
        if (collapsed)
            return;

        for (const QString &id : sectionIds)
        {
            const QDateTime dt = QDateTime::fromMSecsSinceEpoch(
                m_chatActivity.value(id));
            const QDate d = dt.date();
            const QString timeStr = (d == today || d == yesterday)
                                        ? dt.toString(QStringLiteral("HH:mm"))
                                        : dt.toString(QStringLiteral("dd.MM"));
            const bool active = (id == m_activeChatId);
            auto *row = new ChatSidebarRow(
                m_chatTitles.value(id, QStringLiteral("Новый чат")),
                timeStr, active, id,
                [this, id]()
                {
                    QTimer::singleShot(0, this, [this, id]()
                                       {
                        if (id != m_activeChatId) activateChat(id); });
                },
                [this, id](const QPoint &globalPos)
                {
                    showChatContextMenu(id, globalPos);
                },
                [this, id]()
                {
                    QTimer::singleShot(0, this, [this, id]()
                                       { renameChat(id); });
                },
                [this, id]()
                {
                    QTimer::singleShot(0, this, [this, id]()
                                       {
                        if (m_chatModels.size() <= 1) {
                            showInternalToast(QStringLiteral("Должен остаться хотя бы один чат."), false);
                            return;
                        }
                        deleteChatById(id); });
                });
            m_chatRowById.insert(id, row);
            m_chatListLay->addWidget(row);
        }
    };

    addSection(QStringLiteral("pinned"), QStringLiteral("Чаты"), pinnedIds, true);
    addSection(QStringLiteral("today"), QStringLiteral("Сегодня"), todayIds, false);
    addSection(QStringLiteral("yesterday"), QStringLiteral("Вчера"), yesterdayIds, false);
    addSection(QStringLiteral("earlier"), QStringLiteral("Ранее"), earlierIds, false);

    m_chatListLay->addStretch(1);
}

void MainWindow::createChat(const QString &model, const QString &title)
{
    // FIX: если модель не задана — берём активную или первую доступную.
    // Раньше при пустом m_activeModel (после импорта, но до switchModel)
    // создавался чат с пустой моделью, и отправить сообщение было нельзя.
    QString targetModel = model;
    if (targetModel.isEmpty())
        targetModel = m_activeModel;
    if (targetModel.isEmpty() && !m_allModels.isEmpty())
        targetModel = m_allModels.first();

    const QString id = ChatDatabase::instance().createChat(
        title.isEmpty() ? QStringLiteral("Новый чат") : title, targetModel);
    if (id.isEmpty())
    {
        QMessageBox::warning(this, QStringLiteral("Чат"),
                             QStringLiteral("Не удалось создать чат в БД."));
        return;
    }
    m_chatModels.insert(id, targetModel);
    m_chatTitles.insert(id, title.isEmpty() ? QStringLiteral("Новый чат") : title);
    m_chatActivity.insert(id, QDateTime::currentMSecsSinceEpoch());

    auto *page = new ChatPage(targetModel, m_nam, nullptr, m_nativeBackend,
                              m_nativeManager, id, title);
    page->setConfig(m_numThread, m_numCtx, m_temperature, m_samplerSettings);
    page->setAssistantProfile(m_persona, m_customRules);
    page->onTitleChanged = [this, id](const QString &newTitle)
    {
        m_chatTitles[id] = newTitle;
        ChatDatabase::instance().updateChatTitle(id, newTitle);
        saveChatIndex();
        refreshChatList();
    };
    page->onGenerationStateChanged = [this, id](bool running)
    {
        if (running)
        {
            m_chatActivity[id] = QDateTime::currentMSecsSinceEpoch();
            ChatDatabase::instance().updateChatActivity(id);
            saveChatIndex();
            refreshChatList();
        }
    };

    m_pages.insert(id, page);
    m_stack->addWidget(page);
    m_activeChatId = id;
    if (!targetModel.isEmpty())
        m_activeModel = targetModel;

    refreshChatList();
    saveChatIndex();
    m_stack->setCurrentWidget(page);
    updateModelLabel();

    if (!targetModel.isEmpty())
        preloadModel(targetModel);
}

void MainWindow::activateChat(const QString &chatId)
{
    if (!m_chatModels.contains(chatId))
        return;
    if (auto *current = dynamic_cast<ChatPage *>(m_stack->currentWidget()))
        current->stopGeneration();
    const QString oldModel = m_activeModel;
    m_activeChatId = chatId;
    m_chatActivity[chatId] = QDateTime::currentMSecsSinceEpoch();
    ChatDatabase::instance().updateChatActivity(chatId);

    const QString model = m_chatModels.value(chatId);
    if (!model.isEmpty())
    {
        m_activeModel = model;
        updateModelLabel();
    }
    if (m_pages.contains(chatId))
        m_stack->setCurrentWidget(m_pages.value(chatId));
    refreshChatList();
    saveChatIndex();
    if (model.isEmpty())
        return;

    if (!m_nativeBackend && m_autoUnload && !oldModel.isEmpty() && oldModel != model &&
        m_loadedModels.contains(oldModel))
    {
        setLoadingStatus(true);
        unloadModel(oldModel, [this, oldModel, model]()
                    {
            m_loadedModels.remove(oldModel);
            setLoadingStatus(false);
            preloadModel(model); });
    }
    else
    {
        preloadModel(model);
    }
}
QWidget *MainWindow::buildChatSidebar()
{
    m_chatSidebar = new QFrame();
    m_chatSidebar->setObjectName("chatSidebarRoot");
    m_chatSidebar->setAttribute(Qt::WA_StyledBackground, true);
    m_chatSidebar->setStyleSheet(QStringLiteral(
                                     "QFrame#chatSidebarRoot { background:%1; "
                                     "border:1px solid %2; border-radius:12px; }")
                                     .arg(Theme::BgSidebar, Theme::BorderSubtle));
    m_chatSidebar->setFixedWidth(m_sidebarUserWidth);

    m_sideLay = new QVBoxLayout(m_chatSidebar);
    m_sideLay->setContentsMargins(12, 12, 12, 12);
    m_sideLay->setSpacing(10);

    // ── Шапка: «Чаты» + кнопка сворачивания ──
    {
        auto *headerRow = new QHBoxLayout();
        headerRow->setContentsMargins(2, 0, 0, 0);
        headerRow->setSpacing(4);

        m_sidebarTitleLbl = new QLabel(QStringLiteral("Чаты"));
        m_sidebarTitleLbl->setStyleSheet(
            "color:#8E8EA8; font-size:12px; font-weight:700; "
            "background:transparent; border:none;");
        headerRow->addWidget(m_sidebarTitleLbl, 0, Qt::AlignVCenter);
        headerRow->addStretch(1);

        m_sidebarToggleBtn = new QPushButton(QStringLiteral("‹"));
        m_sidebarToggleBtn->setFixedSize(24, 24);
        m_sidebarToggleBtn->setCursor(Qt::PointingHandCursor);
        m_sidebarToggleBtn->setToolTip(QStringLiteral("Свернуть панель"));
        m_sidebarToggleBtn->setStyleSheet(
            "QPushButton { background:transparent; color:#8E93A2; border:none; "
            "  border-radius:6px; font-size:16px; font-weight:700; padding:0; }"
            "QPushButton:hover { background:#1B1E2C; color:#E6E8EF; }");
        connect(m_sidebarToggleBtn, &QPushButton::clicked,
                this, [this]()
                { toggleChatSidebar(); });
        headerRow->addWidget(m_sidebarToggleBtn, 0, Qt::AlignVCenter);

        m_sideLay->addLayout(headerRow);
    }

    // ── Кнопка «+ Новый диалог» ──
    m_newChatBtn = new QPushButton();
    m_newChatBtn->setFixedHeight(38);
    m_newChatBtn->setFixedWidth(160);
    m_newChatBtn->setIcon(QIcon(IconFactory::plus(14, QColor("#A78BFA"))));
    m_newChatBtn->setIconSize(QSize(14, 14));
    m_newChatBtn->setText(QStringLiteral("Новый диалог"));
    m_newChatBtn->setCursor(Qt::PointingHandCursor);
    m_newChatBtn->setToolTip(QStringLiteral("Новый диалог (Ctrl+N)"));
    m_newChatBtn->setStyleSheet(
        "QPushButton { background:#1E1E2A; color:#E0E4F0; "
        "  border:1px solid #2A2A3E; border-radius:10px; "
        "  padding:0 12px; font-size:13px; font-weight:600; "
        "  text-align:left; }"
        "QPushButton:hover { background:#252538; border-color:#4A3A75; }"
        "QPushButton:pressed { background:#2C2C42; }");
    connect(m_newChatBtn, &QPushButton::clicked, this, [this]()
            {
        QString target = m_activeModel;
        if (target.isEmpty() && !m_allModels.isEmpty())
            target = m_allModels.first();
        createChat(target); });
    m_sideLay->addWidget(m_newChatBtn, 0, Qt::AlignHCenter);

    // ── Поиск ──
    m_chatSearch = new QLineEdit();
    m_chatSearch->setPlaceholderText(QStringLiteral("Поиск диалогов..."));
    m_chatSearch->setClearButtonEnabled(true);
    m_chatSearch->addAction(
        QIcon(IconFactory::search(14, QColor("#8E93A2"))),
        QLineEdit::LeadingPosition);
    QAction *filterAct = m_chatSearch->addAction(
        QIcon(IconFactory::filterIcon(14, QColor("#8E93A2"))),
        QLineEdit::TrailingPosition);
    m_chatSearch->setFixedHeight(36);
    m_chatSearch->setStyleSheet(
        "QLineEdit { background:#181822; color:#E6E8EF; "
        "  border:1px solid #262A3A; border-radius:10px; "
        "  padding:0 8px 0 4px; font-size:12.5px; }"
        "QLineEdit:hover { border-color:#30344A; }"
        "QLineEdit:focus { border:1px solid #4A3A75; background:#1C1C28; }");
    connect(m_chatSearch, &QLineEdit::textChanged,
            this, [this](const QString &)
            { refreshChatList(); });
    connect(filterAct, &QAction::triggered, this, [this]()
            {
        QMenu menu(this);
        menu.setAttribute(Qt::WA_TranslucentBackground, true);
        menu.setStyleSheet(Theme::contextMenuStyle());
        QAction *allAct  = menu.addAction(QStringLiteral("Все"));
        QAction *pinAct  = menu.addAction(QStringLiteral("Закреплённые"));
        QAction *regAct  = menu.addAction(QStringLiteral("Обычные"));
        const QPoint pos = m_chatSearch->mapToGlobal(
            QPoint(m_chatSearch->width() - 8, m_chatSearch->height()));
        QAction *chosen = menu.exec(pos);
        if (chosen == allAct)      m_chatFilter = QStringLiteral("all");
        else if (chosen == pinAct) m_chatFilter = QStringLiteral("pinned");
        else if (chosen == regAct) m_chatFilter = QStringLiteral("regular");
        else return;
        refreshChatList(); });
    m_sideLay->addWidget(m_chatSearch);

    // ── Список чатов ──
    m_chatScroll = new QScrollArea();
    m_chatScroll->setWidgetResizable(true);
    m_chatScroll->setFrameShape(QFrame::NoFrame);
    m_chatScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_chatScroll->setStyleSheet(
        "QScrollArea { background:transparent; border:none; }"
        "QScrollArea > QWidget > QWidget { background:transparent; }"
        "QScrollBar:vertical { background:transparent; width:6px; margin:0; }"
        "QScrollBar::handle:vertical { background:#2B2F3E; border-radius:3px; "
        "  min-height:26px; }"
        "QScrollBar::handle:vertical:hover { background:#3F465E; }"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height:0; }");
    m_chatListContainer = new QWidget();
    m_chatListContainer->setStyleSheet("background:transparent;");
    m_chatListLay = new QVBoxLayout(m_chatListContainer);
    m_chatListLay->setContentsMargins(0, 0, 0, 0);
    m_chatListLay->setSpacing(2);
    m_chatScroll->setWidget(m_chatListContainer);
    m_sideLay->addWidget(m_chatScroll, 1);

    // ── Bottom stretch — Expanding в collapsed, Fixed в expanded ──
    m_sidebarBottomStretch = new QSpacerItem(0, 0, QSizePolicy::Minimum, QSizePolicy::Fixed);
    m_sideLay->addItem(m_sidebarBottomStretch);

    // ── Настройки ──
    m_settingsBtn = new QPushButton(QStringLiteral("Настройки"));
    m_settingsBtn->setIcon(QIcon(IconFactory::settingsGear(16, QColor("#C0C4D4"))));
    m_settingsBtn->setIconSize(QSize(16, 16));
    m_settingsBtn->setCursor(Qt::PointingHandCursor);
    m_settingsBtn->setFixedHeight(36);
    m_settingsBtn->setStyleSheet(
        "QPushButton { background:transparent; color:#C0C4D4; "
        "  border:none; border-radius:10px; padding:0 10px; "
        "  text-align:left; font-size:13px; }"
        "QPushButton:hover { background:#1B1E2C; color:#FFFFFF; }");
    connect(m_settingsBtn, &QPushButton::clicked, this,
            [this]()
            { showSettingsDialog(); });
    m_sideLay->addWidget(m_settingsBtn);

    // ── Анимация ширины ──
    m_sidebarAnimation = new QPropertyAnimation(m_chatSidebar, "maximumWidth", this);
    m_sidebarAnimation->setDuration(180);
    m_sidebarAnimation->setEasingCurve(QEasingCurve::InOutCubic);
    connect(m_sidebarAnimation, &QPropertyAnimation::valueChanged,
            this, [this](const QVariant &v)
            {
        const int w = v.toInt();
        if (m_chatSidebar) {
            m_chatSidebar->setMinimumWidth(w);
            m_chatSidebar->setMaximumWidth(w);
        } });

    return m_chatSidebar;
}

void MainWindow::toggleChatSidebar()
{
    if (m_sidebarAutoCollapsed)
    {
        m_sidebarCollapsed = false;
        m_sidebarAutoCollapsed = false;
        m_sidebarAutoCollapseDismissed = true;
    }
    else
    {
        m_sidebarCollapsed = !m_sidebarCollapsed;
    }
    QSettings s(QStringLiteral("SkvizyGPT"), QStringLiteral("SkvizyGPT"));
    s.setValue(QStringLiteral("ui/sidebarCollapsed"), m_sidebarCollapsed);

    const bool collapsed = m_sidebarCollapsed || m_sidebarAutoCollapsed;
    const int target = collapsed ? kSidebarCollapsedWidth : m_sidebarUserWidth;
    if (m_sidebarAnimation && m_chatSidebar)
    {
        m_sidebarAnimation->stop();
        m_sidebarAnimation->setStartValue(m_chatSidebar->maximumWidth());
        m_sidebarAnimation->setEndValue(target);
        m_sidebarAnimation->start();
    }
    applyChatSidebarState(true);
}

void MainWindow::applyChatSidebarState(bool animateWidth)
{
    if (!m_chatSidebar)
        return;

    const bool collapsed = m_sidebarCollapsed || m_sidebarAutoCollapsed;
    const int target = collapsed ? kSidebarCollapsedWidth : m_sidebarUserWidth;

    // Сворачивание: заголовок скрывается, кнопка меняет стрелку
    if (m_sidebarTitleLbl)
        m_sidebarTitleLbl->setVisible(!collapsed);
    if (m_sidebarToggleBtn)
    {
        m_sidebarToggleBtn->setText(collapsed ? QStringLiteral("›") : QStringLiteral("‹"));
        m_sidebarToggleBtn->setToolTip(collapsed
                                           ? QStringLiteral("Развернуть панель")
                                           : QStringLiteral("Свернуть панель"));
    }

    // Поиск и список — скрыть в collapsed
    if (m_chatSearch)
        m_chatSearch->setVisible(!collapsed);
    if (m_chatScroll)
    {
        if (collapsed)
        {
            m_chatScroll->setVisible(false);
            if (m_sideLay->indexOf(m_chatScroll) != -1)
                m_sideLay->removeWidget(m_chatScroll);
        }
        else
        {
            m_chatScroll->setVisible(true);
            if (m_sideLay->indexOf(m_chatScroll) == -1)
                m_sideLay->insertWidget(2, m_chatScroll, 1);
        }
    }

    // Bottom stretch: Expanding в collapsed (прижать кнопки к верху),
    // Fixed в expanded (scroll уже имеет stretch 1)
    if (m_sidebarBottomStretch)
    {
        m_sidebarBottomStretch->changeSize(
            0, 0, QSizePolicy::Minimum,
            collapsed ? QSizePolicy::Expanding : QSizePolicy::Fixed);
        m_sideLay->invalidate();
    }

    // Кнопка «+ Новый диалог»
    if (m_newChatBtn)
    {
        if (collapsed)
        {
            m_newChatBtn->setFixedSize(38, 38);
            m_newChatBtn->setText(QString());
            m_newChatBtn->setIconSize(QSize(16, 16));
            m_newChatBtn->setStyleSheet(
                "QPushButton { background:#7C4DFF; color:white; "
                "  border:none; border-radius:19px; padding:0; }"
                "QPushButton:hover { background:#9066FF; }");
        }
        else
        {
            m_newChatBtn->setFixedHeight(38);
            m_newChatBtn->setMinimumWidth(0);
            m_newChatBtn->setMaximumWidth(160);
            m_newChatBtn->setText(QStringLiteral("Новый диалог"));
            m_newChatBtn->setIconSize(QSize(14, 14));
            m_newChatBtn->setStyleSheet(
                "QPushButton { background:#1E1E2A; color:#E0E4F0; "
                "  border:1px solid #2A2A3E; border-radius:10px; "
                "  padding:0 12px; font-size:13px; font-weight:600; "
                "  text-align:left; }"
                "QPushButton:hover { background:#252538; border-color:#4A3A75; }"
                "QPushButton:pressed { background:#2C2C42; }");
        }
        m_sideLay->setAlignment(m_newChatBtn, Qt::AlignHCenter);
    }

    // Настройки
    if (collapsed)
    {
        if (m_settingsBtn)
        {
            m_settingsBtn->setText(QString());
            m_settingsBtn->setFixedSize(38, 38);
            m_settingsBtn->setStyleSheet(
                "QPushButton { background:transparent; color:#AEB4C5; "
                "  border:none; border-radius:10px; padding:0; }"
                "QPushButton:hover { background:#1B1E2C; color:#FFFFFF; }");
            m_sideLay->setAlignment(m_settingsBtn, Qt::AlignHCenter);
        }
    }
    else
    {
        if (m_settingsBtn)
        {
            m_settingsBtn->setText(QStringLiteral("Настройки"));
            m_settingsBtn->setMinimumWidth(0);
            m_settingsBtn->setMaximumWidth(QWIDGETSIZE_MAX);
            m_settingsBtn->setFixedHeight(36);
            m_settingsBtn->setStyleSheet(
                "QPushButton { background:transparent; color:#C0C4D4; "
                "  border:none; border-radius:10px; padding:0 10px; "
                "  text-align:left; font-size:13px; }"
                "QPushButton:hover { background:#1B1E2C; color:#FFFFFF; }");
            m_sideLay->setAlignment(m_settingsBtn, Qt::Alignment());
        }
    }

    // Resize-handle: только когда развёрнут
    if (m_sidebarHandle)
        m_sidebarHandle->setVisible(!collapsed);

    if (!animateWidth)
    {
        m_chatSidebar->setMinimumWidth(target);
        m_chatSidebar->setMaximumWidth(target);
    }
}

void MainWindow::renameCurrentChat()
{
    renameChat(m_activeChatId);
}

void MainWindow::renameChat(const QString &chatId)
{
    if (chatId.isEmpty() || !m_chatModels.contains(chatId))
        return;

    bool accepted = false;
    const QString currentTitle = m_chatTitles.value(chatId);
    const QString title = QInputDialog::getText(
                              this, QStringLiteral("Переименовать чат"),
                              QStringLiteral("Название:"), QLineEdit::Normal,
                              currentTitle, &accepted)
                              .trimmed()
                              .left(80);
    if (!accepted || title.isEmpty() || title == currentTitle)
        return;
    if (!ChatDatabase::instance().updateChatTitle(chatId, title))
    {
        QMessageBox::warning(this, QStringLiteral("Переименование чата"),
                             QStringLiteral("Не удалось сохранить название чата."));
        return;
    }

    m_chatTitles[chatId] = title;
    if (m_pages.contains(chatId))
        m_pages.value(chatId)->setChatTitle(title);
    if (m_chatRowById.contains(chatId))
        m_chatRowById.value(chatId)->setTitle(title);
    saveChatIndex();
    refreshChatList();
}

void MainWindow::deleteChatById(const QString &chatId)
{
    if (chatId.isEmpty() || !m_chatModels.contains(chatId))
        return;

    if (m_chatModels.size() <= 1)
    {
        QMessageBox::information(this, QStringLiteral("Удаление чата"),
                                 QStringLiteral("Должен остаться хотя бы один чат."));
        return;
    }

    const bool deletingActiveChat = (m_activeChatId == chatId);
    ChatPage *page = m_pages.value(chatId, nullptr);
    if (page)
    {
        page->stopGeneration();
        page->waitForGeneration();
    }
    if (!ChatDatabase::instance().deleteChat(chatId))
    {
        QMessageBox::warning(this, QStringLiteral("Удаление чата"),
                             QStringLiteral("Не удалось удалить чат из базы данных."));
        return;
    }
    if (page)
    {
        m_stack->removeWidget(page);
        m_pages.remove(chatId);
        page->deleteLater();
    }
    m_chatModels.remove(chatId);
    m_chatTitles.remove(chatId);
    m_chatActivity.remove(chatId);
    m_chatPinned.remove(chatId);

    if (deletingActiveChat)
    {
        QString nextId;
        qint64 latestActivity = -1;
        for (auto it = m_chatActivity.constBegin(); it != m_chatActivity.constEnd(); ++it)
        {
            if (it.value() > latestActivity)
            {
                latestActivity = it.value();
                nextId = it.key();
            }
        }
        m_activeChatId.clear();
        refreshChatList();
        if (!nextId.isEmpty())
            activateChat(nextId);
    }
    else
    {
        refreshChatList();
        saveChatIndex();
    }
}

void MainWindow::pinChat(const QString &chatId, bool pinned)
{
    if (chatId.isEmpty() || !m_chatModels.contains(chatId))
        return;
    if (!ChatDatabase::instance().setChatPinned(chatId, pinned))
    {
        QMessageBox::warning(this, QStringLiteral("Закрепление чата"),
                             QStringLiteral("Не удалось сохранить состояние закрепления."));
        return;
    }
    if (pinned)
        m_chatPinned.insert(chatId);
    else
        m_chatPinned.remove(chatId);
    refreshChatList();
}

void MainWindow::showChatContextMenu(const QString &chatId, const QPoint &globalPos)
{
    if (chatId.isEmpty() || !m_chatModels.contains(chatId))
        return;
    const bool pinned = m_chatPinned.contains(chatId);

    QMenu menu(this);
    menu.setAttribute(Qt::WA_TranslucentBackground, true);
    menu.setStyleSheet(Theme::contextMenuStyle());
    QAction *pinAction = menu.addAction(
        pinned ? QStringLiteral("Открепить") : QStringLiteral("Закрепить"));
    menu.addSeparator();
    QAction *renameAction = menu.addAction(QStringLiteral("Переименовать"));
    QAction *deleteAction = menu.addAction(QStringLiteral("Удалить"));
    QAction *chosen = menu.exec(globalPos);

    if (chosen == pinAction)
        pinChat(chatId, !pinned);
    else if (chosen == renameAction)
        renameChat(chatId);
    else if (chosen == deleteAction)
    {
        if (m_chatModels.size() <= 1)
        {
            showInternalToast(QStringLiteral("Должен остаться хотя бы один чат."), false);
            return;
        }
        deleteChatById(chatId);
    }
}

void MainWindow::toggleSection(const QString &sectionId)
{
    if (m_sectionCollapsed.contains(sectionId))
        m_sectionCollapsed.remove(sectionId);
    else
        m_sectionCollapsed.insert(sectionId);

    QStringList collapsed = m_sectionCollapsed.values();
    std::sort(collapsed.begin(), collapsed.end());
    QSettings settings(QStringLiteral("SkvizyGPT"), QStringLiteral("SkvizyGPT"));
    settings.setValue(QStringLiteral("ui/collapsedSections"), collapsed);
    refreshChatList();
}

void MainWindow::checkModelInventory(bool notify)
{
    if (!m_nativeBackend)
        return;

    const QStringList found = ModelLibrary::models();
    QDir modelDirectory(ModelLibrary::rootPath());
    QStringList physicallyPresent;
    const QFileInfoList modelFiles =
        modelDirectory.entryInfoList(QStringList{QStringLiteral("*.gguf")}, QDir::Files, QDir::Name);
    for (const QFileInfo &info : modelFiles)
        physicallyPresent << info.absoluteFilePath();

    QSettings settings(QStringLiteral("SkvizyGPT"), QStringLiteral("SkvizyGPT"));
    QStringList known = settings.value(QStringLiteral("models/knownFiles")).toStringList();

    // На старой установке регистрируем уже имеющиеся файлы без ложных уведомлений.
    if (known.isEmpty())
        known = physicallyPresent;

    QStringList missing;
    QStringList unavailable;
    for (const QString &path : known)
    {
        const QFileInfo info(path);
        if (!info.exists() && !m_missingModelPaths.contains(path))
        {
            missing << path;
            m_missingModelPaths.insert(path);
        }
        else if (info.exists() && (!info.isFile() || !info.isReadable()) &&
                 !m_unavailableModelPaths.contains(path))
        {
            unavailable << path;
            m_unavailableModelPaths.insert(path);
        }
    }

    // Новые файлы автоматически попадают в реестр.
    for (const QString &path : found)
    {
        m_missingModelPaths.remove(path);
        m_unavailableModelPaths.remove(path);
        if (!known.contains(path))
            known << path;
    }
    for (const QString &path : physicallyPresent)
    {
        m_missingModelPaths.remove(path);
        if (!known.contains(path))
            known << path;
        if (!QFileInfo(path).isReadable() && !m_unavailableModelPaths.contains(path))
        {
            unavailable << path;
            m_unavailableModelPaths.insert(path);
        }
    }
    settings.setValue(QStringLiteral("models/knownFiles"), known);
    settings.sync();

    const bool changed = (found != m_allModels);
    m_allModels = found;

    if (!missing.isEmpty() && notify)
    {
        QStringList names;
        for (const QString &path : missing)
            names << QFileInfo(path).fileName();
        QMessageBox::warning(this, QStringLiteral("Модель удалена"),
                             QStringLiteral("Следующие модели удалены с компьютера и больше не могут быть загружены:\n\n%1\n\nОни убраны из выбора моделей. При необходимости добавьте GGUF-файлы заново.")
                                 .arg(names.join(QStringLiteral("\n"))));
    }
    if (!unavailable.isEmpty() && notify)
    {
        QStringList names;
        for (const QString &path : unavailable)
            names << QFileInfo(path).fileName();
        QMessageBox::warning(this, QStringLiteral("Модель недоступна"),
                             QStringLiteral("Файлы следующих моделей существуют, но сейчас не читаются:\n\n%1\n\nПроверьте доступ и повторите попытку. Они не помечены как удалённые.")
                                 .arg(names.join(QStringLiteral("\n"))));
    }

    const bool activeModelDeleted = !m_activeModel.isEmpty() && !QFileInfo::exists(m_activeModel);
    const QFileInfo activeModelInfo(m_activeModel);
    const bool activeModelUnavailable = !m_activeModel.isEmpty() &&
                                        activeModelInfo.exists() && (!activeModelInfo.isFile() || !activeModelInfo.isReadable());
    if (activeModelDeleted)
    {
        const QString deletedPath = m_activeModel;
        const QString deletedName = QFileInfo(deletedPath).fileName();
        m_activeModel.clear();
        if (m_modelNameLbl)
            m_modelNameLbl->setText(QStringLiteral("Модель удалена"));
        setOnlineStatus(false);
        if (notify && !missing.contains(deletedPath))
            QMessageBox::warning(this, QStringLiteral("Активная модель удалена"),
                                 QStringLiteral("Модель «%1» удалена с компьютера. Её нельзя загрузить повторно, пока вы не добавите GGUF-файл заново.")
                                     .arg(deletedName));
    }
    else if (activeModelUnavailable)
    {
        m_activeModel.clear();
        if (m_modelNameLbl)
            m_modelNameLbl->setText(QStringLiteral("Модель недоступна"));
        setOnlineStatus(false);
    }

    if (changed && !m_pages.isEmpty())
        rebuildPagesForModels();
    if ((activeModelDeleted || activeModelUnavailable) && !m_allModels.isEmpty())
    {
        const QString fallbackModel = m_allModels.first();
        QTimer::singleShot(0, this, [this, fallbackModel]()
                           { switchModel(fallbackModel); });
    }
    if (m_allModels.isEmpty() && !m_activeModel.isEmpty() && !QFileInfo::exists(m_activeModel))
    {
        m_activeModel.clear();
        if (m_modelNameLbl)
            m_modelNameLbl->setText(QStringLiteral("Модель удалена"));
        setOnlineStatus(false);
    }
}

void MainWindow::loadNativeModels()
{
    if (!m_modelWatcher)
    {
        m_modelWatcher = new QFileSystemWatcher(this);
        m_modelWatcher->addPath(ModelLibrary::rootPath());
        connect(m_modelWatcher, &QFileSystemWatcher::directoryChanged, this, [this](const QString &)
                { QTimer::singleShot(120, this, [this]()
                                     { checkModelInventory(true); }); });
    }
    checkModelInventory(true);
    const QStringList found = ModelLibrary::models();
    const bool changed = (found != m_allModels) || m_pages.isEmpty();
    m_allModels = found;
    m_isOnline = true;
    if (m_reconnectTimer)
        m_reconnectTimer->stop();
    setOnlineStatus(true);
    if (changed)
        rebuildPagesForModels();
    if (!m_allModels.isEmpty())
    {
        const QString savedModel = m_chatModels.value(m_activeChatId);
        switchModel(m_allModels.contains(savedModel) ? savedModel : m_allModels.first());
    }
    else
    {
        m_activeModel.clear();
        updateModelLabel();
        m_modelNameLbl->setText("Добавьте GGUF-модель");
        QTimer::singleShot(250, this, [this]()
                           { importNativeModels(); });
    }
}

void MainWindow::importNativeModels()
{
    const QStringList files = QFileDialog::getOpenFileNames(this, "Добавить локальные GGUF-модели", QDir::homePath(), "Модели GGUF (*.gguf)");
    if (files.isEmpty())
        return;
    QStringList preview;
    for (const QString &file : files)
    {
        const QFileInfo info(file);
        preview << QString("• %1 — %2").arg(info.fileName(), ModelLibrary::formatSize(info.size()));
    }
    QMessageBox confirm(this);
    confirm.setWindowTitle("Установка локальных моделей");
    confirm.setText(QString("Выбрано моделей: %1\n\n%2\n\nФайлы будут скопированы в отдельную библиотеку SkvizyGPT. Исходники останутся на месте.").arg(files.size()).arg(preview.join("\n")));
    confirm.setInformativeText("Нажмите «Установить», чтобы добавить выбранные GGUF-файлы.");
    confirm.setStandardButtons(QMessageBox::Cancel | QMessageBox::Ok);
    confirm.button(QMessageBox::Ok)->setText("Установить все");
    confirm.button(QMessageBox::Cancel)->setText("Отмена");
    if (confirm.exec() != QMessageBox::Ok)
        return;
    QStringList errors;
    const QStringList added = ModelLibrary::importFiles(files, &errors);
    if (!added.isEmpty())
    {
        m_allModels = ModelLibrary::models();
        checkModelInventory(false);
        rebuildPagesForModels();
        switchModel(added.first());
    }
    if (!errors.isEmpty())
        QMessageBox::warning(this, "Импорт моделей", errors.join("\n"));
    if (added.isEmpty() && errors.isEmpty())
        QMessageBox::information(this, "Импорт моделей", "Файлы не были добавлены.");
}

void MainWindow::fetchModels()
{
    if (m_modelLoading)
        return;

    QNetworkRequest req(QUrl("http://localhost:11434/api/tags"));
    QNetworkReply *reply = m_nam->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply]()
            {
        QStringList newModels;
        bool ok = (reply->error() == QNetworkReply::NoError);
        if (ok) {
            QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
            QJsonArray arr = doc.object().value("models").toArray();
            for (int i = 0; i < arr.size(); ++i) {
                QString name = arr.at(i).toObject().value("name").toString();
                if (!name.isEmpty()) newModels << name;
            }
        }

        if (ok) {
            if (m_reconnectTimer) m_reconnectTimer->stop();
            m_isOnline = true;
            setOnlineStatus(true);

            if (newModels.isEmpty()) {
                m_allModels.clear();
                rebuildPagesForModels();
                m_activeModel.clear();
                m_modelNameLbl->setText("Нет доступных моделей");
                setOnlineStatus(true);
                reply->deleteLater();
                return;
            }
            bool needRebuild = (newModels != m_allModels) || m_pages.isEmpty();
            if (needRebuild) {
                m_allModels = newModels;
                rebuildPagesForModels();

                QString initial = m_chatModels.value(m_activeChatId);
                if (!m_allModels.contains(initial)) {
                    initial = m_allModels.first();
                    for (const QString& m : m_allModels) {
                        if (m.startsWith("qwen-free")) { initial = m; break; }
                    }
                }
                m_activeModel.clear();
                switchModel(initial);
            } else {
                if (!m_activeModel.isEmpty() && !m_loadedModels.contains(m_activeModel)) {
                    preloadModel(m_activeModel);
                }
            }
        } else {
            m_isOnline = false;
            setOnlineStatus(false);


            if (m_reconnectTimer && !m_reconnectTimer->isActive()) {
                m_reconnectTimer->start();
            }
        }

        reply->deleteLater(); });
}

void MainWindow::switchModel(const QString &newModel)
{
    qDebug() << "[switchModel] newModel=" << newModel
             << "exists=" << QFileInfo(newModel).exists()
             << "isFile=" << QFileInfo(newModel).isFile()
             << "readable=" << QFileInfo(newModel).isReadable()
             << "activeModelBefore=" << m_activeModel;
    if (newModel.isEmpty())
        return;
    if (m_nativeBackend && !QFileInfo(newModel).exists())
    {
        if (!m_missingModelPaths.contains(newModel))
        {
            m_missingModelPaths.insert(newModel);
            QMessageBox::warning(this, QStringLiteral("Модель недоступна"),
                                 QStringLiteral("Модель «%1» удалена с компьютера. Загрузить её невозможно. Добавьте GGUF-файл заново.")
                                     .arg(QFileInfo(newModel).fileName()));
        }
        checkModelInventory(false);
        return;
    }
    if (m_nativeBackend && (!QFileInfo(newModel).isFile() || !QFileInfo(newModel).isReadable()))
    {
        m_unavailableModelPaths.insert(newModel);
        QMessageBox::warning(this, QStringLiteral("Модель недоступна"),
                             QStringLiteral("Файл модели «%1» существует, но не может быть прочитан. Проверьте файл и права доступа.")
                                 .arg(QFileInfo(newModel).fileName()));
        checkModelInventory(false);
        return;
    }
    if (auto *curPage = dynamic_cast<ChatPage *>(m_stack->currentWidget()))
    {
        curPage->stopGeneration();
    }

    QString oldModel = m_activeModel;
    m_activeModel = newModel;
    updateModelLabel();

    // Подхватить профиль сэмплинга новой модели (или дефолт, если профиля нет)
    loadSamplerProfileForModel(newModel);

    if (!m_activeChatId.isEmpty() && m_pages.contains(m_activeChatId))
    {
        ChatPage *page = m_pages.value(m_activeChatId);
        page->stopGeneration();
        page->modelName = newModel;
        page->setConfig(m_numThread, m_numCtx, m_temperature, m_samplerSettings);
        page->setAssistantProfile(m_persona, m_customRules);
        m_chatModels[m_activeChatId] = newModel;
        ChatDatabase::instance().updateChatModel(m_activeChatId, newModel);
        saveChatIndex();
    }

    if (m_nativeBackend)
    {
        m_isOnline = true;
        if (m_nativeManager && !m_nativeManager->isBusy() && m_nativeManager->isModelLoaded() &&
            QFileInfo(m_nativeManager->loadedModelPath()).absoluteFilePath() == QFileInfo(newModel).absoluteFilePath() &&
            m_nativeManager->loadedGpuLayers() == m_gpuLayers)
        {
            m_loadedModels.clear();
            m_loadedModels.insert(newModel);
            setLoadingStatus(false);
            setOnlineStatus(true);
        }
        else
        {
            preloadModel(newModel);
        }
        return;
    }

    if (!m_isOnline)
    {
        setOnlineStatus(false);
        if (m_reconnectTimer && !m_reconnectTimer->isActive())
        {
            m_reconnectTimer->start();
        }
        return;
    }

    auto doPreload = [this, newModel]()
    {
        preloadModel(newModel);
    };

    if (m_autoUnload && !oldModel.isEmpty() && oldModel != newModel && m_loadedModels.contains(oldModel))
    {
        setLoadingStatus(true);
        unloadModel(oldModel, [this, oldModel, doPreload]()
                    {
            m_loadedModels.remove(oldModel);
            setLoadingStatus(false);
            doPreload(); });
    }
    else
    {
        doPreload();
    }
}

void MainWindow::preloadModel(const QString &model)
{
    if (model.isEmpty())
        return;
    const QFileInfo modelInfo(model);
    if (m_nativeBackend && !modelInfo.exists())
    {
        if (!m_missingModelPaths.contains(model))
        {
            m_missingModelPaths.insert(model);
            QMessageBox::warning(this, QStringLiteral("Модель удалена"),
                                 QStringLiteral("Модель «%1» удалена с компьютера и не может быть загружена. Добавьте GGUF-файл заново.")
                                     .arg(QFileInfo(model).fileName()));
        }
        if (m_modelNameLbl)
            m_modelNameLbl->setText(QStringLiteral("Модель удалена"));
        setOnlineStatus(false);
        return;
    }
    if (m_nativeBackend && (!modelInfo.isFile() || !modelInfo.isReadable()))
    {
        if (!m_unavailableModelPaths.contains(model))
        {
            m_unavailableModelPaths.insert(model);
            QMessageBox::warning(this, QStringLiteral("Модель недоступна"),
                                 QStringLiteral("Файл модели «%1» существует, но не может быть прочитан. Проверьте файл и права доступа.")
                                     .arg(modelInfo.fileName()));
        }
        if (m_modelNameLbl)
            m_modelNameLbl->setText(QStringLiteral("Модель недоступна"));
        setOnlineStatus(false);
        return;
    }

    if (m_nativeBackend)
    {
        if (!m_nativeManager)
            return;

        if (!m_nativeManager->isBusy() && m_nativeManager->isModelLoaded() &&
            QFileInfo(m_nativeManager->loadedModelPath()).absoluteFilePath() == QFileInfo(model).absoluteFilePath() &&
            m_nativeManager->loadedGpuLayers() == m_gpuLayers)
        {
            m_loadedModels.clear();
            m_loadedModels.insert(model);
            setLoadingStatus(false);
            setOnlineStatus(true);
            return;
        }

        if (m_nativeOperationThread && m_nativeOperationThread->isRunning())
        {
            m_pendingNativeModel = model;
            m_pendingNativeUnload = false;
            m_pendingNativeUnloadCallback = nullptr;
            return;
        }

        setLoadingStatus(true);
        const int threads = m_numThread;
        const int context = m_numCtx;
        const int gpuLayers = m_gpuLayers;
        QPointer<MainWindow> self(this);
        QPointer<NativeModelManager> manager(m_nativeManager);
        const quint64 operationId = ++m_nativeOperationSerial;
        QThread *operation = QThread::create([self, manager, model, threads, context, gpuLayers, operationId]()
                                             {
            QString error;
            const bool ok = manager && manager->loadModel(model, threads, context, gpuLayers, &error);
            if (self) {
                QMetaObject::invokeMethod(self.data(), [self, model, ok, error, operationId]() {
                    if (!self || self->m_nativeOperationSerial != operationId) return;
                    self->m_nativeOperationThread = nullptr;
                    self->setLoadingStatus(false);
                    if (ok) {
                        self->m_loadedModels.clear();
                        self->m_loadedModels.insert(model);
                        self->setOnlineStatus(true);
                    } else {
                        self->m_loadedModels.clear();
                        self->setOnlineStatus(false);
                        QMessageBox::warning(self, "Загрузка GGUF", error);
                    }

                    const bool unloadPending = self->m_pendingNativeUnload;
                    const QString pendingModel = self->m_pendingNativeModel;
                    const auto unloadCallback = self->m_pendingNativeUnloadCallback;
                    self->m_pendingNativeUnload = false;
                    self->m_pendingNativeUnloadCallback = nullptr;
                    self->m_pendingNativeModel.clear();
                    if (unloadPending) {
                        self->unloadModel(self->m_activeModel, unloadCallback);
                    } else if (!pendingModel.isEmpty() && pendingModel != model) {
                        self->preloadModel(pendingModel);
                    }
                }, Qt::QueuedConnection);
            } });
        m_nativeOperationThread = operation;
        connect(operation, &QThread::finished, operation, &QObject::deleteLater);
        operation->start();
        return;
    }

    if (!m_isOnline)
        return;
    if (m_loadedModels.contains(model))
    {
        if (m_activeModel == model)
            setOnlineStatus(true);
        return;
    }
    if (m_modelLoading)
        return;
    setLoadingStatus(true);

    QJsonObject opts;
    opts["num_thread"] = m_numThread;
    opts["num_ctx"] = m_numCtx;

    QJsonObject body;
    body["model"] = model;
    body["prompt"] = "";
    body["stream"] = false;
    body["keep_alive"] = "30m";
    body["options"] = opts;

    QNetworkRequest req(QUrl("http://localhost:11434/api/generate"));
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    QNetworkReply *r = m_nam->post(req, QJsonDocument(body).toJson(QJsonDocument::Compact));

    connect(r, &QNetworkReply::finished, this, [this, r, model]()
            {
        m_modelLoading = false;
        if (m_loadTimer) m_loadTimer->stop();
        if (r->error() == QNetworkReply::NoError) {
            m_loadedModels.insert(model);
            if (m_activeModel == model) setOnlineStatus(true);
        } else {
            m_isOnline = false;
            if (m_activeModel == model) setOnlineStatus(false);
            if (m_reconnectTimer && !m_reconnectTimer->isActive()) m_reconnectTimer->start();
        }
        r->deleteLater(); });
}

void MainWindow::unloadModel(const QString &model, std::function<void()> onDone)
{
    if (m_nativeBackend)
    {
        if (!m_nativeManager)
        {
            if (onDone)
                onDone();
            return;
        }
        if (m_nativeOperationThread && m_nativeOperationThread->isRunning())
        {
            m_pendingNativeUnload = true;
            m_pendingNativeUnloadCallback = std::move(onDone);
            m_pendingNativeModel.clear();
            return;
        }
        setLoadingStatus(true);
        QPointer<MainWindow> self(this);
        QPointer<NativeModelManager> manager(m_nativeManager);
        const quint64 operationId = ++m_nativeOperationSerial;
        QThread *operation = QThread::create([self, manager, onDone, operationId]()
                                             {
            QString error;
            const bool ok = manager && manager->unloadModel(&error);
            if (self) {
                QMetaObject::invokeMethod(self.data(), [self, onDone, ok, error, operationId]() {
                    if (!self || self->m_nativeOperationSerial != operationId) return;
                    self->m_nativeOperationThread = nullptr;
                    self->m_loadedModels.clear();
                    self->setLoadingStatus(false);

                    // FIX: очищаем активную модель и показываем состояние "выгружено",
                    // а не "online со старым именем".
                    self->m_activeModel.clear();
                    self->setOnlineStatus(false);
                    self->updateModelLabel();
                    if (self->m_modelNameLbl)
                        self->m_modelNameLbl->setText(QStringLiteral("Модель не загружена"));

                    if (!ok && !error.isEmpty())
                        QMessageBox::warning(self, QStringLiteral("Выгрузка модели"), error);

                    if (onDone) onDone();

                    // FIX: обработать pending, накопившийся пока шла эта выгрузка.
                    if (self->m_pendingNativeUnload) {
                        const auto nextCb = self->m_pendingNativeUnloadCallback;
                        self->m_pendingNativeUnload = false;
                        self->m_pendingNativeUnloadCallback = nullptr;
                        self->unloadModel(self->m_activeModel, nextCb);
                    }
                }, Qt::QueuedConnection);
            } });
        m_nativeOperationThread = operation;
        connect(operation, &QThread::finished, operation, &QObject::deleteLater);
        operation->start();
        return;
    }

    if (model.isEmpty() || !m_isOnline)
    {
        if (onDone)
            onDone();
        return;
    }
    QJsonObject body;
    body["model"] = model;
    body["keep_alive"] = 0;

    QNetworkRequest req(QUrl("http://localhost:11434/api/generate"));
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    QNetworkReply *r = m_nam->post(req, QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(r, &QNetworkReply::finished, this, [r, onDone]()
            {
        if (onDone) onDone();
        r->deleteLater(); });
}

void MainWindow::setLoadingStatus(bool loading)
{
    m_modelLoading = loading;
    if (loading)
    {
        if (m_loadTimer)
            m_loadTimer->start();
        if (m_statusDot)
            m_statusDot->setStyleSheet("background:#F59E0B; border-radius:4px;");
        if (m_statusLbl)
        {
            m_statusLbl->setText("Загрузка...");
            m_statusLbl->setStyleSheet("color:#F59E0B; font-size:12.5px;");
        }
    }
    else
    {
        if (m_loadTimer)
            m_loadTimer->stop();
    }
}

void MainWindow::setOnlineStatus(bool online)
{
    if (m_modelLoading)
        return;
    m_isOnline = online;
    if (m_nativeBackend)
    {
        if (m_statusDot)
            m_statusDot->setStyleSheet(online ? "background:#22C55E; border-radius:4px;" : "background:#EF4444; border-radius:4px;");
        if (m_statusLbl)
        {
            m_statusLbl->setText(online ? QStringLiteral("Работает") : QStringLiteral("Не запущен"));
            m_statusLbl->setStyleSheet(online ? "color:#22C55E; font-size:12.5px;" : "color:#EF4444; font-size:12.5px;");
        }
        return;
    }
    if (m_statusDot)
    {
        m_statusDot->setStyleSheet(
            online ? "background:#22C55E; border-radius:4px;" : "background:#EF4444; border-radius:4px;");
    }
    if (m_statusLbl)
    {
        m_statusLbl->setText(online ? QStringLiteral("Работает") : QStringLiteral("Не запущен"));
        m_statusLbl->setStyleSheet(
            online ? "color:#9CA3AF; font-size:12.5px;" : "color:#EF4444; font-size:12.5px;");
    }
}

void MainWindow::updateSystemStats()
{
    double cpuPct = 0.0;
#ifdef _WIN32
    FILETIME idleTime, kernelTime, userTime;
    if (GetSystemTimes(&idleTime, &kernelTime, &userTime))
    {
        auto toU64 = [](const FILETIME &ft) -> uint64_t
        {
            return (static_cast<uint64_t>(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
        };
        uint64_t idle = toU64(idleTime);
        uint64_t kernel = toU64(kernelTime);
        uint64_t user = toU64(userTime);

        if (m_prevCpuValid)
        {
            uint64_t idleDiff = idle - m_prevIdle;
            uint64_t kernelDiff = kernel - m_prevKernel;
            uint64_t userDiff = user - m_prevUser;
            uint64_t total = kernelDiff + userDiff;
            if (total > 0)
            {
                cpuPct = 100.0 * double(total - idleDiff) / double(total);
                cpuPct = qBound(0.0, cpuPct, 100.0);
            }
        }
        m_prevIdle = idle;
        m_prevKernel = kernel;
        m_prevUser = user;
        m_prevCpuValid = true;
    }
#endif
    if (m_cpuLbl)
    {
        m_cpuLbl->setText(QString("CPU: %1%").arg(int(std::round(cpuPct))));
    }

#ifdef Q_OS_WIN
    if (m_vramLbl)
    {
        QString vramText = QStringLiteral("GPU: недоступно");
        QString bestAdapterName = QStringLiteral("не определён");
        QString bestMemorySegment = QStringLiteral("недоступно");
        IDXGIFactory1 *factory = nullptr;
        if (SUCCEEDED(CreateDXGIFactory1(IID_IDXGIFactory1, reinterpret_cast<void **>(&factory))))
        {
            SIZE_T bestBudget = 0;
            SIZE_T bestUsage = 0;
            for (UINT index = 0;; ++index)
            {
                IDXGIAdapter1 *adapter = nullptr;
                const HRESULT enumResult = factory->EnumAdapters1(index, &adapter);
                if (enumResult == DXGI_ERROR_NOT_FOUND)
                    break;
                if (FAILED(enumResult) || !adapter)
                    break;
                DXGI_ADAPTER_DESC1 desc{};
                adapter->GetDesc1(&desc);
                if (!(desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE))
                {
                    IDXGIAdapter3 *adapter3 = nullptr;
                    if (SUCCEEDED(adapter->QueryInterface(IID_IDXGIAdapter3, reinterpret_cast<void **>(&adapter3))))
                    {
                        DXGI_QUERY_VIDEO_MEMORY_INFO info{};
                        bool localSegment = SUCCEEDED(adapter3->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &info)) && info.Budget > 0;
                        if (!localSegment)
                        {
                            info = DXGI_QUERY_VIDEO_MEMORY_INFO{};
                            const HRESULT sharedResult = adapter3->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_NON_LOCAL, &info);
                            if (FAILED(sharedResult))
                                info = DXGI_QUERY_VIDEO_MEMORY_INFO{};
                        }
                        if (info.Budget > bestBudget)
                        {
                            bestBudget = info.Budget;
                            bestUsage = info.CurrentUsage;
                            bestAdapterName = QString::fromWCharArray(desc.Description);
                            bestMemorySegment = localSegment ? QStringLiteral("local GPU memory") : QStringLiteral("shared GPU memory");
                        }
                        adapter3->Release();
                    }
                }
                adapter->Release();
            }
            factory->Release();
            if (bestBudget > 0)
            {
                const double used = static_cast<double>(bestUsage) / (1024.0 * 1024.0 * 1024.0);
                const double budget = static_cast<double>(bestBudget) / (1024.0 * 1024.0 * 1024.0);
                vramText = QStringLiteral("GPU: %1/%2 GB").arg(used, 0, 'f', 1).arg(budget, 0, 'f', 1);
            }
        }
        m_vramLbl->setText(vramText);
        m_vramLbl->setToolTip(QStringLiteral("GPU: %1\nСегмент: %2\nDXGI · системное использование всех приложений на адаптере, а не только SkvizyGPT.").arg(bestAdapterName.isEmpty() ? QStringLiteral("не определён") : bestAdapterName, bestMemorySegment));
    }
#else
    if (m_vramLbl)
        m_vramLbl->setText(QStringLiteral("GPU: недоступно"));
#endif

    if (m_nativeBackend)
    {
#ifdef Q_OS_WIN
        PROCESS_MEMORY_COUNTERS_EX counters{};
        counters.cb = static_cast<DWORD>(sizeof(counters));
        if (GetProcessMemoryInfo(GetCurrentProcess(),
                                 reinterpret_cast<PROCESS_MEMORY_COUNTERS *>(&counters),
                                 static_cast<DWORD>(sizeof(counters))))
        {
            const double ramGb = static_cast<double>(counters.WorkingSetSize) /
                                 (1024.0 * 1024.0 * 1024.0);
            if (m_ramLbl)
                m_ramLbl->setText(QString("RAM: %1 GB").arg(ramGb, 0, 'f', 1));
        }
        else if (m_ramLbl)
        {
            m_ramLbl->setText("RAM: недоступно");
        }
#else
        if (m_ramLbl)
            m_ramLbl->setText("RAM: недоступно");
#endif
        return;
    }

    if (!m_isOnline)
    {
        if (m_ramLbl)
            m_ramLbl->setText("RAM: 0.0 GB");
        return;
    }

    QNetworkRequest req(QUrl("http://localhost:11434/api/ps"));
    QNetworkReply *r = m_nam->get(req);
    connect(r, &QNetworkReply::finished, this, [this, r]()
            {
        double ramGb = 0.0;
        if (r->error() == QNetworkReply::NoError) {
            QJsonDocument doc = QJsonDocument::fromJson(r->readAll());
            QJsonArray models = doc.object().value("models").toArray();
            for (int i = 0; i < models.size(); ++i) {
                double sz = models.at(i).toObject().value("size").toDouble();
                if (sz > 0) ramGb += sz / (1024.0 * 1024.0 * 1024.0);
            }
        }
        if (m_ramLbl) {
            m_ramLbl->setText(QString("RAM: %1 GB").arg(ramGb, 0, 'f', 1));
        }
        r->deleteLater(); });
}

void MainWindow::showModelPopup()
{
    qDebug() << "[ModelPopup] click" << "nativeBackend=" << m_nativeBackend;
    if (m_nativeBackend)
        checkModelInventory(true);
    if (m_modelPopup)
    {
        m_modelPopup->hide();
        m_modelPopup->deleteLater();
        m_modelPopup = nullptr;
        return;
    }

    auto *popup = new RoundedPopupFrame(this, 14, QColor("#131521"), QColor("#2C3046"));
    popup->setUpdatesEnabled(false);
    m_modelPopup = popup;
    qDebug() << "[ModelPopup] created" << static_cast<const void *>(popup)
             << "parent=" << static_cast<const void *>(popup->parentWidget())
             << "flags=" << popup->windowFlags()
             << "models=" << m_allModels.size();

    auto *lay = new QVBoxLayout(popup);
    lay->setContentsMargins(10, 10, 10, 10);
    lay->setSpacing(6);

    auto *title = new QLabel(QStringLiteral("Выберите модель"));
    title->setStyleSheet(
        "color:#8E93A2; font-size:11px; font-weight:700; letter-spacing:0.6px; "
        "padding:2px 6px; background:transparent; border:none;");
    lay->addWidget(title);

    auto *listScroll = new QScrollArea();
    listScroll->setWidgetResizable(true);
    listScroll->setFrameShape(QFrame::NoFrame);
    listScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    listScroll->setStyleSheet(
        "QScrollArea { background:transparent; border:none; }"
        "QScrollArea > QWidget > QWidget { background:transparent; }");

    auto *listWidget = new QWidget();
    listWidget->setStyleSheet("background:transparent;");
    auto *listLay = new QVBoxLayout(listWidget);
    listLay->setContentsMargins(0, 0, 2, 0);
    listLay->setSpacing(4);

    if (m_allModels.isEmpty())
    {
        auto *emptyLbl = new QLabel(QStringLiteral("Нет добавленных GGUF-моделей"));
        emptyLbl->setAlignment(Qt::AlignCenter);
        emptyLbl->setStyleSheet("color:#767C92; font-size:12px; padding:18px 10px; border:none;");
        listLay->addWidget(emptyLbl);
    }
    else
    {
        QPointer<QFrame> popupGuard(popup);
        for (const QString &m : m_allModels)
        {
            const QString fullTitle = prettyModelTitle(m);
            const QFileInfo info(m);
            QString elidedTitle = fullTitle;
            {
                QFontMetrics fm(font());
                elidedTitle = fm.elidedText(fullTitle, Qt::ElideMiddle, 225);
            }
            const GgufInfo gguf = GgufMetadata::read(m);
            QStringList parts;
            if (info.exists())
                parts << ModelLibrary::formatSize(info.size());
            parts << QStringLiteral("GGUF");
            if (!gguf.paramSizeLabel().isEmpty())
                parts << gguf.paramSizeLabel();
            if (!gguf.quantizationName().isEmpty())
                parts << gguf.quantizationName();
            if (gguf.isCodeModel())
                parts << QStringLiteral("• код");
            if (gguf.isSmall())
                parts << QStringLiteral("• маленькая");
            const QString subtitle = parts.join(QStringLiteral(" · "));

            auto *item = new ModelPopupItem(
                elidedTitle, subtitle, m == m_activeModel,
                [this, m, popupGuard]()
                {
                    qDebug() << "[ModelPopup] select model:" << m;
                    switchModel(m);
                    if (popupGuard)
                    {
                        popupGuard->hide();
                        popupGuard->deleteLater();
                    }
                    m_modelPopup = nullptr;
                });
            item->setToolTip(gguf.recommendationNote().isEmpty()
                                 ? QDir::toNativeSeparators(m)
                                 : (QDir::toNativeSeparators(m) + QStringLiteral("\n\n") +
                                    gguf.recommendationNote()));
            listLay->addWidget(item);
        }
    }
    listLay->addStretch(1);
    listScroll->setWidget(listWidget);

    listWidget->setFixedWidth(352);
    listWidget->adjustSize();
    const int rowCount = qMax(1, qMin(m_allModels.size(), 7));
    listScroll->setFixedHeight(qMin(rowCount * 64, 420));
    listScroll->setFixedWidth(352);
    lay->addWidget(listScroll);

    auto *sep = new QFrame();
    sep->setFixedHeight(1);
    sep->setStyleSheet("background:#262A3C; border:none; margin:2px 4px;");
    lay->addWidget(sep);

    if (m_nativeBackend)
    {
        auto *addBtn = new QPushButton(QStringLiteral("＋  Добавить GGUF-модели..."));
        addBtn->setCursor(Qt::PointingHandCursor);
        addBtn->setStyleSheet(
            "QPushButton { text-align:left; background:transparent; color:#A78BFA; "
            "border:none; border-radius:8px; padding:9px 10px; font-size:12.5px; font-weight:600; }"
            "QPushButton:hover { background:#1D2032; color:#C9B8FF; }");
        connect(addBtn, &QPushButton::clicked, popup, [this, popup]()
                {
            if (popup) {
                popup->hide();
                popup->deleteLater();
            }
            m_modelPopup = nullptr;
            importNativeModels(); });
        lay->addWidget(addBtn);
    }

    auto *unloadBtn = new QPushButton(QStringLiteral("Выгрузить модель из памяти"));
    unloadBtn->setCursor(Qt::PointingHandCursor);
    unloadBtn->setStyleSheet(
        "QPushButton { text-align:left; background:transparent; color:#D8A657; "
        "border:none; border-radius:8px; padding:9px 10px; font-size:12.5px; font-weight:600; }"
        "QPushButton:hover { background:#2A2016; color:#F3C06B; }");
    connect(unloadBtn, &QPushButton::clicked, popup, [this, popup]()
            {
        if (popup) {
            popup->hide();
            popup->deleteLater();
        }
        m_modelPopup = nullptr;
        unloadModel(m_activeModel, [this]() {
            m_loadedModels.remove(m_activeModel);
        }); });
    lay->addWidget(unloadBtn);

    popup->ensurePolished();
    popup->layout()->activate();

    popup->setFixedSize(372, popup->sizeHint().height());
    popup->ensurePolished();
    popup->layout()->activate();

    QPoint pos = m_modelPill->mapToGlobal(QPoint(0, m_modelPill->height() + 8));
    if (QScreen *scr = QGuiApplication::screenAt(pos))
    {
        const QRect avail = scr->availableGeometry();
        if (pos.y() + popup->height() > avail.bottom())
            pos = m_modelPill->mapToGlobal(QPoint(0, -popup->height() - 8));
        if (pos.x() + popup->width() > avail.right())
            pos.setX(avail.right() - popup->width() - 8);
        if (pos.x() < avail.left())
            pos.setX(avail.left() + 8);
    }
    if (popup->parentWidget())
    {
        const QPoint localPos = popup->parentWidget()->mapFromGlobal(pos);
        popup->setGeometry(localPos.x(), localPos.y(), popup->width(), popup->height());
    }
    else
    {
        popup->setGeometry(pos.x(), pos.y(), popup->width(), popup->height());
    }
    popup->setUpdatesEnabled(true);
    popup->raise();
    popup->show();
    qDebug() << "[ModelPopup] shown" << static_cast<const void *>(popup)
             << "geometry=" << popup->geometry()
             << "visible=" << popup->isVisible();
}

void MainWindow::showQuickMenu(QWidget *anchor)
{
    QMenu menu(this);
    menu.setAttribute(Qt::WA_TranslucentBackground, true);
    menu.setStyleSheet(Theme::contextMenuStyle());

    if (m_nativeBackend)
    {
        menu.addAction("Добавить GGUF-модели...", this, [this]()
                       { importNativeModels(); });
        menu.addSeparator();
    }
    menu.addAction("Очистить текущий чат", this, [this]()
                   {
        if (auto* page = dynamic_cast<ChatPage*>(m_stack->currentWidget())) {
            page->clearChat();
        } });
    menu.addAction("Выгрузить модель из RAM", this, [this]()
                   { unloadModel(m_activeModel, [this]()
                                 { m_loadedModels.remove(m_activeModel); }); });
    menu.addSeparator();
    menu.addAction("Настройки генерации...", this, [this]()
                   { showSettingsDialog(); });
    menu.exec(anchor->mapToGlobal(QPoint(0, anchor->height() + 4)));
}

void MainWindow::showSettingsDialog()
{
    SettingsDialog dlg(this);
    dlg.setCurrentModel(m_activeModel);
    dlg.exec();

    reloadSettingsAfterDialog();
}

void MainWindow::showInternalToast(const QString &text, bool success)
{
    auto *toast = new QFrame(m_rootFrame ? m_rootFrame : centralWidget());
    toast->setAttribute(Qt::WA_StyledBackground, true);
    toast->setAttribute(Qt::WA_DeleteOnClose, false);
    toast->setFixedHeight(48);
    toast->setMinimumWidth(260);
    toast->setMaximumWidth(420);
    toast->setStyleSheet(QStringLiteral(
                             "QFrame{background:#171A27;border:1px solid %1;border-radius:12px;}"
                             "QLabel{background:transparent;border:none;color:%2;font-size:12.5px;}")
                             .arg(success ? Theme::GreenOnline : Theme::RedStop)
                             .arg(Theme::TextPrimary));

    auto *lay = new QHBoxLayout(toast);
    lay->setContentsMargins(12, 6, 12, 6);
    lay->setSpacing(8);
    auto *mark = new QLabel(success ? QStringLiteral("✓") : QStringLiteral("!"), toast);
    mark->setFixedSize(24, 24);
    mark->setAlignment(Qt::AlignCenter);
    mark->setStyleSheet(QStringLiteral(
                            "background:%1;color:white;border:none;border-radius:12px;font-weight:800;")
                            .arg(success ? Theme::GreenOnline : Theme::RedStop));
    auto *label = new QLabel(text, toast);
    label->setWordWrap(true);
    lay->addWidget(mark);
    lay->addWidget(label, 1);

    toast->adjustSize();
    toast->raise();
    toast->show();
    QWidget *host = m_rootFrame ? m_rootFrame : centralWidget();
    const int x = host->width() - toast->width() - 18;
    const int y = 72;
    toast->move(qMax(18, x), qMax(18, y));

    QTimer::singleShot(2600, toast, [toast]()
                       {
        if (!toast)
            return;
        toast->hide();
        toast->deleteLater(); });
}

void MainWindow::loadSamplerProfileForModel(const QString &model)
{
    if (model.isEmpty())
        return;
    const QString key = QFileInfo(model).fileName();
    const QString prefix = QStringLiteral("sampler/profile/%1/").arg(key);
    QSettings s(QStringLiteral("SkvizyGPT"), QStringLiteral("SkvizyGPT"));

    if (s.contains(prefix + QStringLiteral("temperature")))
    {
        m_temperature = s.value(prefix + QStringLiteral("temperature"), 0.7).toDouble();
        m_samplerSettings.temperature = static_cast<float>(m_temperature);
        m_samplerSettings.topK = s.value(prefix + QStringLiteral("topK"), 40).toInt();
        m_samplerSettings.topP = s.value(prefix + QStringLiteral("topP"), 0.90).toFloat();
        m_samplerSettings.minP = s.value(prefix + QStringLiteral("minP"), 0.05).toFloat();
        m_samplerSettings.repeatPenalty = s.value(prefix + QStringLiteral("repeatPenalty"), 1.10).toFloat();
        m_samplerSettings.repeatLastN = s.value(prefix + QStringLiteral("repeatLastN"), 64).toInt();
        m_samplerSettings.frequencyPenalty = s.value(prefix + QStringLiteral("frequencyPenalty"), 0.0).toFloat();
        m_samplerSettings.presencePenalty = s.value(prefix + QStringLiteral("presencePenalty"), 0.0).toFloat();
        m_samplerSettings.maxTokens = s.value(prefix + QStringLiteral("maxTokens"), 1024).toInt();
        m_samplerSettings.seed = s.value(prefix + QStringLiteral("seed"), 0xFFFFFFFFu).toUInt();
    }
    else
    {
        // Профиля нет — применить дефолт по размеру модели и записать
        const NativeSamplerSettings def = defaultSamplerForSize(modelSizeFromName(model));
        m_temperature = def.temperature;
        m_samplerSettings = def;
        saveSamplerProfileForModel(model);
    }
}

void MainWindow::saveSamplerProfileForModel(const QString &model)
{
    if (model.isEmpty())
        return;
    const QString key = QFileInfo(model).fileName();
    const QString prefix = QStringLiteral("sampler/profile/%1/").arg(key);
    QSettings s(QStringLiteral("SkvizyGPT"), QStringLiteral("SkvizyGPT"));
    s.setValue(prefix + QStringLiteral("temperature"), m_temperature);
    s.setValue(prefix + QStringLiteral("topK"), m_samplerSettings.topK);
    s.setValue(prefix + QStringLiteral("topP"), m_samplerSettings.topP);
    s.setValue(prefix + QStringLiteral("minP"), m_samplerSettings.minP);
    s.setValue(prefix + QStringLiteral("repeatPenalty"), m_samplerSettings.repeatPenalty);
    s.setValue(prefix + QStringLiteral("repeatLastN"), m_samplerSettings.repeatLastN);
    s.setValue(prefix + QStringLiteral("frequencyPenalty"), m_samplerSettings.frequencyPenalty);
    s.setValue(prefix + QStringLiteral("presencePenalty"), m_samplerSettings.presencePenalty);
    s.setValue(prefix + QStringLiteral("maxTokens"), m_samplerSettings.maxTokens);
    s.setValue(prefix + QStringLiteral("seed"), m_samplerSettings.seed);
    s.sync();
}

void MainWindow::reloadSettingsAfterDialog()
{
    QSettings s(QStringLiteral("SkvizyGPT"), QStringLiteral("SkvizyGPT"));

    m_numThread = qBound(1, s.value(QStringLiteral("generation/cpuThreads"), m_numThread).toInt(), 64);
    m_numCtx = qBound(512, s.value(QStringLiteral("generation/contextSize"), m_numCtx).toInt(), 131072);
    m_autoUnload = s.value(QStringLiteral("models/autoUnload"), m_autoUnload).toBool();
    m_gpuLayers = qBound(-1, s.value(QStringLiteral("native/gpuLayers"), m_gpuLayers).toInt(), 999);
    m_persona = s.value(QStringLiteral("assistant/persona"), m_persona).toString();
    m_customRules = s.value(QStringLiteral("assistant/customRules"), m_customRules).toString();

    if (!m_activeModel.isEmpty())
        loadSamplerProfileForModel(m_activeModel);
    else
        m_samplerSettings.temperature = static_cast<float>(m_temperature);

    const bool flashAttn = s.value(QStringLiteral("native/flashAttn"), false).toBool();
    if (m_nativeManager)
        m_nativeManager->setFlashAttention(flashAttn);

    for (ChatPage *page : m_pages)
    {
        if (!page)
            continue;
        page->setConfig(m_numThread, m_numCtx, m_temperature, m_samplerSettings);
        page->setAssistantProfile(m_persona, m_customRules);
    }

    const int fontSize = qBound(12, s.value(QStringLiteral("ui/fontSize"), 15).toInt(), 24);
    for (ChatPage *page : m_pages)
    {
        if (page)
            page->applyFontSize(fontSize);
    }

    if (m_nativeBackend && !m_activeModel.isEmpty() && m_nativeManager &&
        m_nativeManager->isModelLoaded() &&
        m_nativeManager->loadedGpuLayers() != m_gpuLayers)
    {
        preloadModel(m_activeModel);
    }
}
