#include "SettingsDialog.h"
#include "util/IconFactory.h"
#include "engine/NativeModelManager.h"

#include <QFrame>
#include <QLabel>
#include <QPushButton>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGraphicsDropShadowEffect>
#include <QScrollArea>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QComboBox>
#include <QCheckBox>
#include <QSlider>
#include <QTextEdit>
#include <QFormLayout>
#include <QSettings>
#include <QFileInfo>
#include <QPoint>

SettingsDialog::SettingsDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setModal(true);
    setMinimumSize(920, 620);
    resize(1100, 760);

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(20, 20, 20, 20);
    outer->setSpacing(0);

    auto *frame = new QFrame(this);
    frame->setObjectName("settingsDialogFrame");
    frame->setAttribute(Qt::WA_StyledBackground, true);
    frame->setStyleSheet(
        "QFrame#settingsDialogFrame { "
        "  background: #0A0A12; "
        "  border: 1px solid #1E2030; "
        "  border-radius: 18px; }");

    auto *shadow = new QGraphicsDropShadowEffect(frame);
    shadow->setBlurRadius(48);
    shadow->setColor(QColor(0, 0, 0, 200));
    shadow->setOffset(0, 10);
    frame->setGraphicsEffect(shadow);

    outer->addWidget(frame);

    auto *frameLay = new QVBoxLayout(frame);
    frameLay->setContentsMargins(0, 0, 0, 0);
    frameLay->setSpacing(0);

    // ── Titlebar ──
    auto *bar = new QWidget(frame);
    bar->setFixedHeight(44);
    bar->setStyleSheet(
        "background: transparent; border: none; "
        "border-top-left-radius: 18px; border-top-right-radius: 18px;");

    auto *barLay = new QHBoxLayout(bar);
    barLay->setContentsMargins(18, 0, 12, 0);
    barLay->setSpacing(8);

    auto *iconLbl = new QLabel(bar);
    iconLbl->setFixedSize(20, 20);
    iconLbl->setAlignment(Qt::AlignCenter);
    iconLbl->setPixmap(IconFactory::appLogo(20));
    iconLbl->setStyleSheet("background: transparent; border: none;");
    barLay->addWidget(iconLbl);

    auto *titleLbl = new QLabel(QStringLiteral("Настройки AI"), bar);
    titleLbl->setStyleSheet(
        "color: #C0C4D4; font-size: 13px; font-weight: 600; "
        "background: transparent; border: none;");
    barLay->addWidget(titleLbl);
    barLay->addStretch(1);

    auto *closeBtn = new QPushButton(QStringLiteral("×"), bar);
    closeBtn->setFixedSize(32, 32);
    closeBtn->setCursor(Qt::PointingHandCursor);
    closeBtn->setToolTip(QStringLiteral("Закрыть"));
    closeBtn->setStyleSheet(
        "QPushButton { background: transparent; color: #AEB4C5; "
        "  border: none; border-radius: 8px; font-size: 18px; padding: 0; }"
        "QPushButton:hover { background: #1E2132; color: #FFFFFF; }");
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::accept);
    barLay->addWidget(closeBtn);

    frameLay->addWidget(bar);

    auto *sep = new QFrame(frame);
    sep->setFixedHeight(1);
    sep->setStyleSheet("background: #1A1C28; border: none;");
    frameLay->addWidget(sep);

    // ── ScrollArea с содержимым ──
    auto *scroll = new QScrollArea(frame);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setStyleSheet(
        "QScrollArea { background: transparent; border: none; }"
        "QScrollArea > QWidget > QWidget { background: transparent; }"
        "QScrollBar:vertical { background: transparent; width: 7px; margin: 2px; }"
        "QScrollBar::handle:vertical { background: #2B2F3E; border-radius: 3px; min-height: 26px; }"
        "QScrollBar::handle:vertical:hover { background: #3F465E; }"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }");

    auto *body = new QWidget();
    body->setStyleSheet("background: transparent;");
    auto *bodyLay = new QVBoxLayout(body);
    bodyLay->setContentsMargins(28, 20, 28, 20);
    bodyLay->setSpacing(14);

    // ── Заголовок ──
    auto *pageTitle = new QLabel(QStringLiteral("AI"), body);
    pageTitle->setStyleSheet(
        "color: #F0F2F8; font-size: 22px; font-weight: 700; "
        "background: transparent; border: none;");
    bodyLay->addWidget(pageTitle);

    auto *pageSub = new QLabel(QStringLiteral("Полная настройка модели под себя"), body);
    pageSub->setStyleSheet(
        "color: #6E7388; font-size: 12.5px; "
        "background: transparent; border: none;");
    bodyLay->addWidget(pageSub);

    auto addFieldLabel = [](QWidget *parent, const QString &text)
    {
        auto *l = new QLabel(text, parent);
        l->setStyleSheet("color: #8E93A2; font-size: 11px; "
                         "background: transparent; border: none;");
        return l;
    };

    auto makeCard = [&](const QString &title, const QString &sub) -> QVBoxLayout *
    {
        auto *card = new QFrame(body);
        card->setStyleSheet(
            "QFrame { background: #0F1119; border: 1px solid #1A1C28; "
            "  border-radius: 14px; }");
        auto *cl = new QVBoxLayout(card);
        cl->setContentsMargins(20, 16, 20, 18);
        cl->setSpacing(10);

        auto *t = new QLabel(title, card);
        t->setStyleSheet("color: #F0F2F8; font-size: 14px; font-weight: 700; "
                         "background: transparent; border: none;");
        cl->addWidget(t);

        if (!sub.isEmpty())
        {
            auto *s = new QLabel(sub, card);
            s->setWordWrap(true);
            s->setStyleSheet("color: #6E7388; font-size: 11.5px; "
                             "background: transparent; border: none;");
            cl->addWidget(s);
        }

        auto *form = new QVBoxLayout();
        form->setContentsMargins(0, 6, 0, 0);
        form->setSpacing(8);
        cl->addLayout(form);

        bodyLay->addWidget(card);
        return form;
    };

    auto makeRow = [&](QVBoxLayout *form, const QString &label, QWidget *field)
    {
        auto *row = new QHBoxLayout();
        row->setSpacing(10);
        auto *lbl = addFieldLabel(form->parentWidget(), label);
        lbl->setFixedWidth(180);
        row->addWidget(lbl);
        row->addWidget(field, 1);
        form->addLayout(row);
    };

    // ── Card 1: Сэмплинг ──
    {
        auto *form = makeCard(QStringLiteral("Сэмплинг"),
                              QStringLiteral("Параметры генерации. Temperature = 0 → детерминированный режим."));

        m_temperature = new QDoubleSpinBox(this);
        m_temperature->setRange(0.0, 2.0);
        m_temperature->setSingleStep(0.05);
        m_temperature->setDecimals(2);
        m_temperature->setFixedWidth(120);

        m_topK = new QSpinBox(this);
        m_topK->setRange(0, 1000);
        m_topK->setFixedWidth(120);

        m_topP = new QDoubleSpinBox(this);
        m_topP->setRange(0.01, 1.0);
        m_topP->setSingleStep(0.01);
        m_topP->setDecimals(2);
        m_topP->setFixedWidth(120);

        m_minP = new QDoubleSpinBox(this);
        m_minP->setRange(0.0, 1.0);
        m_minP->setSingleStep(0.01);
        m_minP->setDecimals(2);
        m_minP->setFixedWidth(120);

        m_repeatPenalty = new QDoubleSpinBox(this);
        m_repeatPenalty->setRange(0.5, 2.0);
        m_repeatPenalty->setSingleStep(0.01);
        m_repeatPenalty->setDecimals(2);
        m_repeatPenalty->setFixedWidth(120);

        m_repeatLastN = new QSpinBox(this);
        m_repeatLastN->setRange(0, 4096);
        m_repeatLastN->setFixedWidth(120);

        m_maxTokens = new QSpinBox(this);
        m_maxTokens->setRange(1, 8192);
        m_maxTokens->setFixedWidth(120);

        m_seed = new QSpinBox(this);
        m_seed->setRange(-1, 2147483647);
        m_seed->setFixedWidth(140);
        m_seed->setToolTip(QStringLiteral("-1 = случайный seed"));

        auto *fieldStyle =
            "QDoubleSpinBox, QSpinBox { background:#111320; color:#F0F2F8; "
            "  padding:6px 9px; border:1px solid #2E3348; border-radius:8px; "
            "  min-height:20px; selection-background-color:#7C4DFF; }"
            "QDoubleSpinBox:focus, QSpinBox:focus { "
            "  border:1px solid #8B68FF; background:#161426; }";
        for (auto *w : {static_cast<QWidget *>(m_temperature),
                        static_cast<QWidget *>(m_topK),
                        static_cast<QWidget *>(m_topP),
                        static_cast<QWidget *>(m_minP),
                        static_cast<QWidget *>(m_repeatPenalty),
                        static_cast<QWidget *>(m_repeatLastN),
                        static_cast<QWidget *>(m_maxTokens),
                        static_cast<QWidget *>(m_seed)})
        {
            w->setStyleSheet(fieldStyle);
        }

        makeRow(form, QStringLiteral("Temperature"), m_temperature);
        makeRow(form, QStringLiteral("Top-K"), m_topK);
        makeRow(form, QStringLiteral("Top-P"), m_topP);
        makeRow(form, QStringLiteral("Min-P"), m_minP);
        makeRow(form, QStringLiteral("Repeat penalty"), m_repeatPenalty);
        makeRow(form, QStringLiteral("Repeat last N"), m_repeatLastN);
        makeRow(form, QStringLiteral("Max tokens"), m_maxTokens);
        makeRow(form, QStringLiteral("Seed (−1 = random)"), m_seed);
    }

    // ── Card: Интерфейс ──
    {
        auto *form = makeCard(QStringLiteral("Интерфейс"),
                              QStringLiteral("Размер текста в поле ввода и в сообщениях чата."));

        auto *sizeRow = new QHBoxLayout();
        sizeRow->setSpacing(12);

        auto *label = addFieldLabel(this, QStringLiteral("Размер текста"));
        label->setFixedWidth(180);
        sizeRow->addWidget(label);

        m_fontSizeSlider = new QSlider(Qt::Horizontal, this);
        m_fontSizeSlider->setRange(12, 22);
        m_fontSizeSlider->setSingleStep(1);
        m_fontSizeSlider->setFixedWidth(260);
        m_fontSizeSlider->setStyleSheet(
            "QSlider::groove:horizontal { height:4px; background:#2A2E3E; border-radius:2px; }"
            "QSlider::handle:horizontal { background:#7C4DFF; width:14px; height:14px; "
            "  margin:-5px 0; border-radius:7px; }"
            "QSlider::sub-page:horizontal { background:#7C4DFF; border-radius:2px; }");
        sizeRow->addWidget(m_fontSizeSlider);

        m_fontSizeVal = new QLabel(QStringLiteral("15px"), this);
        m_fontSizeVal->setFixedWidth(48);
        m_fontSizeVal->setStyleSheet(
            "color:#C4B5FD; font-size:13px; font-weight:700; "
            "background:transparent; border:none;");
        sizeRow->addWidget(m_fontSizeVal);
        sizeRow->addStretch(1);
        form->addLayout(sizeRow);

        auto *preview = new QLabel(QStringLiteral("Пример текста сообщения"), this);
        preview->setObjectName(QStringLiteral("fontSizePreview"));
        preview->setStyleSheet(
            "color:#E6E8EF; font-size:15px; "
            "background:#111320; border:1px solid #2E3348; "
            "border-radius:8px; padding:12px 16px;");
        form->addWidget(preview);

        connect(m_fontSizeSlider, &QSlider::valueChanged, this,
                [this, preview](int value)
                {
                    m_fontSizeVal->setText(QString::number(value) + QStringLiteral("px"));
                    preview->setStyleSheet(QStringLiteral(
                        "color:#E6E8EF; font-size:%1px; "
                        "background:#111320; border:1px solid #2E3348; "
                        "border-radius:8px; padding:12px 16px;")
                                               .arg(value));
                });
    }

    // ── Card 2: Производительность ──
    {
        auto *form = makeCard(QStringLiteral("Производительность"),
                              QStringLiteral("Потоки CPU, размер контекста, выгрузка слоёв на GPU."));

        m_threads = new QSpinBox(this);
        m_threads->setRange(1, 64);
        m_threads->setFixedWidth(120);

        m_context = new QComboBox(this);
        m_context->addItems({QStringLiteral("2048"), QStringLiteral("4096"),
                             QStringLiteral("8192"), QStringLiteral("16384")});
        m_context->setFixedWidth(140);

        m_gpuLayers = new QSpinBox(this);
        m_gpuLayers->setRange(-1, 999);
        m_gpuLayers->setFixedWidth(120);
        m_gpuLayers->setToolTip(QStringLiteral("-1 = все слои на GPU; 0 = только CPU; N = N слоёв"));

        m_flashAttn = new QCheckBox(QStringLiteral("Flash Attention (экспериментально)"), this);
        m_autoUnload = new QCheckBox(QStringLiteral("Автоматически выгружать предыдущую модель"), this);

        auto *fieldStyle =
            "QSpinBox, QComboBox { background:#111320; color:#F0F2F8; "
            "  padding:6px 9px; border:1px solid #2E3348; border-radius:8px; "
            "  min-height:20px; }"
            "QSpinBox:focus, QComboBox:focus { "
            "  border:1px solid #8B68FF; background:#161426; }";
        m_threads->setStyleSheet(fieldStyle);
        m_context->setStyleSheet(fieldStyle);
        m_gpuLayers->setStyleSheet(fieldStyle);

        auto *chkStyle =
            "QCheckBox { color:#D6DAE8; spacing:10px; padding:4px; font-size:12.5px; "
            "  background: transparent; border: none; }"
            "QCheckBox::indicator { width:16px; height:16px; border-radius:4px; "
            "  background:#2B2F3E; border:1px solid #3A3F52; }"
            "QCheckBox::indicator:checked { background:#7C4DFF; border-color:#7C4DFF; }";
        m_flashAttn->setStyleSheet(chkStyle);
        m_autoUnload->setStyleSheet(chkStyle);

        makeRow(form, QStringLiteral("Потоки CPU"), m_threads);
        makeRow(form, QStringLiteral("Размер контекста"), m_context);
        makeRow(form, QStringLiteral("GPU layers"), m_gpuLayers);

        auto *row1 = new QHBoxLayout();
        row1->addWidget(m_flashAttn);
        row1->addStretch(1);
        form->addLayout(row1);

        auto *row2 = new QHBoxLayout();
        row2->addWidget(m_autoUnload);
        row2->addStretch(1);
        form->addLayout(row2);
    }

    // ── Card 3: Персонализация ──
    {
        auto *form = makeCard(QStringLiteral("Персонализация"),
                              QStringLiteral("Личность, правила и Qwen3 Thinking."));

        m_qwen3Thinking = new QCheckBox(QStringLiteral("Qwen3 Thinking (глубокие рассуждения)"), this);
        m_qwen3Thinking->setToolTip(QStringLiteral(
            "Для Qwen3 моделей 3B+. Включает reasoning (<think>). "
            "Отключение ускоряет ответы, но хуже на сложных задачах."));
        m_qwen3Thinking->setStyleSheet(
            "QCheckBox { color:#D6DAE8; spacing:10px; padding:4px; font-size:12.5px; "
            "  background: transparent; border: none; }"
            "QCheckBox::indicator { width:16px; height:16px; border-radius:4px; "
            "  background:#2B2F3E; border:1px solid #3A3F52; }"
            "QCheckBox::indicator:checked { background:#7C4DFF; border-color:#7C4DFF; }");

        auto *row = new QHBoxLayout();
        row->addWidget(m_qwen3Thinking);
        row->addStretch(1);
        form->addLayout(row);

        auto *personaLbl = addFieldLabel(this, QStringLiteral("Персона (Persona)"));
        form->addWidget(personaLbl);
        m_persona = new QTextEdit(this);
        m_persona->setFixedHeight(70);
        m_persona->setPlaceholderText(QStringLiteral(
            "Например: Ты технический ассистент. Объясняй сложные вещи простым языком."));
        m_persona->setStyleSheet(
            "QTextEdit { background:#111320; color:#F0F2F8; padding:8px; "
            "  border:1px solid #2E3348; border-radius:10px; }"
            "QTextEdit:focus { border:1px solid #8B68FF; background:#161426; }");
        form->addWidget(m_persona);

        auto *rulesLbl = addFieldLabel(this, QStringLiteral("Пользовательские правила"));
        form->addWidget(rulesLbl);
        m_customRules = new QTextEdit(this);
        m_customRules->setFixedHeight(70);
        m_customRules->setPlaceholderText(QStringLiteral(
            "Например: Не переписывай весь проект без необходимости."));
        m_customRules->setStyleSheet(
            "QTextEdit { background:#111320; color:#F0F2F8; padding:8px; "
            "  border: 1px solid #2E3348; border-radius:10px; }"
            "QTextEdit:focus { border:1px solid #8B68FF; background:#161426; }");
        form->addWidget(m_customRules);
    }

    bodyLay->addStretch(1);
    scroll->setWidget(body);
    frameLay->addWidget(scroll, 1);

    // ── Footer ──
    auto *footer = new QWidget(frame);
    footer->setFixedHeight(64);
    footer->setStyleSheet(
        "background: #0D0F18; border: none; "
        "border-bottom-left-radius: 18px; border-bottom-right-radius: 18px;");

    auto *footLay = new QHBoxLayout(footer);
    footLay->setContentsMargins(20, 12, 20, 12);
    footLay->setSpacing(10);

    auto *resetBtn = new QPushButton(QStringLiteral("Сбросить к дефолтам"), footer);
    resetBtn->setCursor(Qt::PointingHandCursor);
    resetBtn->setFixedHeight(38);
    resetBtn->setIcon(QIcon(IconFactory::undoIcon(14, QColor("#C0C4D4"))));
    resetBtn->setIconSize(QSize(14, 14));
    resetBtn->setStyleSheet(
        "QPushButton { background: transparent; color: #C0C4D4; "
        "  border: 1px solid #24283A; border-radius: 10px; "
        "  padding: 0 16px; font-size: 13px; }"
        "QPushButton:hover { background: #1B1E2C; border-color: #30344A; color: #FFFFFF; }");
    connect(resetBtn, &QPushButton::clicked, this, &SettingsDialog::resetToDefaults);
    footLay->addWidget(resetBtn);

    footLay->addStretch(1);

    auto *cancelBtn = new QPushButton(QStringLiteral("Отмена"), footer);
    cancelBtn->setCursor(Qt::PointingHandCursor);
    cancelBtn->setFixedHeight(38);
    cancelBtn->setStyleSheet(
        "QPushButton { background: #1E2132; color: #E6E8EF; "
        "  border: 1px solid #30354A; border-radius: 10px; "
        "  padding: 0 22px; font-size: 13px; font-weight: 600; }"
        "QPushButton:hover { background: #2A2E46; border-color: #6A52B8; color: #FFFFFF; }");
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    footLay->addWidget(cancelBtn);

    auto *saveBtn = new QPushButton(QStringLiteral("Сохранить"), footer);
    saveBtn->setCursor(Qt::PointingHandCursor);
    saveBtn->setFixedHeight(38);
    saveBtn->setIcon(QIcon(IconFactory::checkIcon(14, Qt::white)));
    saveBtn->setIconSize(QSize(14, 14));
    saveBtn->setStyleSheet(
        "QPushButton { background: #7C4DFF; color: white; "
        "  border: none; border-radius: 10px; padding: 0 22px; "
        "  font-size: 13px; font-weight: 700; }"
        "QPushButton:hover { background: #9066FF; }"
        "QPushButton:pressed { background: #6438DF; }");
    connect(saveBtn, &QPushButton::clicked, this, [this]()
            {
        saveToSettings();
        accept(); });
    footLay->addWidget(saveBtn);

    frameLay->addWidget(footer);

    loadFromSettings();

    if (parent)
    {
        const QPoint center = parent->mapToGlobal(parent->rect().center());
        move(center - QPoint(width() / 2, height() / 2));
    }
}

