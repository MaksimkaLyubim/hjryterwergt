#pragma once
#include <QPlainTextEdit>
#include <QImage>
#include <QStringList>
#include <functional>

class QPaintEvent;

class Composer : public QPlainTextEdit
{
public:
    std::function<void()> onSend;
    std::function<void()> onTextChanged;
    std::function<void(const QImage &)> onImagePasted;
    std::function<void(const QStringList &)> onFilesPasted;

    explicit Composer(QWidget *parent = nullptr);

    // Публичный — ChatPage вызывает после clear()/setPlainText()
    void updateHeight();

protected:
    void keyPressEvent(QKeyEvent *e) override;
    void resizeEvent(QResizeEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;
    void paintEvent(QPaintEvent *e) override;
    bool canInsertFromMimeData(const QMimeData *source) const override;
    void insertFromMimeData(const QMimeData *source) override;

private:
    void updateFade();
    void applyDocumentFormatting();

    bool m_fadeEnabled = false;
    bool m_inHeightUpdate = false;
    bool m_formatting = false;
};
