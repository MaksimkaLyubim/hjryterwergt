#pragma once
#include <QObject>
#include <QEvent>

class AppContextMenuFilter : public QObject
{
public:
    explicit AppContextMenuFilter(QObject *parent = nullptr);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
};
