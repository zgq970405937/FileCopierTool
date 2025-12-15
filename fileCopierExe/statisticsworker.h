#pragma once
#include <QObject>
#include <QMap>

struct FileStats {
    int lines = 0;
    int codeLines = 0;
    int commentLines = 0;
    int blankLines = 0;
};

class StatisticsWorker : public QObject {
    Q_OBJECT
public:
    explicit StatisticsWorker(QObject* parent = nullptr) : QObject(parent) {}

public slots:
    void process(const QString& sourceDir);

signals:
    void logMessage(const QString& msg);
    // 发送统计结果回主界面显示
    void statsFinished(int totalFiles, int totalLines, int totalCode);
    void finished();
    void errorOccurred(const QString& err);
};