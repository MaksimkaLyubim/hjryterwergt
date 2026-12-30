#include "util/ImageEditor.h"
#include "util/IconFactory.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QSlider>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>
#include <QPen>
#include <QBrush>

ImageCanvas::ImageCanvas(const QImage &source, QWidget *parent)
    : QWidget(parent), m_source(source)
{
    setMinimumSize(640, 460);
    setMouseTracking(true);
    setCursor(Qt::CrossCursor);
    setStyleSheet("background:#0B0C10;");
}

QRectF ImageCanvas::fitRect() const
{
    if (m_source.isNull())
        return QRectF();
    QRectF r = rect().adjusted(18, 18, -18, -18);
    if (r.width() <= 0 || r.height() <= 0)
        return QRectF();

    QSizeF sz = m_source.size();
    sz.scale(r.size(), Qt::KeepAspectRatio);
    QPointF topLeft(r.center().x() - sz.width() / 2.0,
                    r.center().y() - sz.height() / 2.0);
    return QRectF(topLeft, sz);
}

QPointF ImageCanvas::mapToSource(const QPointF &widgetPos) const
{
    QRectF target = fitRect();
    if (target.width() <= 0 || target.height() <= 0)
        return QPointF();
    double sx = (widgetPos.x() - target.x()) / target.width() * m_source.width();
    double sy = (widgetPos.y() - target.y()) / target.height() * m_source.height();
    return QPointF(qBound(0.0, sx, double(m_source.width())),
                   qBound(0.0, sy, double(m_source.height())));
}

void ImageCanvas::drawOp(QPainter &p, const DrawOp &op, const QRectF &target) const
{
    if (op.pts.isEmpty())
        return;

    const double scaleX = target.width() / qMax(1, m_source.width());
    const double scaleY = target.height() / qMax(1, m_source.height());
    const double scale = (scaleX + scaleY) * 0.5;

    QColor c = op.color;
    if (op.tool == Highlighter)
        c.setAlpha(110);

    QPen pen(c, qMax(1.0, op.width * scale), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);

    auto mapPt = [&](const QPointF &srcPt)
    {
        return QPointF(target.x() + srcPt.x() * scaleX,
                       target.y() + srcPt.y() * scaleY);
    };

    if (op.tool == Pen || op.tool == Highlighter)
    {
        if (op.pts.size() == 1)
        {
            p.drawPoint(mapPt(op.pts.first()));
        }
        else
        {
            QPainterPath path;
            path.moveTo(mapPt(op.pts.first()));
            for (int i = 1; i < op.pts.size(); ++i)
            {
                path.lineTo(mapPt(op.pts[i]));
            }
            p.drawPath(path);
        }
    }
    else if (op.tool == Line)
    {
        p.drawLine(mapPt(op.pts.first()), mapPt(op.pts.last()));
    }
    else if (op.tool == Rect)
    {
        QRectF r = QRectF(mapPt(op.pts.first()), mapPt(op.pts.last())).normalized();
        p.drawRoundedRect(r, 4.0, 4.0);
    }
    else if (op.tool == Ellipse)
    {
        QRectF r = QRectF(mapPt(op.pts.first()), mapPt(op.pts.last())).normalized();
        p.drawEllipse(r);
    }
}

void ImageCanvas::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    QRectF target = fitRect();
    if (target.isEmpty())
        return;

    // Лёгкая подложка и рамка вокруг изображения
    p.fillRect(rect(), QColor("#0B0C10"));
    p.setPen(QPen(QColor("#252938"), 1.0));
    p.setBrush(QColor("#14161F"));
    p.drawRoundedRect(target.adjusted(-4, -4, 4, 4), 6, 6);

    p.drawImage(target, m_source);

    for (const auto &op : m_ops)
    {
        drawOp(p, op, target);
    }
    if (m_drawing)
    {
        drawOp(p, m_current, target);
    }
}

void ImageCanvas::mousePressEvent(QMouseEvent *e)
{
    if (e->button() != Qt::LeftButton)
        return;
    m_drawing = true;
    m_current = DrawOp();
    m_current.tool = m_tool;
    m_current.color = m_color;
    m_current.width = m_brushSize;
    QPointF pt = mapToSource(e->position());
    m_current.pts.append(pt);
    m_current.pts.append(pt);
    update();
}

