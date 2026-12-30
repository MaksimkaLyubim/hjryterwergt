#include "chat/ChatPage.h"
#include "chat/composer/AttachmentChip.h"
#include "chat/composer/AttachPopupItem.h"
#include "widgets/RoundedPopupFrame.h"
#include "app/Theme.h"
#include "util/IconFactory.h"
#include "util/ImageEditor.h"
#include "engine/NativeInferenceWorker.h"
#include "engine/NativeModelManager.h"
#include "storage/ChatDatabase.h"
#include "agent/AgentWorkspace.h"

#include <QHBoxLayout>
#include <QScrollBar>
#include <QFont>
#include <QTextBrowser>
#include <QTextDocument>
#include <QTimer>
#include <QDateTime>
#include <QStringList>
#include <QLocale>
#include <QTimeZone>
#include <QRegularExpression>
#include <QSysInfo>
#include <QStandardPaths>
#include <QUuid>
#include <QDir>
#include <QJsonDocument>
#include <QNetworkRequest>
#include <QFileDialog>
#include <QFile>
#include <QFileInfo>
#include <QBuffer>
#include <QApplication>
#include <QClipboard>
#include <QMimeData>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QImageReader>
#include <QUrl>
#include <QMouseEvent>
#include <QEvent>
#include <QMenu>
#include <QAction>
#include <QPushButton>
#include <QWheelEvent>
#include <QSettings>
#include <QMessageBox>
#include <QMetaObject>
#include <QThread>
#include <QLabel>  // ← ДОБАВИТЬ (используется в конструкторе и showModePopup)
#include <QScreen> // ← ДОБАВИТЬ (QGuiApplication::screenAt)
#include <QGuiApplication>
#include <QResizeEvent>
#include <QRegularExpression>
#include <QPainter>
#include <QPainterPath>

static QByteArray encodeImagePng(const QImage &img)
{
    QByteArray bytes;
    QBuffer buf(&bytes);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "PNG");
    return bytes;
}

static QString languageFromExt(const QString &fileName)
{
    QString ext = QFileInfo(fileName).suffix().toLower();
    if (ext == "cpp" || ext == "cc" || ext == "cxx" || ext == "h" || ext == "hpp")
        return "cpp";
    if (ext == "py")
        return "python";
    if (ext == "js" || ext == "ts")
        return "javascript";
    if (ext == "json")
        return "json";
    if (ext == "ino")
        return "cpp";
    if (ext == "cmake")
        return "cmake";
    return "text";
}

namespace {
double modelSizeB(const QString &modelPathOrName)
{
    static const QRegularExpression reB(QStringLiteral("(\\d+(?:[.,]\\d+)?)\\s*[bB](?![a-zA-Z0-9])"));
    static const QRegularExpression reM(QStringLiteral("(\\d+(?:[.,]\\d+)?)\\s*[mM](?![a-zA-Z0-9])"));
    QString s = modelPathOrName;

    auto mB = reB.match(s);
    if (mB.hasMatch()) {
        QString num = mB.captured(1);
        num.replace(',', '.');
        return num.toDouble();
    }
    auto mM = reM.match(s);
    if (mM.hasMatch()) {
        QString num = mM.captured(1);
        num.replace(',', '.');
        return num.toDouble() / 1000.0;
    }
    return 0.0;
}
} // namespace

// ================== РџСЂРѕРєСЂСѓС‡РёРІР°РµРјР°СЏ РѕР±Р»Р°СЃС‚СЊ Р±РµР· СЃРєСЂРѕР»Р»Р±Р°СЂР° ==================
class CleanScrollArea : public QScrollArea
{
public:
    explicit CleanScrollArea(QWidget *parent = nullptr) : QScrollArea(parent)
    {
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    }

protected:
    void wheelEvent(QWheelEvent *e) override
    {
        int delta = e->angleDelta().y();
        if (delta != 0 && verticalScrollBar())
        {
            verticalScrollBar()->setValue(verticalScrollBar()->value() - delta / 2);
            e->accept();
        }
        else
        {
            QScrollArea::wheelEvent(e);
        }
    }
};

