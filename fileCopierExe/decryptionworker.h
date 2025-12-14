#pragma once

#include <QObject>
#include <QString>

// 提前声明 IDispatch
struct IDispatch;

class DecryptionWorker : public QObject
{
    Q_OBJECT

public:
    explicit DecryptionWorker(QObject* parent = nullptr);

public slots:
    // 入口函数
    void processFiles(const QString& sourceDir, const QString& destDir);

signals:
    void logMessage(const QString& message);
    void finished();
    void errorOccurred(const QString& error);

private:
    // [核心修改] 递归处理目录，带过滤功能
    void processDirectoryRecursively(
        IDispatch* pDTE,
        IDispatch* pItemOperations,
        const QString& currentSourceDir,
        const QString& currentDestDir
    );

    // 单文件处理
    bool processSingleEncryptedFile(
        IDispatch* pDTE,
        IDispatch* pItemOperations,
        const QString& sourceFile,
        const QString& destFile
    );

    // [新增] 判断是否为垃圾目录
    bool isIgnoredDir(const QString& dirName);
};