void ImageCanvas::mouseMoveEvent(QMouseEvent *e)
{
    if (!m_drawing)
        return;
    QPointF pt = mapToSource(e->position());
    if (m_current.tool == Pen || m_current.tool == Highlighter)
    {
        m_current.pts.append(pt);
    }
    else
    {
        if (m_current.pts.size() < 2)
            m_current.pts.append(pt);
        else
            m_current.pts.last() = pt;
    }
    update();
}

void ImageCanvas::mouseReleaseEvent(QMouseEvent *e)
{
    if (e->button() != Qt::LeftButton || !m_drawing)
        return;
    m_drawing = false;
    if (!m_current.pts.isEmpty())
    {
        m_ops.append(m_current);
    }
    m_current = DrawOp();
    update();
}

void ImageCanvas::undo()
{
    if (!m_ops.isEmpty())
    {
        m_ops.removeLast();
        update();
    }
}

void ImageCanvas::clearAll()
{
    m_ops.clear();
    update();
}

QImage ImageCanvas::renderResult() const
{
    if (m_source.isNull())
        return m_source;
    QImage out = m_source.convertToFormat(QImage::Format_ARGB32);
    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing, true);

    QRectF fullRect(0, 0, out.width(), out.height());
    for (const auto &op : m_ops)
    {
        // Масштаб 1:1 в координатах исходного изображения
        QColor c = op.color;
        if (op.tool == Highlighter)
            c.setAlpha(110);

        QPen pen(c, qMax(1.0, double(op.width)), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);

        if (op.tool == Pen || op.tool == Highlighter)
        {
            if (op.pts.size() == 1)
                p.drawPoint(op.pts.first());
            else
            {
                QPainterPath path;
                path.moveTo(op.pts.first());
                for (int i = 1; i < op.pts.size(); ++i)
                    path.lineTo(op.pts[i]);
                p.drawPath(path);
            }
        }
        else if (op.tool == Line)
        {
            p.drawLine(op.pts.first(), op.pts.last());
        }
        else if (op.tool == Rect)
        {
            QRectF r = QRectF(op.pts.first(), op.pts.last()).normalized();
            p.drawRoundedRect(r, 4.0, 4.0);
        }
        else if (op.tool == Ellipse)
        {
            QRectF r = QRectF(op.pts.first(), op.pts.last()).normalized();
            p.drawEllipse(r);
        }
    }
    p.end();
    return out;
}