// ================== РџСѓРЅРєС‚ РјРµРЅСЋ РІР»РѕР¶РµРЅРёСЏ ==================
ChatPage::ChatPage(const QString &model, QNetworkAccessManager *netMgr, QWidget *parent,
                   bool nativeBackend, NativeModelManager *nativeManager,
                   const QString &chatId, const QString &chatTitle)
    : QWidget(parent), modelName(model), nam(netMgr), m_nativeBackend(nativeBackend), m_nativeManager(nativeManager),
      m_chatId(chatId.isEmpty() ? QUuid::createUuid().toString(QUuid::WithoutBraces) : chatId),
      m_chatTitle(chatTitle.trimmed().isEmpty() ? QStringLiteral("Новый чат") : chatTitle.trimmed())
{

    setAcceptDrops(true);
    setStyleSheet("ChatPage { background:transparent; border:none; }");
    QSettings appSettings(QStringLiteral("SkvizyGPT"), QStringLiteral("SkvizyGPT"));
    m_agentWorkspace = appSettings.value(QStringLiteral("agent/workspace")).toString();
    if (m_agentWorkspace.trimmed().isEmpty())
    {
        m_agentWorkspace = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + QStringLiteral("/SkvizyGPT Workspace");
    }
    QDir().mkpath(m_agentWorkspace);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    m_scroll = new CleanScrollArea();
    m_scroll->setWidgetResizable(true);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scroll->setStyleSheet("QScrollArea { border:none; background:transparent; }");
    m_container = new QWidget();
    m_container->setStyleSheet("background:transparent;");
    m_container->setMinimumWidth(0);
    m_container->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto *containerLayout = new QHBoxLayout(m_container);
    containerLayout->setContentsMargins(0, 0, 0, 0);
    containerLayout->setSpacing(0);
    containerLayout->addStretch(1);

    m_conversation = new QWidget(m_container);
    m_conversation->setObjectName(QStringLiteral("conversationColumn"));
    m_conversation->setMinimumWidth(0);
    m_conversation->setMaximumWidth(960);
    m_conversation->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_conversation->setStyleSheet("QWidget#conversationColumn { background:transparent; }");
    m_chatLay = new QVBoxLayout(m_conversation);
    m_chatLay->setContentsMargins(20, 16, 20, 16);
    m_chatLay->setSpacing(10);
    m_chatLay->setAlignment(Qt::AlignTop);
    containerLayout->addWidget(m_conversation, 100);
    containerLayout->addStretch(1);
    m_scroll->setWidget(m_container);
    root->addWidget(m_scroll, 1);

    // Keep the view at the bottom only while the user is pinned there.
    m_scrollBar = m_scroll->verticalScrollBar();
    connect(m_scrollBar, &QScrollBar::rangeChanged, this, [this](int, int max)
            {
        if (m_pinnedToBottom) {
            m_programmaticScroll = true;
            m_scrollBar->setValue(max);
            m_programmaticScroll = false;
        } });
    connect(m_scrollBar, &QScrollBar::valueChanged, this, [this](int value)
            {
        if (m_programmaticScroll) return;
        m_pinnedToBottom = (m_scrollBar->maximum() - value) <= 32; });

    auto *wrapper = new QWidget();
    wrapper->setObjectName(QStringLiteral("composerCenter"));
    wrapper->setStyleSheet("background:transparent;");
    wrapper->setMinimumWidth(0);
    wrapper->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
    auto *wLay = new QHBoxLayout(wrapper);
    wLay->setContentsMargins(0, 0, 0, 0);
    wLay->setSpacing(0);
    wLay->addStretch(1);

    auto *composerColumn = new QWidget(wrapper);
    composerColumn->setMinimumWidth(0);
    composerColumn->setMaximumWidth(960);
    composerColumn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
    auto *composerColumnLayout = new QHBoxLayout(composerColumn);
    composerColumnLayout->setContentsMargins(20, 6, 20, 16);
    composerColumnLayout->setSpacing(0);

    m_composerFrame = new QFrame(composerColumn);
    m_composerFrame->setMinimumWidth(0);
    m_composerFrame->setObjectName("composerFrame");
    m_composerFrame->setStyleSheet(QStringLiteral(
        "QFrame#composerFrame { background:%1; border:1px solid %2; border-radius:25px; }")
        .arg(Theme::BgInput, Theme::BorderSubtle));

    auto *compOuter = new QVBoxLayout(m_composerFrame);
    compOuter->setContentsMargins(16, 10, 12, 8);
    compOuter->setSpacing(4);

    m_attachStrip = new QWidget();
    m_attachStrip->setStyleSheet("background:transparent;");
    m_attachStripLay = new QHBoxLayout(m_attachStrip);
    m_attachStripLay->setContentsMargins(4, 2, 4, 2);
    m_attachStripLay->setSpacing(8);
    m_attachStrip->setVisible(false);
    compOuter->addWidget(m_attachStrip);

    // РЎРєСЂС‹С‚С‹Р№ QComboBox С…СЂР°РЅРёС‚ СЃРѕСЃС‚РѕСЏРЅРёРµ СЂРµР¶РёРјР° (normal/plan/agent)
    m_modeCombo = new QComboBox(this);
    m_modeCombo->addItem(QStringLiteral("Чат"), QStringLiteral("normal"));
    m_modeCombo->addItem(QStringLiteral("План"), QStringLiteral("plan"));
    m_modeCombo->addItem(QStringLiteral("Agent"), QStringLiteral("agent"));
    const QString storedMode = appSettings.value(QStringLiteral("agent/mode"), QStringLiteral("normal")).toString();
    const int modeIndex = m_modeCombo->findData(storedMode);
    if (modeIndex >= 0)
        m_modeCombo->setCurrentIndex(modeIndex);
    m_modeCombo->hide();

    m_workspaceBtn = new QPushButton();
    m_workspaceBtn->setCursor(Qt::PointingHandCursor);
    const QString workspaceName = QFileInfo(m_agentWorkspace).fileName();
    m_workspaceBtn->setText(workspaceName.isEmpty() ? QStringLiteral("Папка проекта") : workspaceName);
    m_workspaceBtn->setToolTip(m_agentWorkspace);
    m_workspaceBtn->setStyleSheet(
        "QPushButton { background:rgba(124,77,255,0.12); color:#CBB8FF; border:none; "
        "border-radius:8px; padding:4px 9px; font-size:11.5px; font-weight:600; }"
        "QPushButton:hover { background:rgba(124,77,255,0.22); color:#FFFFFF; }");

    m_attachBtn = new QPushButton();
    m_attachBtn->setFixedSize(34, 34);
    m_attachBtn->setCursor(Qt::PointingHandCursor);
    m_attachBtn->setIcon(QIcon(IconFactory::clipIcon(17, QColor("#bcbcbc"))));
    m_attachBtn->setIconSize(QSize(17, 17));
    m_attachBtn->setToolTip("Прикрепить файл или фото (Ctrl+V)");
    m_attachBtn->setStyleSheet(
        "QPushButton { background:transparent; border:none; border-radius:10px; padding:0; }"
        "QPushButton:hover { background:rgba(255, 255, 255, 13); }");

    m_sendBtn = new QPushButton();
    m_sendBtn->setCursor(Qt::PointingHandCursor);
    updateSendButtonState(false);

    auto *inputRow = new QHBoxLayout();
    inputRow->setContentsMargins(2, 0, 2, 0);
    inputRow->setSpacing(6);
    m_input = new Composer();
    inputRow->addWidget(m_input, 1);
    compOuter->addLayout(inputRow);

    auto *bottomRow = new QHBoxLayout();
    bottomRow->setContentsMargins(0, 0, 0, 0);
    bottomRow->setSpacing(10);
    bottomRow->addWidget(m_attachBtn, 0, Qt::AlignVCenter);

    m_genModeBtn = new QPushButton(QStringLiteral("Обычный"));
    m_genModeBtn->setCursor(Qt::PointingHandCursor);
    m_genModeBtn->setFixedHeight(32);
    m_genModeBtn->setIcon(QIcon(IconFactory::bolt(14, QColor("#c4b5fd"))));
    m_genModeBtn->setIconSize(QSize(14, 14));
    m_genModeBtn->setToolTip(QStringLiteral("Режим ответа: Обычный / Быстрый"));
    m_genModeBtn->setStyleSheet(
        "QPushButton { background: rgba(124,77,255,0.14); color:#e0e4f0; "
        "  border:1px solid #3a3f52; border-radius:10px; padding:0 10px; "
        "  font-size:12px; font-weight:500; text-align:left; }"
        "QPushButton:hover { background: rgba(124,77,255,0.22); "
        "  border-color:#555b75; color:#ffffff; }");
    connect(m_genModeBtn, &QPushButton::clicked, this, [this]() { showAnswerModePopup(); });

    m_agentModeBtn = new QPushButton(QStringLiteral("Режим: Чат"));
    m_agentModeBtn->setCursor(Qt::PointingHandCursor);
    m_agentModeBtn->setFixedHeight(32);
    m_agentModeBtn->setIcon(QIcon(IconFactory::robot(14, QColor("#aeb4c5"))));
    m_agentModeBtn->setIconSize(QSize(14, 14));
    m_agentModeBtn->setToolTip(QStringLiteral("Режим работы: Чат / План / Agent"));
    m_agentModeBtn->setStyleSheet(
        "QPushButton { background: transparent; color:#c0c4d4; "
        "  border:1px solid #2a2e3e; border-radius:10px; padding:0 10px; font-size:12px; }"
        "QPushButton:hover { background:#1b1e2c; color:#ffffff; border-color:#3a3f52; }");
    connect(m_agentModeBtn, &QPushButton::clicked, this, [this]() { showAgentModePopup(); });

    bottomRow->setSpacing(8);
    bottomRow->addWidget(m_attachBtn, 0, Qt::AlignVCenter);
    bottomRow->addWidget(m_genModeBtn, 0, Qt::AlignVCenter);
    bottomRow->addWidget(m_agentModeBtn, 0, Qt::AlignVCenter);
    bottomRow->addWidget(m_workspaceBtn, 0, Qt::AlignVCenter);

    bottomRow->addStretch(1);
    bottomRow->addWidget(m_sendBtn, 0, Qt::AlignVCenter);
    compOuter->addLayout(bottomRow);

    connect(m_modeCombo, &QComboBox::currentIndexChanged, this, [this](int index)
            {
        const QString mode = m_modeCombo->itemData(index).toString();
        QSettings settings(QStringLiteral("SkvizyGPT"), QStringLiteral("SkvizyGPT"));
        settings.setValue(QStringLiteral("agent/mode"), mode);
        if (m_agentModeBtn)
        {
            if (mode == QStringLiteral("plan"))       m_agentModeBtn->setText(QStringLiteral("План"));
            else if (mode == QStringLiteral("agent")) m_agentModeBtn->setText(QStringLiteral("Agent"));
            else                                      m_agentModeBtn->setText(QStringLiteral("Режим: Чат"));
        }
        if (m_workspaceBtn)
            m_workspaceBtn->setVisible(mode == QStringLiteral("agent")); });
    connect(m_workspaceBtn, &QPushButton::clicked, this, [this]()
            { chooseAgentWorkspace(); });
    m_workspaceBtn->setVisible(m_modeCombo->currentData().toString() == QStringLiteral("agent"));

    composerColumnLayout->addWidget(m_composerFrame);
    wLay->addWidget(composerColumn, 100);
    wLay->addStretch(1);
    root->addWidget(wrapper);

    m_input->onSend = [this]()
    { sendMessage(); };

    m_input->onTextChanged = [this]()
    {
        updateSendButtonState(isGenerating());
    };

    m_input->onImagePasted = [this](const QImage &img)
    {
        addImageAttachment(img, "clipboard.png");
    };

    m_input->onFilesPasted = [this](const QStringList &files)
    {
        for (const QString &f : files)
            addAttachmentFromPath(f);
    };

    connect(m_attachBtn, &QPushButton::clicked, this, [this]()
            { showAttachMenu(); });

    connect(m_sendBtn, &QPushButton::clicked, this, [this]()
            {
        if (isGenerating()) stopGeneration();
        else sendMessage(); });

    loadPersistentHistory();
}

ChatPage::~ChatPage()
{
    if (m_reply)
        m_reply->abort();
    if (m_agentThread && m_agentThread->isRunning())
        m_agentThread->wait();
    if (m_nativeWorker)
    {
        m_nativeWorker->requestStop();
        m_nativeWorker->wait();
        delete m_nativeWorker;
        m_nativeWorker = nullptr;
    }
}

void ChatPage::setConfig(int threads, int ctx, double temperature,
                         const NativeSamplerSettings &samplerSettings)
{
    m_numThread = qBound(1, threads, 64);
    m_numCtx = qBound(512, ctx, 131072);
    m_temperature = qBound(0.0, temperature, 2.0);
    m_samplerSettings = samplerSettings;
    m_samplerSettings.temperature = static_cast<float>(m_temperature);
}

void ChatPage::setAssistantProfile(const QString &persona, const QString &customRules)
{
    m_persona = persona.trimmed();
    m_customRules = customRules.trimmed();
}

void ChatPage::applyFontSize(int px)
{
    px = qBound(12, px, 24);

    // Composer: меняем шрифт в поле ввода
    if (m_input) {
        QFont f = m_input->font();
        f.setPixelSize(px);
        f.setWeight(QFont::Normal);
        m_input->setFont(f);
        m_input->document()->setDefaultFont(f);
        m_input->updateHeight();
    }

    // Assistant messages (objectName = "assistantText")
    for (QTextBrowser *tb : findChildren<QTextBrowser *>(QStringLiteral("assistantText"))) {
        tb->setStyleSheet(QStringLiteral(
            "color:%1; font-size:%2px; background:transparent; border:none;")
            .arg(Theme::TextPrimary).arg(px));
    }

    // User messages (WrappingTextBrowser наследует QTextBrowser, но без Q_OBJECT —
    // ищем как QTextBrowser и отсеиваем assistant по objectName)
    for (QTextBrowser *tb : findChildren<QTextBrowser *>()) {
        if (tb->objectName() == QStringLiteral("assistantText")) continue;
        tb->setStyleSheet(QStringLiteral(
            "color:#FFFFFF; font-size:%1px; background:transparent; border:none;")
            .arg(px));
    }
}

void ChatPage::setChatTitle(const QString &title)
{
    const QString cleaned = title.trimmed().left(80);
    if (cleaned.isEmpty() || cleaned == m_chatTitle)
        return;
    m_chatTitle = cleaned;
    if (onTitleChanged)
        onTitleChanged(m_chatTitle);
}

void ChatPage::updateSendButtonState(bool generating)
{
    if (!m_sendBtn)
        return;

    const int size = 36;
    m_sendBtn->setFixedSize(size, size);
    m_sendBtn->setIconSize(QSize(18, 18));

    if (generating)
    {
        m_sendBtn->setIcon(QIcon(IconFactory::stopSquare(16, Qt::white)));
        m_sendBtn->setEnabled(true);
        m_sendBtn->setStyleSheet(
            "QPushButton { background:#EF4444; border:none; border-radius:18px; padding:0; margin:0; }"
            "QPushButton:hover { background:#F87171; }"
            "QPushButton:pressed { background:#DC2626; }");
        m_sendBtn->setToolTip(QStringLiteral("Остановить генерацию"));
    }
    else
    {
        const bool canSend = (m_input && !m_input->toPlainText().trimmed().isEmpty()) || !m_pendingAttachments.isEmpty();
        m_sendBtn->setEnabled(canSend);
        m_sendBtn->setIcon(QIcon(IconFactory::arrowUp(18, QColor("#222222"))));
        m_sendBtn->setStyleSheet(
            "QPushButton { background:#f2f2f2; color:#222222; border:none; "
            "border-radius:18px; padding:0; margin:0; }"
            "QPushButton:hover { background:#ffffff; }"
            "QPushButton:pressed { background:#e0e0e0; }"
            "QPushButton:disabled { background: rgba(242,242,242,0.35); }");
        m_sendBtn->setToolTip(QStringLiteral("Отправить (Enter)"));
    }
}