void SettingsDialog::setCurrentModel(const QString &modelPath)
{
    m_modelPath = modelPath;
    loadFromSettings();
}

void SettingsDialog::loadFromSettings()
{
    QSettings s(QStringLiteral("SkvizyGPT"), QStringLiteral("SkvizyGPT"));

    // Sampler — из профиля текущей модели (если есть), иначе дефолт по размеру
    NativeSamplerSettings sampler;
    if (!m_modelPath.isEmpty())
    {
        const QString key = QFileInfo(m_modelPath).fileName();
        const QString prefix = QStringLiteral("sampler/profile/%1/").arg(key);
        if (s.contains(prefix + QStringLiteral("temperature")))
        {
            sampler.temperature = s.value(prefix + QStringLiteral("temperature"), 0.7).toFloat();
            sampler.topK = s.value(prefix + QStringLiteral("topK"), 40).toInt();
            sampler.topP = s.value(prefix + QStringLiteral("topP"), 0.90).toFloat();
            sampler.minP = s.value(prefix + QStringLiteral("minP"), 0.05).toFloat();
            sampler.repeatPenalty = s.value(prefix + QStringLiteral("repeatPenalty"), 1.10).toFloat();
            sampler.repeatLastN = s.value(prefix + QStringLiteral("repeatLastN"), 64).toInt();
            sampler.frequencyPenalty = s.value(prefix + QStringLiteral("frequencyPenalty"), 0.0).toFloat();
            sampler.presencePenalty = s.value(prefix + QStringLiteral("presencePenalty"), 0.0).toFloat();
            sampler.maxTokens = s.value(prefix + QStringLiteral("maxTokens"), 1024).toInt();
            sampler.seed = s.value(prefix + QStringLiteral("seed"), 0xFFFFFFFFu).toUInt();
        }
        else
        {
            sampler = defaultSamplerForSize(modelSizeFromName(m_modelPath));
        }
    }
    else
    {
        sampler.temperature = s.value(QStringLiteral("generation/temperature"), 0.7).toFloat();
        sampler.maxTokens = s.value(QStringLiteral("sampler/maxTokens"), 1024).toInt();
        sampler.topK = s.value(QStringLiteral("sampler/topK"), 40).toInt();
        sampler.topP = s.value(QStringLiteral("sampler/topP"), 0.90).toFloat();
        sampler.minP = s.value(QStringLiteral("sampler/minP"), 0.05).toFloat();
        sampler.repeatPenalty = s.value(QStringLiteral("sampler/repeatPenalty"), 1.10).toFloat();
        sampler.repeatLastN = s.value(QStringLiteral("sampler/repeatLastN"), 64).toInt();
        sampler.frequencyPenalty = s.value(QStringLiteral("sampler/frequencyPenalty"), 0.0).toFloat();
        sampler.presencePenalty = s.value(QStringLiteral("sampler/presencePenalty"), 0.0).toFloat();
        sampler.seed = s.value(QStringLiteral("sampler/seed"), 0xFFFFFFFFu).toUInt();
    }

    m_temperature->setValue(sampler.temperature);
    m_topK->setValue(sampler.topK);
    m_topP->setValue(sampler.topP);
    m_minP->setValue(sampler.minP);
    m_repeatPenalty->setValue(sampler.repeatPenalty);
    m_repeatLastN->setValue(sampler.repeatLastN);
    m_maxTokens->setValue(sampler.maxTokens);
    m_seed->setValue(sampler.seed == 0xFFFFFFFFu ? -1 : static_cast<int>(sampler.seed));

    m_fontSizeSlider->setValue(qBound(12, s.value(QStringLiteral("ui/fontSize"), 15).toInt(), 22));

    m_threads->setValue(s.value(QStringLiteral("generation/cpuThreads"), 6).toInt());
    const int ctx = s.value(QStringLiteral("generation/contextSize"), 4096).toInt();
    const int ctxIdx = m_context->findText(QString::number(ctx));
    if (ctxIdx >= 0)
        m_context->setCurrentIndex(ctxIdx);
    m_gpuLayers->setValue(s.value(QStringLiteral("native/gpuLayers"), 6).toInt());
    m_flashAttn->setChecked(s.value(QStringLiteral("native/flashAttn"), false).toBool());
    m_autoUnload->setChecked(s.value(QStringLiteral("models/autoUnload"), true).toBool());

    m_qwen3Thinking->setChecked(s.value(QStringLiteral("assistant/qwen3Thinking"), true).toBool());
    m_persona->setPlainText(s.value(QStringLiteral("assistant/persona"), QString()).toString());
    m_customRules->setPlainText(s.value(QStringLiteral("assistant/customRules"), QString()).toString());
}

