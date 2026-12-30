#include "dialogs/AISetupDialog.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QRadioButton>
#include <QPushButton>
#include <QFrame>

AISetupDialog::AISetupDialog(QWidget *parent) : QDialog(parent) {
    setWindowTitle("Первоначальная настройка SkvizyGPT"); setModal(true); setMinimumWidth(480);
    setStyleSheet("QDialog{background:#10121A;color:#E6E8EF;} QLabel{color:#E6E8EF;} QRadioButton{color:#E6E8EF;font-size:14px;spacing:10px;} QPushButton{background:#7C4DFF;color:white;border:0;border-radius:8px;padding:10px 20px;font-weight:600;} QPushButton:hover{background:#9066FF;}");
    auto *root=new QVBoxLayout(this); root->setContentsMargins(26,24,26,24); root->setSpacing(14);
    auto *title=new QLabel("Добро пожаловать в SkvizyGPT"); title->setStyleSheet("font-size:20px;font-weight:700;"); root->addWidget(title);
    root->addWidget(new QLabel("Выберите способ работы с локальным ИИ. Настройку можно изменить позже."));
    auto makeCard=[&](const QString &heading,const QString &desc,QRadioButton **out,bool checked){
        auto *card=new QFrame; card->setStyleSheet("QFrame{background:#191C28;border:1px solid #30364A;border-radius:12px;}");
        auto *l=new QVBoxLayout(card); l->setContentsMargins(16,12,16,12); auto *r=new QRadioButton(heading); r->setChecked(checked); *out=r;
        auto *d=new QLabel(desc); d->setWordWrap(true); d->setStyleSheet("color:#A8AEC0;font-size:12px;border:0;"); l->addWidget(r); l->addWidget(d); root->addWidget(card);
        connect(r,&QRadioButton::toggled,this,[this,r](bool on){if(on){ if(r==m_native)m_ollama->setChecked(false); else m_native->setChecked(false); }});
    };
    makeCard("Встроенный движок (рекомендуется)","Запуск локальных GGUF-моделей прямо внутри приложения. Отдельный сервер не требуется.",&m_native,true);
    makeCard("Подключить внешний локальный сервис", "Подключение к уже установленному локальному сервису через API.",&m_ollama,false);
    auto *buttons=new QHBoxLayout; buttons->addStretch(); auto *go=new QPushButton("Продолжить"); buttons->addWidget(go); root->addLayout(buttons);
    connect(go,&QPushButton::clicked,this,&QDialog::accept);
}
AISetupDialog::Backend AISetupDialog::selectedBackend() const { return m_ollama->isChecked()?Ollama:Native; }
