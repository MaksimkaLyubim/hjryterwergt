#pragma once
#include <QFrame>
#include <QColor>

class RoundedPopupFrame : public QFrame
{
public:
    explicit RoundedPopupFrame(QWidget *parent,
                               int radius = 14,
                               const QColor &bg = QColor("#131521"),
                               const QColor &border = QColor("#2C3046"));

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    int m_radius;
    QColor m_bg;
    QColor m_border;
};