namespace {
class ModePopupFrame final : public QFrame
{
public:
    explicit ModePopupFrame(QWidget *parent)
        : QFrame(parent, Qt::Popup | Qt::FramelessWindowHint)
    {
        setAttribute(Qt::WA_TranslucentBackground, true);
        setAttribute(Qt::WA_DeleteOnClose, true);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

        QPainterPath path;
        path.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 14, 14);
        p.fillPath(path, QColor("#1D1D29"));

        p.setPen(QPen(QColor("#3A3F52"), 1.0));
        p.setBrush(Qt::NoBrush);
        p.drawPath(path);
    }
};
} // namespace

void ChatPage::showAnswerModePopup()
{
    if (m_answerPopup && m_answerPopup->isVisible()) { m_answerPopup->close(); return; }
    auto *popup = new ModePopupFrame(this);
    m_answerPopup = popup;
    auto *lay = new QVBoxLayout(popup);
    lay->setContentsMargins(6, 6, 6, 6);
    lay->setSpacing(2);
    auto *sec = new QLabel(QStringLiteral("ОТВЕТ"), popup);
    sec->setStyleSheet("color:#6E7388; font-size:10px; font-weight:800; letter-spacing:0.8px; padding:6px 10px 4px 10px; background:transparent; border:none;");
    lay->addWidget(sec);
    auto addItem = [&](const QString &mark, const QString &title, const QString &sub, bool active, std::function<void()> onClick) {
        auto *item = new QPushButton(popup);
        item->setCursor(Qt::PointingHandCursor);
        item->setFlat(true);
        item->setFocusPolicy(Qt::NoFocus);
        item->setFixedHeight(46);
        item->setMinimumWidth(240);
        item->setStyleSheet(QString("QPushButton { text-align:left; padding:0 10px; background:%1; color:#ddd; border:none; border-radius:9px; outline:none; } QPushButton:hover { background:rgba(255, 255, 255, 18); }").arg(active ? QStringLiteral("#2D2447") : QStringLiteral("transparent")));
        auto *itemLay = new QHBoxLayout(item);
        itemLay->setContentsMargins(10, 6, 10, 6);
        itemLay->setSpacing(9);
        auto *markLbl = new QLabel(mark, item);
        markLbl->setStyleSheet("color:#C4B5FD; font-size:14px; background:transparent; border:none;");
        markLbl->setFixedWidth(16);
        markLbl->setAlignment(Qt::AlignCenter);
        markLbl->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        itemLay->addWidget(markLbl, 0, Qt::AlignVCenter);
        auto *col = new QVBoxLayout();
        col->setContentsMargins(0, 0, 0, 0);
        col->setSpacing(1);
        auto *t = new QLabel(title, item);
        t->setStyleSheet("color:#eaeaf2; font-size:13px; background:transparent; border:none;");
        t->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        col->addWidget(t);
        auto *s = new QLabel(sub, item);
        s->setStyleSheet("color:#8a8ea2; font-size:10.5px; background:transparent; border:none;");
        s->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        col->addWidget(s);
        itemLay->addLayout(col, 1);
        connect(item, &QPushButton::clicked, popup, [popup, onClick]() { popup->close(); if (onClick) onClick(); });
        lay->addWidget(item);
    };
    addItem(QStringLiteral("◉"), QStringLiteral("Обычный"), QStringLiteral("Стандартный режим ответа"), m_genMode == GenMode::Normal, [this]() { m_genMode = GenMode::Normal; if (m_genModeBtn) m_genModeBtn->setText(QStringLiteral("Обычный")); });
    addItem(QStringLiteral("ϟ"), QStringLiteral("Быстрый"), QStringLiteral("Короткий ответ с минимальной задержкой"), m_genMode == GenMode::Fast, [this]() { m_genMode = GenMode::Fast; if (m_genModeBtn) m_genModeBtn->setText(QStringLiteral("Быстрый")); });
    popup->adjustSize();
    popup->setFixedWidth(260);
    QPoint gp = m_genModeBtn->mapToGlobal(QPoint(0, 0));
    int x = gp.x();
    int y = gp.y() - popup->height() - 6;
    if (y < 0) y = gp.y() + m_genModeBtn->height() + 6;
    if (QScreen *scr = QGuiApplication::screenAt(gp)) { const QRect av = scr->availableGeometry(); x = qBound(av.left() + 8, x, av.right() - popup->width() - 8); y = qBound(av.top() + 8, y, av.bottom() - popup->height() - 8); }
    popup->move(x, y);
    popup->show();
}

void ChatPage::showAgentModePopup()
{
    if (m_agentPopup && m_agentPopup->isVisible()) { m_agentPopup->close(); return; }
    auto *popup = new ModePopupFrame(this);
    m_agentPopup = popup;
    auto *lay = new QVBoxLayout(popup);
    lay->setContentsMargins(6, 6, 6, 6);
    lay->setSpacing(2);
    auto *sec = new QLabel(QStringLiteral("РЕЖИМ"), popup);
    sec->setStyleSheet("color:#6E7388; font-size:10px; font-weight:800; letter-spacing:0.8px; padding:6px 10px 4px 10px; background:transparent; border:none;");
    lay->addWidget(sec);
    auto addItem = [&](const QString &mark, const QString &title, const QString &sub, const QString &data, std::function<void()> onClick) {
        const QString cur = m_modeCombo ? m_modeCombo->currentData().toString() : QStringLiteral("normal");
        const bool active = cur == data;
        auto *item = new QPushButton(popup);
        item->setCursor(Qt::PointingHandCursor);
        item->setFlat(true);
        item->setFocusPolicy(Qt::NoFocus);
        item->setFixedHeight(46);
        item->setMinimumWidth(240);
        item->setStyleSheet(QString("QPushButton { text-align:left; padding:0 10px; background:%1; color:#ddd; border:none; border-radius:9px; outline:none; } QPushButton:hover { background:rgba(255, 255, 255, 18); }").arg(active ? QStringLiteral("#2D2447") : QStringLiteral("transparent")));
        auto *itemLay = new QHBoxLayout(item);
        itemLay->setContentsMargins(10, 6, 10, 6);
        itemLay->setSpacing(9);
        auto *markLbl = new QLabel(mark, item);
        markLbl->setStyleSheet("color:#C4B5FD; font-size:14px; background:transparent; border:none;");
        markLbl->setFixedWidth(16);
        markLbl->setAlignment(Qt::AlignCenter);
        markLbl->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        itemLay->addWidget(markLbl, 0, Qt::AlignVCenter);
        auto *col = new QVBoxLayout();
        col->setContentsMargins(0, 0, 0, 0);
        col->setSpacing(1);
        auto *t = new QLabel(title, item);
        t->setStyleSheet("color:#eaeaf2; font-size:13px; background:transparent; border:none;");
        t->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        col->addWidget(t);
        auto *s = new QLabel(sub, item);
        s->setStyleSheet("color:#8a8ea2; font-size:10.5px; background:transparent; border:none;");
        s->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        col->addWidget(s);
        itemLay->addLayout(col, 1);
        connect(item, &QPushButton::clicked, popup, [popup, onClick]() { popup->close(); if (onClick) onClick(); });
        lay->addWidget(item);
    };
    addItem(QStringLiteral("💬"), QStringLiteral("Чат"), QStringLiteral("Обычный диалог"), QStringLiteral("normal"), [this]() { const int idx = m_modeCombo->findData(QStringLiteral("normal")); if (idx >= 0) m_modeCombo->setCurrentIndex(idx); });
    addItem(QStringLiteral("▤"), QStringLiteral("План"), QStringLiteral("Составление плана перед действием"), QStringLiteral("plan"), [this]() { const int idx = m_modeCombo->findData(QStringLiteral("plan")); if (idx >= 0) m_modeCombo->setCurrentIndex(idx); });
    addItem(QStringLiteral("⚡"), QStringLiteral("Agent"), QStringLiteral("Реальные инструменты и команды"), QStringLiteral("agent"), [this]() { const int idx = m_modeCombo->findData(QStringLiteral("agent")); if (idx >= 0) m_modeCombo->setCurrentIndex(idx); });
    popup->adjustSize();
    popup->setFixedWidth(260);
    QPoint gp = m_agentModeBtn->mapToGlobal(QPoint(0, 0));
    int x = gp.x();
    int y = gp.y() - popup->height() - 6;
    if (y < 0) y = gp.y() + m_agentModeBtn->height() + 6;
    if (QScreen *scr = QGuiApplication::screenAt(gp)) { const QRect av = scr->availableGeometry(); x = qBound(av.left() + 8, x, av.right() - popup->width() - 8); y = qBound(av.top() + 8, y, av.bottom() - popup->height() - 8); }
    popup->move(x, y);
    popup->show();
}


