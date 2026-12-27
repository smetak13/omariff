#pragma once

#include <QObject>
#include <QString>

class FilePicker : public QObject {
    Q_OBJECT

public:
    explicit FilePicker(QObject *parent = nullptr)
        : QObject(parent) {}

    virtual void openGuitarProFile() = 0;

signals:
    void fileSelected(const QString &filePath);
    void cancelled();
    void failed(const QString &error);
};