// ================== ImageEditorDialog ==================
ImageEditorDialog::ImageEditorDialog(const QImage &source, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle("Редактор изображения");
    resize(880, 620);
    setStyleSheet("QDialog { background:#0E1015; color:#E6E8EF; } QLabel { color:#E6E8EF; }");

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(10);

    // Верхняя панель инструментов
    auto *toolbar = new QHBoxLayout();
    toolbar->setSpacing(6);

    auto makeToolBtn = [&](const QString &text, ImageCanvas::Tool tool, bool checked = false)
    {
        auto *btn = new QPushButton(text);
        btn->setCheckable(true);
        btn->setChecked(checked);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setStyleSheet(
            "QPushButton { background:#181A22; color:#E6E8EF; border:1px solid #2B3042; "
            "border-radius:8px; padding:6px 10px; font-size:12px; }"
            "QPushButton:hover { background:#212534; }"
            "QPushButton:checked { background:#7C4DFF; border-color:#7C4DFF; color:white; }");
        connect(btn, &QPushButton::clicked, this, [this, tool, btn]()
                {
            m_canvas->setTool(tool);
            // Снимаем галочки с остальных кнопок в этой группе
            for (auto* other : findChildren<QPushButton*>()) {
                if (other != btn && other->isCheckable() &&
                    (other->text() == "Кисть" || other->text() == "Линия" ||
                     other->text() == "Рамка" || other->text() == "Овал" ||
                     other->text() == "Маркер")) {
                    other->setChecked(false);
                }
            }
            btn->setChecked(true); });
        return btn;
    };

    m_canvas = new ImageCanvas(source);

    toolbar->addWidget(makeToolBtn("Кисть", ImageCanvas::Pen, true));
    toolbar->addWidget(makeToolBtn("Линия", ImageCanvas::Line));
    toolbar->addWidget(makeToolBtn("Рамка", ImageCanvas::Rect));
    toolbar->addWidget(makeToolBtn("Овал", ImageCanvas::Ellipse));
    toolbar->addWidget(makeToolBtn("Маркер", ImageCanvas::Highlighter));

    toolbar->addSpacing(10);

    // Цвета
    const QList<QColor> colors = {
        QColor("#EF4444"), QColor("#FACC15"), QColor("#22C55E"),
        QColor("#3B82F6"), QColor("#A855F7"), QColor("#FFFFFF")};
    for (const QColor &c : colors)
    {
        auto *cBtn = new QPushButton();
        cBtn->setFixedSize(24, 24);
        cBtn->setCursor(Qt::PointingHandCursor);
        cBtn->setStyleSheet(
            QString("QPushButton { background:%1; border:2px solid #2B3042; border-radius:12px; }"
                    "QPushButton:hover { border:2px solid #FFFFFF; }")
                .arg(c.name()));
        connect(cBtn, &QPushButton::clicked, this, [this, c]()
                { m_canvas->setColor(c); });
        toolbar->addWidget(cBtn);
    }

    toolbar->addSpacing(10);

    auto *sizeLbl = new QLabel("Толщина:");
    toolbar->addWidget(sizeLbl);
    auto *slider = new QSlider(Qt::Horizontal);
    slider->setRange(2, 18);
    slider->setValue(5);
    slider->setFixedWidth(90);
    connect(slider, &QSlider::valueChanged, this, [this](int v)
            { m_canvas->setBrushSize(v); });
    toolbar->addWidget(slider);

    toolbar->addStretch();

    auto *undoBtn = new QPushButton();
    undoBtn->setIcon(QIcon(IconFactory::undoIcon(16)));
    undoBtn->setToolTip("Отменить");
    undoBtn->setCursor(Qt::PointingHandCursor);
    undoBtn->setStyleSheet("QPushButton { background:#181A22; border:1px solid #2B3042; border-radius:8px; padding:6px 10px; }"
                           "QPushButton:hover { background:#212534; }");
    connect(undoBtn, &QPushButton::clicked, this, [this]()
            { m_canvas->undo(); });
    toolbar->addWidget(undoBtn);

    auto *clearBtn = new QPushButton();
    clearBtn->setIcon(QIcon(IconFactory::trashIcon(16)));
    clearBtn->setToolTip("Очистить всё");
    clearBtn->setCursor(Qt::PointingHandCursor);
    clearBtn->setStyleSheet("QPushButton { background:#181A22; border:1px solid #2B3042; border-radius:8px; padding:6px 10px; }"
                            "QPushButton:hover { background:#212534; }");
    connect(clearBtn, &QPushButton::clicked, this, [this]()
            { m_canvas->clearAll(); });
    toolbar->addWidget(clearBtn);

    root->addLayout(toolbar);
    root->addWidget(m_canvas, 1);

    // Нижняя панель
    auto *bottom = new QHBoxLayout();
    bottom->addStretch();

    auto *cancelBtn = new QPushButton("Отмена");
    cancelBtn->setStyleSheet(
        "QPushButton { background:#1C1F2B; color:#E6E8EF; border:1px solid #2B3042; "
        "border-radius:10px; padding:8px 18px; }"
        "QPushButton:hover { background:#252A3A; }");
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);

    auto *applyBtn = new QPushButton("Применить");
    applyBtn->setStyleSheet(
        "QPushButton { background:#7C4DFF; color:white; border:none; "
        "border-radius:10px; padding:8px 22px; font-weight:bold; }"
        "QPushButton:hover { background:#9066FF; }");
    connect(applyBtn, &QPushButton::clicked, this, [this]()
            {
        m_result = m_canvas->renderResult();
        accept(); });

    bottom->addWidget(cancelBtn);
    bottom->addWidget(applyBtn);
    root->addLayout(bottom);
}

QImage ImageEditorDialog::editedImage() const
{
    return m_result;
}
