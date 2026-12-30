#pragma once
#include <QDialog>
#include <QImage>
#include <QWidget>
#include <QVector>
#include <QPointF>
#include <QColor>

class ImageCanvas : public QWidget
{
public:
    enum Tool
    {
        Pen,
        Line,
        Rect,
        Ellipse,
        Highlighter
    };

    struct DrawOp
    {
        Tool tool = Pen;
        QColor color = QColor("#EF4444");
        int width = 4;
        QVector<QPointF> pts;
    };

    explicit ImageCanvas(const QImage &source, QWidget *parent = nullptr);

    void setTool(Tool t) { m_tool = t; }
    void setColor(const QColor &c) { m_color = c; }
    void setBrushSize(int w) { m_brushSize = w; }
    void undo();
    void clearAll();
    QImage renderResult() const;

protected:
    void paintEvent(QPaintEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;

private:
    QRectF fitRect() const;
    QPointF mapToSource(const QPointF &widgetPos) const;
    void drawOp(QPainter &p, const DrawOp &op, const QRectF &target) const;

    QImage m_source;
    QVector<DrawOp> m_ops;
    DrawOp m_current;
    bool m_drawing = false;

    Tool m_tool = Pen;
    QColor m_color = QColor("#EF4444");
    int m_brushSize = 4;
};

class ImageEditorDialog : public QDialog
{
public:
    explicit ImageEditorDialog(const QImage &source, QWidget *parent = nullptr);
    QImage editedImage() const;

private:
    ImageCanvas *m_canvas = nullptr;
    QImage m_result;
};