void ChatPage::showAttachMenu()
{
    if (m_attachPopup)
    {
        m_attachPopup->close();
        m_attachPopup = nullptr;
        return;
    }

    m_attachPopup = new QFrame(this, Qt::Popup | Qt::FramelessWindowHint);
    m_attachPopup->setAttribute(Qt::WA_DeleteOnClose);
    m_attachPopup->setAttribute(Qt::WA_TranslucentBackground, true);
    m_attachPopup->setAttribute(Qt::WA_StyledBackground, true);
    m_attachPopup->setStyleSheet(
        "QFrame { background:#141620; border:1px solid #2B3042; border-radius:12px; }");

    auto *lay = new QVBoxLayout(m_attachPopup);
    lay->setContentsMargins(8, 8, 8, 8);
    lay->setSpacing(4);

    auto makeItem = [&](const QPixmap &icon, const QString &title, const QString &subtitle,
                        const std::function<void()> &onClick)
    {
        auto *item = new AttachPopupItem(icon, title, subtitle, [this, onClick]()
                                         {
            QPointer<QFrame> popup = m_attachPopup;
            m_attachPopup = nullptr;
            if (popup) popup->close();
            if (onClick) onClick(); });
        lay->addWidget(item);
    };

    makeItem(
        IconFactory::fileIcon(20, QColor("#A78BFA")),
        "Файл",
        "Любой файл с диска",
        [this]()
        {
            QString path = QFileDialog::getOpenFileName(
                this, "Выберите файл", QString(),
                "Все файлы (*.*)");
            if (!path.isEmpty())
                addAttachmentFromPath(path);
        });

    makeItem(
        IconFactory::fileIcon(20, QColor("#34D399")),
        "Документ (код / текст)",
        ".cpp, .h, .py, .txt, .json, .md, .ino...",
        [this]()
        {
            QString path = QFileDialog::getOpenFileName(
                this, "Выберите документ или код", QString(),
                "Код и тексты (*.cpp *.cc *.cxx *.h *.hpp *.c *.py *.js *.ts *.json *.md *.txt *.ino *.cmake *.ini *.yaml *.yml *.sh *.bat);;Все файлы (*.*)");
            if (!path.isEmpty())
                addAttachmentFromPath(path);
        });

    makeItem(
        IconFactory::imageIcon(20, QColor("#38BDF8")),
        "Фотография",
        "PNG, JPG, WEBP, BMP",
        [this]()
        {
            QString path = QFileDialog::getOpenFileName(
                this, "Выберите изображение", QString(),
                "РР·РѕР±СЂР°Р¶РµРЅРёСЏ (*.png *.jpg *.jpeg *.webp *.bmp *.gif);;Р’СЃРµ С„Р°Р№Р»С‹ (*.*)");
            if (!path.isEmpty())
                addAttachmentFromPath(path);
        });

    if (QApplication::clipboard()->mimeData() &&
        QApplication::clipboard()->mimeData()->hasImage())
    {
        makeItem(
            IconFactory::brushIcon(20, QColor("#F59E0B")),
            "Вставить фото из буфера",
            "Взять скриншот/картинку из Ctrl+V",
            [this]()
            {
                QImage img = qvariant_cast<QImage>(
                    QApplication::clipboard()->mimeData()->imageData());
                if (!img.isNull())
                    addImageAttachment(img, "clipboard.png");
            });
    }

    m_attachPopup->adjustSize();
    QPoint pos = m_attachBtn->mapToGlobal(QPoint(-4, -m_attachPopup->height() - 8));
    m_attachPopup->move(pos);
    m_attachPopup->show();
}

void ChatPage::addAttachmentFromPath(const QString &path)
{
    QFileInfo fi(path);
    if (!fi.exists() || !fi.isFile())
        return;

    QImageReader reader(path);
    if (reader.canRead())
    {
        QImage img(path);
        if (!img.isNull())
        {
            addImageAttachment(img, fi.fileName());
            return;
        }
    }

    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return;
    const qint64 maxBytes = 64 * 1024;
    QByteArray raw = f.read(maxBytes);

    ChatAttachment att;
    att.kind = ChatAttachment::TextFile;
    att.fileName = fi.fileName();
    att.textContent = QString::fromUtf8(raw);
    att.fileSize = fi.size();
    m_pendingAttachments.append(att);
    refreshAttachmentsStrip();
}

void ChatPage::addImageAttachment(const QImage &img, const QString &name)
{
    if (img.isNull())
        return;

    ChatAttachment att;
    att.kind = ChatAttachment::ImageFile;
    att.fileName = name;
    att.image = img;
    att.encodedBytes = encodeImagePng(img);
    att.thumb = QPixmap::fromImage(
        img.scaled(64, 64, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation));
    m_pendingAttachments.append(att);
    refreshAttachmentsStrip();
}

void ChatPage::openImageEditor(int index)
{
    if (index < 0 || index >= m_pendingAttachments.size())
        return;
    ChatAttachment &att = m_pendingAttachments[index];
    if (att.kind != ChatAttachment::ImageFile || att.image.isNull())
        return;

    ImageEditorDialog dlg(att.image, this);
    if (dlg.exec() == QDialog::Accepted)
    {
        QImage edited = dlg.editedImage();
        if (!edited.isNull())
        {
            att.image = edited;
            att.encodedBytes = encodeImagePng(edited);
            att.thumb = QPixmap::fromImage(
                edited.scaled(64, 64, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation));
            QTimer::singleShot(0, this, [this]()
                               { refreshAttachmentsStrip(); });
        }
    }
}

void ChatPage::replaceAttachment(int index)
{
    if (index < 0 || index >= m_pendingAttachments.size())
        return;
    QString path = QFileDialog::getOpenFileName(
        this, "Заменить вложение", QString(), "Все файлы (*.*)");
    if (path.isEmpty())
        return;
    QFileInfo fi(path);
    if (!fi.exists() || !fi.isFile())
        return;

    QImageReader reader(path);
    if (reader.canRead())
    {
        QImage img(path);
        if (!img.isNull())
        {
            ChatAttachment att;
            att.kind = ChatAttachment::ImageFile;
            att.fileName = fi.fileName();
            att.image = img;
            att.encodedBytes = encodeImagePng(img);
            att.thumb = QPixmap::fromImage(
                img.scaled(64, 64, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation));
            m_pendingAttachments[index] = att;
            QTimer::singleShot(0, this, [this]()
                               { refreshAttachmentsStrip(); });
            return;
        }
    }

    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return;
    QByteArray raw = f.read(64 * 1024);
    ChatAttachment att;
    att.kind = ChatAttachment::TextFile;
    att.fileName = fi.fileName();
    att.textContent = QString::fromUtf8(raw);
    att.fileSize = fi.size();
    m_pendingAttachments[index] = att;
    QTimer::singleShot(0, this, [this]()
                       { refreshAttachmentsStrip(); });
}

void ChatPage::removeAttachment(int index)
{
    if (index < 0 || index >= m_pendingAttachments.size())
        return;
    m_pendingAttachments.remove(index);
    QTimer::singleShot(0, this, [this]()
                       { refreshAttachmentsStrip(); });
}

void ChatPage::clearPendingAttachments()
{
    m_pendingAttachments.clear();
    refreshAttachmentsStrip();
}

void ChatPage::refreshAttachmentsStrip()
{
    while (QLayoutItem *it = m_attachStripLay->takeAt(0))
    {
        if (QWidget *w = it->widget())
        {
            w->hide();
            w->deleteLater();
        }
        delete it;
    }

    if (m_pendingAttachments.isEmpty())
    {
        m_attachStrip->setVisible(false);
        updateSendButtonState(isGenerating());
        return;
    }
    m_attachStrip->setVisible(true);

    for (int i = 0; i < m_pendingAttachments.size(); ++i)
    {
        auto *chip = new AttachmentChip(
            i,
            m_pendingAttachments[i],
            [this](int idx)
            { openImageEditor(idx); },
            [this](int idx)
            { replaceAttachment(idx); },
            [this](int idx)
            { removeAttachment(idx); });
        m_attachStripLay->addWidget(chip);
    }
    m_attachStripLay->addStretch();
    updateSendButtonState(isGenerating());
}

void ChatPage::dragEnterEvent(QDragEnterEvent *e)
{
    if (e->mimeData()->hasUrls() || e->mimeData()->hasImage())
    {
        e->acceptProposedAction();
    }
}

void ChatPage::dropEvent(QDropEvent *e)
{
    if (e->mimeData()->hasImage())
    {
        QImage img = qvariant_cast<QImage>(e->mimeData()->imageData());
        if (!img.isNull())
            addImageAttachment(img, "dropped.png");
        e->acceptProposedAction();
        return;
    }
    if (e->mimeData()->hasUrls())
    {
        for (const QUrl &u : e->mimeData()->urls())
        {
            if (u.isLocalFile())
                addAttachmentFromPath(u.toLocalFile());
        }
        e->acceptProposedAction();
    }
}

