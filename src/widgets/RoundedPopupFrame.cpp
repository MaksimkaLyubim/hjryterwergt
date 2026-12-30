#include "RoundedPopupFrame.h"
#include <QPainter>
#include <QPainterPath>

RoundedPopupFrame::RoundedPopupFrame(QWidget *parent, int radius,
                                     const QColor &bg, const QColor &border)
    : QFrame(parent),
      m_radius(radius), m_bg(bg), m_border(border)
{
    setAttribute(Qt::WA_StyledBackground, true);
    setAttribute(Qt::WA_TransparentForMouseEvents, false);

    // CRITICAL: do NOT call setWindowFlags(...).
    // Qt::FramelessWindowHint would promote this child widget to a top-level
    // window. On Windows the HWND is created and briefly shown at the
    // default position (~50×50 px, screen center) BEFORE setGeometry()
    // moves it into place — that is the "model-list flicker" bug.
    // As a plain child widget (parent is already passed to QFrame), it
    // renders immediately in the parent's coordinate space — no HWND,
    // no flicker.
    hide();
}

void RoundedPopupFrame::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    p.setCompositionMode(QPainter::CompositionMode_Source);
    p.fillRect(rect(), Qt::transparent);
    p.setCompositionMode(QPainter::CompositionMode_SourceOver);

    const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    QPainterPath path;
    path.addRoundedRect(r, m_radius, m_radius);
    p.fillPath(path, m_bg);
    p.setPen(QPen(m_border, 1.0));
    p.setBrush(Qt::NoBrush);
    p.drawPath(path);
}
