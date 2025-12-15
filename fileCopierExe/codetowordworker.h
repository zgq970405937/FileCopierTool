#ifndef CODETOWORDWORKER_H
#define CODETOWORDWORKER_H

#include <QObject>
#include <QString>
#include <QDir>
#include <QStringList>

class CodeToWordWorker : public QObject
{
    Q_OBJECT
public:
    explicit CodeToWordWorker(QObject* parent = nullptr);

public slots:
    // 执行生成的主要函数
    void process(const QStringList& projectDirs, const QString& savePath);

signals:
    void logMessage(const QString& message);
    void finished();
    void errorOccurred(const QString& error);

private:
    // 递归生成目录树字符串
    void generateTreeStructure(const QDir& dir, QString& result, int level);
    // 递归遍历文件并写入内容
    void writeCodeContent(const QDir& dir, void* pSelection);
    // 判断是否是需要处理的代码文件
    bool isTargetFile(const QString& fileName);
    // 判断是否是需要忽略的文件夹
    bool isIgnoreDir(const QString& dirName);
};

#endif // CODETOWORDWORKER_H