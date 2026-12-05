// QML-контекст Session: действия кнопок меню (см. docs/hypr-menu.md).
#pragma once
#include <QObject>

class Session : public QObject {
    Q_OBJECT
public:
    explicit Session(QObject* parent = nullptr);

public slots:
    // выйти из Hyprland: лаунчерный скрипт поймает TERM и вернёт Android
    Q_INVOKABLE void exitToAndroid();
    Q_INVOKABLE void reboot();
    Q_INVOKABLE void powerOff();
};