void SettingsDialog::resetToDefaults()
{
    const double sizeB = m_modelPath.isEmpty() ? 0.0 : modelSizeFromName(m_modelPath);
    const NativeSamplerSettings def = defaultSamplerForSize(sizeB);

    m_temperature->setValue(def.temperature);
    m_topK->setValue(def.topK);
    m_topP->setValue(def.topP);
    m_minP->setValue(def.minP);
    m_repeatPenalty->setValue(def.repeatPenalty);
    m_repeatLastN->setValue(def.repeatLastN);
    m_maxTokens->setValue(def.maxTokens);
    m_seed->setValue(-1);

    m_fontSizeSlider->setValue(15);

    m_threads->setValue(6);
    const int ctxIdx = m_context->findText(QStringLiteral("4096"));
    if (ctxIdx >= 0)
        m_context->setCurrentIndex(ctxIdx);
    m_gpuLayers->setValue(6);
    m_flashAttn->setChecked(false);
    m_autoUnload->setChecked(true);

    m_qwen3Thinking->setChecked(true);
    m_persona->clear();
    m_customRules->clear();
}

void SettingsDialog::saveToSettings()
{
    QSettings s(QStringLiteral("SkvizyGPT"), QStringLiteral("SkvizyGPT"));

    // Sampler — в профиль модели (если модель есть), иначе глобально
    const auto saveSampler = [&](const QString &prefix)
    {
        s.setValue(prefix + QStringLiteral("temperature"), m_temperature->value());
        s.setValue(prefix + QStringLiteral("topK"), m_topK->value());
        s.setValue(prefix + QStringLiteral("topP"), m_topP->value());
        s.setValue(prefix + QStringLiteral("minP"), m_minP->value());
        s.setValue(prefix + QStringLiteral("repeatPenalty"), m_repeatPenalty->value());
        s.setValue(prefix + QStringLiteral("repeatLastN"), m_repeatLastN->value());
        s.setValue(prefix + QStringLiteral("maxTokens"), m_maxTokens->value());
        const int sv = m_seed->value();
        s.setValue(prefix + QStringLiteral("seed"),
                   sv < 0 ? QVariant::fromValue<uint>(0xFFFFFFFFu)
                          : QVariant::fromValue<uint>(static_cast<uint32_t>(sv)));
    };

    if (!m_modelPath.isEmpty())
    {
        const QString key = QFileInfo(m_modelPath).fileName();
        saveSampler(QStringLiteral("sampler/profile/%1/").arg(key));
    }
    else
    {
        saveSampler(QStringLiteral("sampler/"));
        s.setValue(QStringLiteral("generation/temperature"), m_temperature->value());
    }

    s.setValue(QStringLiteral("ui/fontSize"), m_fontSizeSlider->value());

    s.setValue(QStringLiteral("generation/cpuThreads"), m_threads->value());
    s.setValue(QStringLiteral("generation/contextSize"), m_context->currentText().toInt());
    s.setValue(QStringLiteral("native/gpuLayers"), m_gpuLayers->value());
    s.setValue(QStringLiteral("native/flashAttn"), m_flashAttn->isChecked());
    s.setValue(QStringLiteral("models/autoUnload"), m_autoUnload->isChecked());

    s.setValue(QStringLiteral("assistant/qwen3Thinking"), m_qwen3Thinking->isChecked());
    s.setValue(QStringLiteral("assistant/persona"), m_persona->toPlainText().trimmed());
    s.setValue(QStringLiteral("assistant/customRules"), m_customRules->toPlainText().trimmed());

    s.sync();
}
