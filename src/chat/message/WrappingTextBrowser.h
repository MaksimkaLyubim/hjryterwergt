#pragma once
#include <QTextBrowser>
#include <QResizeEvent>
#include <QShowEvent>

class WrappingTextBrowser : public QTextBrowser
{
public:
    explicit WrappingTextBrowser(QWidget *parent = nullptr);

    void setRichText(const QString &html);
    void setMaxContentWidth(int maxW);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void resizeEvent(QResizeEvent *event) override;
    void showEvent(QShowEvent *event) override;

private:
    void recomputeSize();

    int m_targetW = 40;
    int m_targetH = 20;
    int m_maxContentWidth = 760;
    QString m_lastHtml;
};
