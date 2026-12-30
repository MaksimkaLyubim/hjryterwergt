#pragma once
#include <QDialog>
class QRadioButton;
class AISetupDialog final : public QDialog {
    Q_OBJECT
public:
    enum Backend { Native = 0, Ollama = 1 };
    explicit AISetupDialog(QWidget *parent=nullptr);
    Backend selectedBackend() const;
private:
    QRadioButton *m_native=nullptr, *m_ollama=nullptr;
};