void ChatPage::sendMessage()
{
    QString text = m_input->toPlainText().trimmed();
    if (text.isEmpty() && m_pendingAttachments.isEmpty())
        return;
    if (m_reply || (m_nativeWorker && m_nativeWorker->isRunning()) || (m_agentThread && m_agentThread->isRunning()))
        return;
    QSettings currentAgentSettings(QStringLiteral("SkvizyGPT"), QStringLiteral("SkvizyGPT"));
    const QString sharedMode = currentAgentSettings.value(QStringLiteral("agent/mode"), QStringLiteral("normal")).toString();
    if (m_modeCombo)
    {
        const int sharedModeIndex = m_modeCombo->findData(sharedMode);
        if (sharedModeIndex >= 0 && sharedModeIndex != m_modeCombo->currentIndex())
            m_modeCombo->setCurrentIndex(sharedModeIndex);
    }
    const QString sharedWorkspace = currentAgentSettings.value(QStringLiteral("agent/workspace")).toString();
    if (!sharedWorkspace.trimmed().isEmpty())
    {
        m_agentWorkspace = sharedWorkspace;
        if (m_workspaceBtn)
        {
            const QString name = QFileInfo(m_agentWorkspace).fileName();
            m_workspaceBtn->setText(name.isEmpty() ? QStringLiteral("Папка проекта") : name);
            m_workspaceBtn->setToolTip(m_agentWorkspace);
        }
    }
    if (m_chatTitle == QStringLiteral("Новый чат") && !text.isEmpty())
    {
        QString title = text.simplified();
        if (title.size() > 42)
            title = title.left(39).trimmed() + QStringLiteral("…");
        setChatTitle(title);
    }

    const quint64 generationId = ++m_generationSerial;
    m_fullResponse.clear();
    m_rawBuf.clear();
    m_lastStats = QJsonObject();
    m_nativeStats = QJsonObject();
    m_reasoningFilter.reset();
    m_agentActionFilter.reset();
    const bool internalContinuation = m_suppressNextUserBubble;
    m_suppressNextUserBubble = false;
    if (!internalContinuation)
        m_agentIterations = 0;

    m_input->clear();
    m_input->updateHeight();

    QString nowTime = QDateTime::currentDateTime().toString("HH:mm");

    QVector<ChatAttachment> sentAttachments = m_pendingAttachments;
    clearPendingAttachments();

    if (!internalContinuation)
    {
        auto *userMsg = new UserMessageWidget(text, nowTime, sentAttachments);
        m_chatLay->addWidget(userMsg);
    }

    m_currentAssistant = new AssistantMessageWidget(nowTime);
    m_chatLay->addWidget(m_currentAssistant);

    QTimer::singleShot(0, this, [this]()
                       { scrollBottom(); });

    QString fullUserContent = text;
    QJsonArray imagesArray;

    for (const auto &att : sentAttachments)
    {
        if (att.kind == ChatAttachment::ImageFile)
        {
            imagesArray.append(QString::fromLatin1(att.encodedBytes.toBase64()));
        }
        else if (att.kind == ChatAttachment::TextFile)
        {
            QString lang = languageFromExt(att.fileName);
            fullUserContent += "\n\n**Прикреплённый файл:** `" + att.fileName + "`\n"
                                                                                "```" +
                               lang + "\n" + att.textContent + "\n```";
        }
    }

    if (m_nativeBackend && !imagesArray.isEmpty())
    {
        if (m_currentAssistant)
        {
            m_currentAssistant->appendChunk("Для анализа изображений нужна мультимодальная GGUF-модель и её mmproj-файл. В текущей сборке встроенный текстовый движок принимает текст и файлы, но не обрабатывает изображения.");
            m_currentAssistant->finish(QString());
            m_currentAssistant = nullptr;
        }
        return;
    }

    if (fullUserContent.trimmed().isEmpty() && !imagesArray.isEmpty())
    {
        fullUserContent = "Проанализируй это изображение и опиши, что на нём. Если есть пометки/обводки — учти их.";
    }

    const QDateTime userTimestamp = QDateTime::currentDateTime();
    QString modelUserContent = fullUserContent;

    const double sizeB = modelSizeB(modelName);
    const bool isSmallModel = (sizeB > 0.0 && sizeB < 3.0);

    const bool qwen3Model = modelName.contains(QStringLiteral("qwen3"), Qt::CaseInsensitive);
    if (qwen3Model)
    {
        const QString mode = m_modeCombo ? m_modeCombo->currentData().toString()
                                         : QStringLiteral("normal");
        const bool canThink = (sizeB >= 3.0);

        bool wantThinking = false;
        if (canThink)
        {
            if (m_genMode == GenMode::Fast)
                wantThinking = false;
            else if (m_genMode == GenMode::Reasoning)
                wantThinking = true;
            else if (mode == QStringLiteral("plan") || mode == QStringLiteral("agent"))
                wantThinking = true;
            else
                wantThinking = false;
        }

        if (!wantThinking && !modelUserContent.contains(QStringLiteral("/no_think")))
            modelUserContent += QStringLiteral("\n/no_think");
    }

    QJsonObject userObj;
    userObj["role"] = "user";
    userObj["content"] = fullUserContent;
    userObj["displayContent"] = internalContinuation ? QString() : fullUserContent;
    userObj["timestamp"] = userTimestamp.toString(Qt::ISODateWithMs);
    if (!imagesArray.isEmpty())
    {
        userObj["images"] = imagesArray;
    }
    m_history.append(userObj);
    savePersistentHistory();

    QJsonArray promptHistory = historyForPrompt();
    if (modelUserContent != fullUserContent && promptHistory.size() > 0)
    {
        for (int i = promptHistory.size() - 1; i >= 0; --i)
        {
            QJsonObject item = promptHistory.at(i).toObject();
            if (item.value(QStringLiteral("role")).toString() == QStringLiteral("user"))
            {
                item[QStringLiteral("content")] = modelUserContent;
                promptHistory[i] = item;
                break;
            }
        }
    }
    QJsonObject sysObj;
    sysObj["role"] = "system";
    const QLocale environmentLocale = QLocale::system();
    const QString systemZone = QString::fromUtf8(QTimeZone::systemTimeZoneId());
    const QString interactionMode = m_modeCombo ? m_modeCombo->currentData().toString() : QStringLiteral("normal");

    QString systemPrompt;
    if (isSmallModel) {
        systemPrompt = QStringLiteral(
            "Ты SkvizyGPT — дружелюбный ИИ-ассистент. "
            "Отвечай на русском языке (если пользователь не попросил другой). "
            "Будь кратким, но полезным. Не выдумывай факты.");
    } else {
        systemPrompt = QStringLiteral(
            "Ты SkvizyGPT — локальный ИИ-ассистент.\n"
            "Правила:\n"
            "1. Отвечай на языке пользователя (по умолчанию — русский).\n"
            "2. Будь точным и полезным. Отвечай по делу.\n"
            "3. НИКОГДА не выдумывай факты, даты, время, возраст, биографию, ссылки, цитаты, версии ПО, результаты тестов.\n"
            "4. Если данных нет — скажи об этом прямо.\n"
            "5. Не утверждай, что выполнил действие, если не было инструмента.\n"
            "6. У тебя нет человеческого возраста, тела, личной биографии.\n"
            "7. Код оформляй в ```code``` блоках с указанием языка.");
    }
    if (!m_persona.trimmed().isEmpty())
        systemPrompt += QStringLiteral("\n\nПерсона: ") + m_persona.trimmed();
    if (!m_customRules.trimmed().isEmpty())
        systemPrompt += QStringLiteral("\n\nПравила: ") + m_customRules.trimmed();
    // Честность про даты/время: у тебя нет доступа к часам.
    // В обычном/быстром/плане — честно сказать. В Agent — использовать run_command.
    if (interactionMode == QStringLiteral("agent")) {
        systemPrompt += QStringLiteral(
            "\n\nЕсли пользователь спрашивает текущие дату/время — получи их командой "
            "run_command: Windows → `date /t && time /t`, Linux/macOS → `date`.");
    } else if (!isSmallModel) {
        systemPrompt += QStringLiteral(
            "\n\nЕсли пользователь спрашивает текущие дату/время — честно скажи, что у тебя нет "
            "доступа к часам. Не выдумывай дату. Можно предложить: «Включите режим Agent, "
            "чтобы я мог проверить системное время».");
    }

    if (interactionMode == QStringLiteral("plan")) {
        systemPrompt += QStringLiteral("\n\n[РЕЖИМ ПЛАН] Составь пошаговый план с критериями проверки. Ничего не выполняй — просто опиши шаги.");
    } else if (interactionMode == QStringLiteral("agent")) {
        systemPrompt += QStringLiteral(
            "\n\n[РЕЖИМ AGENT] Рабочая папка: %1\n"
            "Инструменты: list_files, read_file, mkdir, write_file, run_command.\n"
            "Для действия верни блок: <skvizy_agent_actions>{\"actions\":[{\"type\":\"write_file\",\"path\":\"relative/path\",\"content\":\"...\"}]}</skvizy_agent_actions>\n"
            "Путь только относительный. Не выдумывай результаты.")
            .arg(QDir::toNativeSeparators(m_agentWorkspace));
    }
    if (m_genMode == GenMode::Fast) {
        systemPrompt += QStringLiteral("\n\n[БЫСТРЫЙ ОТВЕТ] Отвечай максимально коротко — 1–2 предложения, без вступлений.");
    }
    if (m_nativeBackend && !isSmallModel)
        systemPrompt += QStringLiteral(" (Vision не поддерживается в этой сборке.)");

    sysObj["content"] = systemPrompt;

    QJsonArray messages;
    messages.append(sysObj);
    for (int i = 0; i < promptHistory.size(); ++i)
    {
        QJsonObject message = promptHistory.at(i).toObject();
        message.remove(QStringLiteral("displayContent"));
        messages.append(message);
    }

    NativeSamplerSettings effectiveSamplerSettings = m_samplerSettings;
    switch (m_genMode)
    {
    case GenMode::Reasoning:
        effectiveSamplerSettings.temperature = 0.4f;
        effectiveSamplerSettings.topK = 50;
        effectiveSamplerSettings.topP = 0.92f;
        effectiveSamplerSettings.minP = 0.05f;
        effectiveSamplerSettings.repeatPenalty = 1.10f;
        effectiveSamplerSettings.maxTokens = 2048;
        break;
    case GenMode::Fast:
        effectiveSamplerSettings.temperature = 0.3f;
        effectiveSamplerSettings.topK = 30;
        effectiveSamplerSettings.topP = 0.85f;
        effectiveSamplerSettings.minP = 0.05f;
        effectiveSamplerSettings.repeatPenalty = 1.12f;
        effectiveSamplerSettings.maxTokens = 256;
        break;
    case GenMode::Normal:
    default:
        effectiveSamplerSettings.temperature = 0.7f;
        effectiveSamplerSettings.topK = 40;
        effectiveSamplerSettings.topP = 0.90f;
        effectiveSamplerSettings.minP = 0.05f;
        effectiveSamplerSettings.repeatPenalty = 1.10f;
        effectiveSamplerSettings.maxTokens = 1024;
        break;
    }
    effectiveSamplerSettings.seed = m_samplerSettings.seed;

    QJsonObject options;
    options["num_thread"] = m_numThread;
    options["num_ctx"] = m_numCtx;
    options["num_predict"] = effectiveSamplerSettings.maxTokens;
    options["temperature"] = effectiveSamplerSettings.temperature;
    options["top_k"] = effectiveSamplerSettings.topK;
    options["top_p"] = m_samplerSettings.topP;
    options["min_p"] = m_samplerSettings.minP;
    options["repeat_penalty"] = m_samplerSettings.repeatPenalty;
    options["repeat_last_n"] = m_samplerSettings.repeatLastN;
    options["frequency_penalty"] = m_samplerSettings.frequencyPenalty;
    options["presence_penalty"] = m_samplerSettings.presencePenalty;
    if (m_samplerSettings.seed != 0xFFFFFFFFu)
        options["seed"] = static_cast<qint64>(m_samplerSettings.seed);

    QJsonObject body;
    body["model"] = modelName;
    body["messages"] = messages;
    body["stream"] = true;
    body["keep_alive"] = "30m";
    body["options"] = options;

    if (m_nativeBackend)
    {
        if (!m_nativeManager || m_nativeManager->isBusy() || !m_nativeManager->isModelLoaded() ||
            QFileInfo(m_nativeManager->loadedModelPath()).absoluteFilePath() != QFileInfo(modelName).absoluteFilePath())
        {
            const QString err = "Эта GGUF-модель сейчас не загружена в память. Выберите модель и дождитесь завершения загрузки.";
            if (!m_history.isEmpty())
                m_history.removeLast();
            savePersistentHistory();
            if (m_currentAssistant)
            {
                m_currentAssistant->appendChunk("**Ошибка локального движка:** " + err);
                m_currentAssistant->finish(QString());
                m_currentAssistant = nullptr;
            }
            if (onError)
                onError(err);
            return;
        }

        QVector<QPair<QString, QString>> chatMessages;
        chatMessages.append(qMakePair(QString("system"), sysObj.value("content").toString()));
        for (const auto &entry : promptHistory)
        {
            const QJsonObject obj = entry.toObject();
            chatMessages.append(qMakePair(obj.value("role").toString(), obj.value("content").toString()));
        }

        QString prompt;
        QString templateError;
        if (!m_nativeManager->formatChatPrompt(chatMessages, &prompt, &templateError))
        {
            if (!m_history.isEmpty())
                m_history.removeLast();
            savePersistentHistory();
            if (m_currentAssistant)
            {
                m_currentAssistant->appendChunk("**Ошибка chat template:** " + templateError);
                m_currentAssistant->finish(QString());
                m_currentAssistant = nullptr;
            }
            if (onError)
                onError(templateError);
            return;
        }

        m_reasoningFilter.reset();
        m_fullResponse.clear();
        m_nativeWorker = new NativeInferenceWorker(m_nativeManager, prompt, m_numThread, m_numCtx, effectiveSamplerSettings, this);
        NativeInferenceWorker *worker = m_nativeWorker;
        connect(worker, &QThread::finished, this, [this, worker]()
                {
            if (m_nativeWorker == worker) m_nativeWorker = nullptr;
            worker->deleteLater(); });
        connect(worker, &NativeInferenceWorker::statsReady, this, [this, generationId](const QJsonObject &stats)
                {
            if (generationId == m_generationSerial)
                m_nativeStats = stats; });
        connect(worker, &NativeInferenceWorker::tokenReady, this, [this, generationId](const QString &piece)
                {
            if (generationId != m_generationSerial) return;
            const QString reasoningVisible = m_reasoningFilter.push(piece);
            const QString visible = m_agentActionFilter.push(reasoningVisible);
            if (!visible.isEmpty()) {
                m_fullResponse += visible;
                if (m_currentAssistant) m_currentAssistant->appendChunk(visible);
                scrollIfNearBottom();
            } });
        connect(worker, &NativeInferenceWorker::completed, this, [this, generationId](const QString &err, int count, double speed)
                {
            if (generationId != m_generationSerial) return;

            const QString reasoningTail = m_reasoningFilter.finish();
            const QString tail = m_agentActionFilter.push(reasoningTail) + m_agentActionFilter.finish();
            const bool hadAgentBlock = m_agentActionFilter.sawActionBlock();
            const QJsonObject agentManifest = m_agentActionFilter.takeActions();
            if (!tail.isEmpty()) {
                m_fullResponse += tail;
                if (m_currentAssistant) m_currentAssistant->appendChunk(tail);
            }

            const bool detailedStats =
                QSettings(QStringLiteral("SkvizyGPT"), QStringLiteral("SkvizyGPT"))
                    .value(QStringLiteral("ui/showDetailedStats"), false).toBool();

            QString stats;
            if (count > 0)
                stats = QStringLiteral("⚡ %1 tok/s").arg(speed, 0, 'f', 2);

            if (detailedStats)
            {
                if (count > 0)
                    stats += QStringLiteral(" · %1 tok").arg(count);
                if (!m_nativeStats.isEmpty())
                {
                    if (m_nativeStats.contains(QStringLiteral("promptTokens")))
                        stats += QStringLiteral(" · prompt %1").arg(m_nativeStats.value(QStringLiteral("promptTokens")).toInt());
                    if (m_nativeStats.contains(QStringLiteral("cachedPrefixTokens")))
                        stats += QStringLiteral(" · cache %1").arg(m_nativeStats.value(QStringLiteral("cachedPrefixTokens")).toInt());
                    if (m_nativeStats.contains(QStringLiteral("prefillMs")))
                        stats += QStringLiteral(" · prefill %1 ms").arg(m_nativeStats.value(QStringLiteral("prefillMs")).toVariant().toLongLong());
                    if (m_nativeStats.contains(QStringLiteral("ttftMs")))
                        stats += QStringLiteral(" · TTFT %1 ms").arg(m_nativeStats.value(QStringLiteral("ttftMs")).toVariant().toLongLong());
                }
            }

            if (!err.isEmpty() && err != "Остановлено" && m_currentAssistant)
                m_currentAssistant->appendChunk(QStringLiteral("\n\n**Ошибка движка:** ") + err);
            else if (err == "Остановлено" && m_currentAssistant)
                stats += (stats.isEmpty() ? QString() : QString(" · ")) + "Остановлено";

            if (!m_fullResponse.isEmpty()) {
                QJsonObject ai;
                ai["role"] = "assistant";
                ai["content"] = m_fullResponse;
                ai["timestamp"] = QDateTime::currentDateTime().toString(Qt::ISODateWithMs);
                m_history.append(ai);
                savePersistentHistory();
            }
            if (m_currentAssistant) {
                m_currentAssistant->finish(stats);
                m_currentAssistant = nullptr;
            }
            updateSendButtonState(false);
            if (onGenerationStateChanged) onGenerationStateChanged(false);
            scrollIfNearBottom();
            if (!err.isEmpty() && err != "Остановлено" && onError) onError(err);
            if (!agentManifest.isEmpty()) handleAgentActions(agentManifest, generationId);
            else if (hadAgentBlock && m_modeCombo && m_modeCombo->currentData().toString() == QStringLiteral("agent")) {
                m_currentAssistant = new AssistantMessageWidget(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm")));
                m_chatLay->addWidget(m_currentAssistant);
                m_currentAssistant->appendChunk(QStringLiteral("[Agent] Не удалось разобрать JSON-инструкцию. Ничего не выполнялось; повтори запрос или уточни задачу."));
                m_currentAssistant->finish();
                m_currentAssistant = nullptr;
                m_agentIterations = 0;
            } else if (m_modeCombo && m_modeCombo->currentData().toString() == QStringLiteral("agent")) m_agentIterations = 0; });
        updateSendButtonState(true);
        if (m_currentAssistant)
            m_currentAssistant->startThinking();
        if (onGenerationStateChanged)
            onGenerationStateChanged(true);
        worker->start();
        return;
    }

    QNetworkRequest req(QUrl("http://localhost:11434/api/chat"));
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");

    m_reply = nam->post(req, QJsonDocument(body).toJson(QJsonDocument::Compact));
    if (m_currentAssistant)
        m_currentAssistant->startThinking();

    updateSendButtonState(true);
    if (onGenerationStateChanged)
        onGenerationStateChanged(true);

    connect(m_reply, &QNetworkReply::readyRead, this, [this, generationId]()
            {
        if (!m_reply || generationId != m_generationSerial) return;
        m_rawBuf.append(m_reply->readAll());

        while (true) {
            int nl = m_rawBuf.indexOf('\n');
            if (nl == -1) break;
            QByteArray line = m_rawBuf.left(nl).trimmed();
            m_rawBuf.remove(0, nl + 1);
            if (line.isEmpty()) continue;

            QJsonDocument doc = QJsonDocument::fromJson(line);
            if (!doc.isObject()) continue;
            QJsonObject obj = doc.object();

            if (obj.contains("message")) {
                const QString chunk = obj.value("message").toObject().value("content").toString();
                if (!chunk.isEmpty()) {
                    const QString reasoningVisible = m_reasoningFilter.push(chunk);
                    const QString visible = m_agentActionFilter.push(reasoningVisible);
                    if (!visible.isEmpty()) {
                        m_fullResponse += visible;
                        if (m_currentAssistant) m_currentAssistant->appendChunk(visible);
                        scrollIfNearBottom();
                    }
                }
            }

            if (obj.value("done").toBool()) {
                m_lastStats = obj;
            }
        } });

    connect(m_reply, &QNetworkReply::finished, this, [this, generationId]()
            {
        if (m_reply) m_rawBuf.append(m_reply->readAll());

        // Ollama streams JSONL; the final record may not end with a newline.
        const QByteArray rawErrBody = m_rawBuf;
        if (generationId == m_generationSerial && !m_rawBuf.trimmed().isEmpty()) {
            const QByteArray tail = m_rawBuf.trimmed();
            const QJsonDocument tailDoc = QJsonDocument::fromJson(tail);
            if (tailDoc.isObject()) {
                const QJsonObject tailObj = tailDoc.object();
                const QString chunk = tailObj.value("message").toObject().value("content").toString();
                if (!chunk.isEmpty()) {
                    const QString reasoningVisible = m_reasoningFilter.push(chunk);
                    const QString visible = m_agentActionFilter.push(reasoningVisible);
                    if (!visible.isEmpty()) {
                        m_fullResponse += visible;
                        if (m_currentAssistant) m_currentAssistant->appendChunk(visible);
                    }
                }
                if (tailObj.value("done").toBool()) m_lastStats = tailObj;
            }
        }
        m_rawBuf.clear();

        if (generationId != m_generationSerial) {
            if (m_reply) { m_reply->deleteLater(); m_reply = nullptr; }
            return;
        }

        const QString reasoningTail = m_reasoningFilter.finish();
        const QString visibleTail = m_agentActionFilter.push(reasoningTail) + m_agentActionFilter.finish();
        const bool hadAgentBlock = m_agentActionFilter.sawActionBlock();
        const QJsonObject agentManifest = m_agentActionFilter.takeActions();
        if (!visibleTail.isEmpty()) {
            m_fullResponse += visibleTail;
            if (m_currentAssistant) m_currentAssistant->appendChunk(visibleTail);
        }

        const bool detailedStats =
            QSettings(QStringLiteral("SkvizyGPT"), QStringLiteral("SkvizyGPT"))
                .value(QStringLiteral("ui/showDetailedStats"), false).toBool();

        QString statsHtml;
        if (!m_lastStats.isEmpty()) {
            const double evalCount = m_lastStats.value("eval_count").toDouble();
            const double evalDurSec = m_lastStats.value("eval_duration").toDouble() / 1e9;
            const double tps = (evalDurSec > 0.0001) ? (evalCount / evalDurSec) : 0.0;
            if (evalCount > 0) {
                statsHtml = QStringLiteral("⚡ %1 tok/s").arg(tps, 0, 'f', 2);
                if (detailedStats) {
                    statsHtml += QStringLiteral(" · %1 tok").arg(int(evalCount));
                    const double promptCount = m_lastStats.value("prompt_eval_count").toDouble();
                    if (promptCount > 0)
                        statsHtml += QStringLiteral(" · prompt %1").arg(int(promptCount));
                    const double promptDurMs = m_lastStats.value("prompt_eval_duration").toDouble() / 1e6;
                    if (promptDurMs > 0)
                        statsHtml += QStringLiteral(" · prefill %1 ms").arg(qint64(promptDurMs));
                }
            }
        }

        if (m_reply) {
            if (m_reply->error() == QNetworkReply::OperationCanceledError) {
                if (!statsHtml.isEmpty()) statsHtml += " · ";
                statsHtml += "Остановлено";
            } else if (m_reply->error() != QNetworkReply::NoError) {
                QString err = m_reply->errorString();
                const QByteArray rawErr = rawErrBody;
                if (rawErr.contains("does not support images") ||
                    rawErr.contains("vision") ||
                    rawErr.contains("mmproj")) {
                    err = "Выбранная модель не поддерживает анализ изображений. "
                          "Выберите vision-модель (например, llava, qwen2.5vl, gemma3, minicpm-v).";
                }
                if (m_currentAssistant) {
                    m_currentAssistant->appendChunk("\n\n**Ошибка подключения к локальному сервису:** " + err);
                }
                if (onError) onError(err);
            }
        }

        if (!m_fullResponse.isEmpty()) {
            QJsonObject ai;
            ai["role"] = "assistant";
            ai["content"] = m_fullResponse;
            ai["timestamp"] = QDateTime::currentDateTime().toString(Qt::ISODateWithMs);
            m_history.append(ai);
            savePersistentHistory();
        }
        if (m_currentAssistant) {
            m_currentAssistant->finish(statsHtml);
            m_currentAssistant = nullptr;
        }

        if (m_reply) {
            m_reply->deleteLater();
            m_reply = nullptr;
        }

        updateSendButtonState(false);
        if (onGenerationStateChanged) onGenerationStateChanged(false);
        scrollIfNearBottom();
        if (!agentManifest.isEmpty()) handleAgentActions(agentManifest, generationId);
        else if (hadAgentBlock && m_modeCombo && m_modeCombo->currentData().toString() == QStringLiteral("agent")) {
            m_currentAssistant = new AssistantMessageWidget(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm")));
            m_chatLay->addWidget(m_currentAssistant);
            m_currentAssistant->appendChunk(QStringLiteral("[Agent] Не удалось разобрать JSON-инструкцию. Ничего не выполнялось; повтори запрос или уточни задачу."));
            m_currentAssistant->finish();
            m_currentAssistant = nullptr;
            m_agentIterations = 0;
        } else if (m_modeCombo && m_modeCombo->currentData().toString() == QStringLiteral("agent")) m_agentIterations = 0; });
}

void ChatPage::chooseAgentWorkspace()
{
    const QString selected = QFileDialog::getExistingDirectory(
        this, QStringLiteral("Выбери рабочую папку Agent"), m_agentWorkspace,
        QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);
    if (selected.isEmpty())
        return;
    m_agentWorkspace = QDir(selected).absolutePath();
    QDir().mkpath(m_agentWorkspace);
    QSettings settings(QStringLiteral("SkvizyGPT"), QStringLiteral("SkvizyGPT"));
    settings.setValue(QStringLiteral("agent/workspace"), m_agentWorkspace);
    if (m_workspaceBtn)
    {
        m_workspaceBtn->setToolTip(m_agentWorkspace);
        m_workspaceBtn->setText(QFileInfo(m_agentWorkspace).fileName().isEmpty()
                                    ? QStringLiteral("Рабочая папка")
                                    : QFileInfo(m_agentWorkspace).fileName());
    }
}

void ChatPage::handleAgentActions(const QJsonObject &manifest, quint64 generationId)
{
    if (generationId != m_generationSerial || !m_modeCombo ||
        m_modeCombo->currentData().toString() != QStringLiteral("agent"))
        return;

    const QJsonArray actions = manifest.value(QStringLiteral("actions")).toArray();
    if (actions.isEmpty())
    {
        m_currentAssistant = new AssistantMessageWidget(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm")));
        m_chatLay->addWidget(m_currentAssistant);
        m_currentAssistant->appendChunk(QStringLiteral("[Agent] В блоке действий отсутствует непустой массив actions. Ничего не выполнялось."));
        m_currentAssistant->finish();
        m_currentAssistant = nullptr;
        return;
    }
    if (m_agentIterations >= 5)
    {
        // FIX: m_currentAssistant Р·РґРµСЃСЊ РІСЃРµРіРґР° nullptr (РµРіРѕ Р·Р°РєСЂС‹Р»Рё РІ completed-РєРѕР»Р±СЌРєРµ).
        // РЎРѕР·РґР°С‘Рј РЅРѕРІС‹Р№ РІРёРґР¶РµС‚ РґР»СЏ СЃРѕРѕР±С‰РµРЅРёСЏ.
        auto *limitMsg = new AssistantMessageWidget(
            QDateTime::currentDateTime().toString(QStringLiteral("HH:mm")));
        m_chatLay->addWidget(limitMsg);
        limitMsg->appendChunk(QStringLiteral(
            "[Agent] Достигнут лимит в 5 последовательных шагов. "
            "Проверь результат и запусти следующий шаг отдельно."));
        limitMsg->finish();
        m_agentIterations = 0;
        return;
    }

    const QString description = AgentWorkspace::describe(manifest);
    QMessageBox confirmBox(this);
    confirmBox.setWindowTitle(QStringLiteral("Подтверждение действий Agent"));
    confirmBox.setText(QStringLiteral(
                           "SkvizyGPT запрашивает выполнение действий в папке:\n%1\n\n%2\n\n"
                           "Команды будут запущены с правами текущего пользователя. "
                           "Не подтверждай незнакомые или опасные команды.")
                           .arg(QDir::toNativeSeparators(m_agentWorkspace), description));
    QPushButton *yesBtn = confirmBox.addButton(QStringLiteral("Выполнить"), QMessageBox::AcceptRole);
    confirmBox.addButton(QStringLiteral("Отмена"), QMessageBox::RejectRole);
    confirmBox.exec();
    const bool approved = (confirmBox.clickedButton() == yesBtn);
    if (!approved)
    {
        const QString denied = QStringLiteral("Пользователь отклонил пакет действий Agent. Никакие файлы и команды не выполнялись.");
        QJsonObject toolResult;
        toolResult[QStringLiteral("role")] = QStringLiteral("user");
        toolResult[QStringLiteral("content")] = QStringLiteral("[Р Р•Р—РЈР›Р¬РўРђРў РРќРЎРўР РЈРњР•РќРўРћР’]\n") + denied;
        toolResult[QStringLiteral("displayContent")] = QStringLiteral("[Внутренний результат инструментов]");
        toolResult[QStringLiteral("timestamp")] = QDateTime::currentDateTime().toString(Qt::ISODateWithMs);
        m_history.append(toolResult);
        savePersistentHistory();
        m_currentAssistant = new AssistantMessageWidget(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm")));
        m_chatLay->addWidget(m_currentAssistant);
        m_currentAssistant->appendChunk(denied);
        m_currentAssistant->finish();
        m_currentAssistant = nullptr;
        m_agentIterations = 0;
        return;
    }

    ++m_agentIterations;
    m_currentAssistant = new AssistantMessageWidget(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm")));
    m_chatLay->addWidget(m_currentAssistant);
    m_currentAssistant->setTypingText(QStringLiteral("Agent выполняет подтверждённые действия в Workspace…"));
    const QString workspace = m_agentWorkspace;
    QPointer<ChatPage> guard(this);
    const quint64 serialForAgent = m_generationSerial;
    QThread *thread = QThread::create([guard, manifest, workspace, serialForAgent]()
                                      {
        const QString result = AgentWorkspace::execute(manifest, workspace);
        if (!guard) return;
        QMetaObject::invokeMethod(guard.data(), [guard, result, serialForAgent]() {
            if (!guard) return;
            if (guard->m_generationSerial != serialForAgent) return;   // FIX: С‡Р°С‚ РѕС‡РёС‰РµРЅ
            QJsonObject toolResult;
            toolResult[QStringLiteral("role")] = QStringLiteral("user");
            toolResult[QStringLiteral("content")] = QStringLiteral("[Р Р•Р—РЈР›Р¬РўРђРў РРќРЎРўР РЈРњР•РќРўРћР’ вЂ” С„Р°РєС‚РёС‡РµСЃРєРёР№ РІС‹РІРѕРґ РїСЂРёР»РѕР¶РµРЅРёСЏ]\n") + result;
            toolResult[QStringLiteral("displayContent")] = QStringLiteral("[Внутренний результат инструментов]");
            toolResult[QStringLiteral("timestamp")] = QDateTime::currentDateTime().toString(Qt::ISODateWithMs);
            guard->m_history.append(toolResult);
            guard->savePersistentHistory();
            if (guard->m_currentAssistant) {
                guard->m_currentAssistant->appendChunk(QStringLiteral("Результат выполнения:\n") + result);
                guard->m_currentAssistant->finish();
                guard->m_currentAssistant = nullptr;
            }
            if (result.contains(QStringLiteral("Остановлено пользователем"), Qt::CaseInsensitive) ||
                !guard->m_modeCombo || guard->m_modeCombo->currentData().toString() != QStringLiteral("agent")) {
                guard->m_agentIterations = 0;
                return;
            }
            if (guard->m_agentIterations < 5) {
                guard->m_input->setPlainText(QStringLiteral("Продолжи задачу, используя фактический результат инструментов выше. Если нужны дополнительные действия, запроси их через блок <skvizy_agent_actions>. Не повторяй уже успешно выполненные действия без необходимости."));
                guard->m_suppressNextUserBubble = true;
                QTimer::singleShot(100, guard, [guard]() { if (guard) guard->sendMessage(); });
            } else {
                guard->m_agentIterations = 0;
            }
        }, Qt::QueuedConnection); });
    m_agentThread = thread;
    if (onGenerationStateChanged)
        onGenerationStateChanged(true);
    connect(thread, &QThread::finished, this, [this, thread]()
            {
        if (m_agentThread == thread) m_agentThread = nullptr;
        if (onGenerationStateChanged) onGenerationStateChanged(false); });
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);
    thread->start();
}

void ChatPage::stopGeneration()
{
    if (m_reply)
        m_reply->abort();
    if (m_nativeWorker && m_nativeWorker->isRunning())
        m_nativeWorker->requestStop();
    if (m_agentThread && m_agentThread->isRunning())
        m_agentThread->requestInterruption();
}

void ChatPage::waitForGeneration()
{
    if (m_nativeWorker)
    {
        m_nativeWorker->requestStop();
        m_nativeWorker->wait();
    }
    if (m_agentThread && m_agentThread->isRunning())
    {
        m_agentThread->requestInterruption();
        m_agentThread->wait();
    }
}

void ChatPage::clearChat()
{
    // Invalidate queued token/finished callbacks before clearing widgets/history.
    ++m_generationSerial;
    stopGeneration();
    clearPendingAttachments();
    m_currentAssistant = nullptr;
    m_fullResponse.clear();
    m_rawBuf.clear();
    m_nativeStats = QJsonObject();
    m_history = QJsonArray();
    savePersistentHistory();
    while (QLayoutItem *it = m_chatLay->takeAt(0))
    {
        if (it->widget())
            it->widget()->deleteLater();
        delete it;
    }
    updateSendButtonState(false);
    if (onGenerationStateChanged)
        onGenerationStateChanged(false);
}

QJsonArray ChatPage::historyForPrompt() const
{
    QJsonArray promptHistory = m_history;
    auto totalChars = [&promptHistory]()
    {
        qsizetype total = 0;
        for (const QJsonValue &value : promptHistory)
            total += value.toObject().value(QStringLiteral("content")).toString().size();
        return total;
    };

    constexpr qsizetype upperChars = 8000;
    constexpr qsizetype lowerChars = 5600;

    // Large-step watermark: only trim after the upper limit and stop near the
    // lower limit. This keeps the prefix stable across several normal turns.
    if (totalChars() <= upperChars)
        return promptHistory;

    while (totalChars() > lowerChars && promptHistory.size() > 2)
    {
        int removeIndex = -1;
        for (int i = 0; i + 1 < promptHistory.size(); ++i)
        {
            const QJsonObject first = promptHistory.at(i).toObject();
            const QJsonObject second = promptHistory.at(i + 1).toObject();
            if (i + 2 >= promptHistory.size())
                break;

            const QString firstRole = first.value(QStringLiteral("role")).toString();
            const QString secondRole = second.value(QStringLiteral("role")).toString();
            if (firstRole == QStringLiteral("user") &&
                (secondRole == QStringLiteral("assistant") || secondRole == QStringLiteral("tool") || secondRole.isEmpty()))
            {
                removeIndex = i;
                break;
            }
        }

        if (removeIndex < 0)
            break;

        promptHistory.removeAt(removeIndex);
        if (removeIndex < promptHistory.size())
            promptHistory.removeAt(removeIndex);
    }

    return promptHistory;
}

void ChatPage::savePersistentHistory() const
{
    if (!ChatDatabase::instance().isOpen() || m_chatId.isEmpty())
        return;

    // Quick diff: avoid rewriting the whole table if nothing changed.
    const auto existing = ChatDatabase::instance().getMessages(m_chatId);
    bool differs = existing.size() != m_history.size();
    if (!differs)
    {
        for (int i = 0; i < m_history.size(); ++i)
        {
            const QJsonObject item = m_history.at(i).toObject();
            const MessageInfo &dbItem = existing.at(i);
            const QString role = item.value(QStringLiteral("role")).toString();
            const QString content = item.value(QStringLiteral("content")).toString();
            const QString displayContent = item.value(QStringLiteral("displayContent")).toString(content);
            QJsonObject meta = item.value(QStringLiteral("meta")).toObject();
            if (item.contains(QStringLiteral("images")))
                meta[QStringLiteral("images")] = item.value(QStringLiteral("images"));
            if (dbItem.role != role || dbItem.content != content ||
                dbItem.displayContent != displayContent || dbItem.meta != meta)
            {
                differs = true;
                break;
            }
        }
    }
    if (!differs)
        return;

    QList<MessageInfo> messages;
    messages.reserve(m_history.size());
    for (const QJsonValue &value : m_history)
    {
        if (!value.isObject())
            continue;
        QJsonObject item = value.toObject();

        MessageInfo m;
        m.chatId = m_chatId;
        m.role = item.value(QStringLiteral("role")).toString();
        m.content = item.value(QStringLiteral("content")).toString();
        m.displayContent = item.value(QStringLiteral("displayContent")).toString(m.content);
        const qint64 ts = QDateTime::fromString(
                              item.value(QStringLiteral("timestamp")).toString(),
                              Qt::ISODateWithMs)
                              .toMSecsSinceEpoch();
        m.timestamp = ts > 0 ? ts : QDateTime::currentMSecsSinceEpoch();
        m.meta = item.value(QStringLiteral("meta")).toObject();
        if (item.contains(QStringLiteral("images")))
            m.meta[QStringLiteral("images")] = item.value(QStringLiteral("images"));
        messages.append(m);
    }

    // FIX: single transaction — either all messages replaced, or none.
    // Previously: while-loop of deleteLastUserAndAssistant + N * addMessage,
    // none of it atomic.
    ChatDatabase::instance().replaceChatMessages(m_chatId, messages);
}

void ChatPage::loadPersistentHistory()
{
    m_history = QJsonArray();

    if (!ChatDatabase::instance().isOpen() || m_chatId.isEmpty())
        return;

    const auto messages = ChatDatabase::instance().getMessages(m_chatId);
    for (const MessageInfo &message : messages)
    {
        QJsonObject item;
        item[QStringLiteral("role")] = message.role;
        item[QStringLiteral("content")] = message.content;
        item[QStringLiteral("displayContent")] = message.displayContent;
        item[QStringLiteral("timestamp")] = QDateTime::fromMSecsSinceEpoch(message.timestamp).toString(Qt::ISODateWithMs);
        item[QStringLiteral("dbId")] = static_cast<qint64>(message.id);
        if (!message.meta.isEmpty())
            item[QStringLiteral("meta")] = message.meta;
        if (message.meta.contains(QStringLiteral("images")))
            item[QStringLiteral("images")] = message.meta.value(QStringLiteral("images"));
        m_history.append(item);

        const QString content = message.role == QStringLiteral("user")
                                    ? message.displayContent
                                    : message.content;
        const QString timeText = message.timestamp > 0
                                     ? QDateTime::fromMSecsSinceEpoch(message.timestamp).toLocalTime().toString(QStringLiteral("HH:mm"))
                                     : QString();
        if (message.role == QStringLiteral("user"))
        {
            if (!content.isEmpty())
                m_chatLay->addWidget(new UserMessageWidget(content, timeText));
        }
        else if (message.role == QStringLiteral("assistant"))
        {
            auto *assistantMessage = new AssistantMessageWidget(timeText);
            assistantMessage->appendChunk(content);
            assistantMessage->finish(QString());
            m_chatLay->addWidget(assistantMessage);
        }
    }

    QTimer::singleShot(0, this, [this]()
                       { scrollBottom(); });
}

void ChatPage::scrollBottom()
{
    m_pinnedToBottom = true;
    m_programmaticScroll = true;
    m_scrollBar->setValue(m_scrollBar->maximum());
    m_programmaticScroll = false;
}

void ChatPage::scrollIfNearBottom()
{
    // Only update the "pinned" state. Actual scrolling happens in the
    // rangeChanged handler when the scrollbar's maximum grows due to layout
    // reflow. This avoids the previous bug of firing N queued singleShots per
    // streaming chunk, each scrolling to a stale maximum.
    const int max = m_scrollBar->maximum();
    const int val = m_scrollBar->value();
    if (max - val <= 120)
    {
        m_pinnedToBottom = true;
    }
}

void ChatPage::resizeEvent(QResizeEvent *e)
{
    QWidget::resizeEvent(e);

    if (!m_conversation)
        return;

    // Адаптация: ширина колонки сообщений с отступами для аватара,
    // ограниченная диапазоном читаемой ширины.
    const int avail = m_conversation->width() - 60;
    const int maxW = qBound(200, avail, 760);

    for (QWidget *w : findChildren<QWidget *>()) {
        if (auto *b = dynamic_cast<WrappingTextBrowser *>(w))
            b->setMaxContentWidth(maxW);
    }
}
