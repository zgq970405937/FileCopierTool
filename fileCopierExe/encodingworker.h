#pragma once
#include <QObject>
#include <QString>

class EncodingWorker : public QObject {
    Q_OBJECT
public:
    explicit EncodingWorker(QObject* parent = nullptr) : QObject(parent) {}

public slots:
    // vcxprojPath: 项目文件路径，我们将解析它所在的目录
    void convertProjectToUtf8Bom(const QString& vcxprojPath);

signals:
    void logMessage(const QString& msg);
    void finished();
};