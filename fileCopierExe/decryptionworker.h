#ifndef DECRYPTIONWORKER_H
#define DECRYPTIONWORKER_H

#include <QObject>
#include <QString>
#include <filesystem> // 包含 a a a a头文件

// 提前声明 IDispatch，避免在头文件中包含重量级的 windows.h
struct IDispatch;

class DecryptionWorker : public QObject
{
	Q_OBJECT

public:
	explicit DecryptionWorker(QObject *parent = nullptr);

public slots:
	void processFiles(const QString& sourceDir, const QString& destDir);

signals:
	void logMessage(const QString& message);
	void finished();
	void errorOccurred(const QString& error);

private:
	// [新增] 私有辅助函数，专门用于处理单个加密文件
	bool processSingleEncryptedFile(
		IDispatch* pDTE,
		IDispatch* pItemOperations,
		const std::filesystem::path& sourceFile,
		const std::filesystem::path& destFile
	);
};

#endif // DECRYPTIONWORKER_H