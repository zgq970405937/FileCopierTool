#ifndef FILECOPIEREXE_H
#define FILECOPIEREXE_H

#include <QMainWindow>
#include <QThread> // <-- 添加这一行

namespace Ui {
	class fileCopierExe;
}

class fileCopierExe : public QMainWindow
{
	Q_OBJECT

public:
	explicit fileCopierExe(QWidget *parent = nullptr);
	~fileCopierExe();

private slots:
	void on_selectSourceButton_clicked();
	void on_selectDestButton_clicked();
	void on_startButton_clicked();

	// 新增一个槽，用于处理后台线程发来的错误
	void handleWorkerError(const QString& error);

	// 新增一个槽，用于在处理完成后恢复界面
	void onProcessingFinished();

public: // 将 log 函数改为 public，以便在其他地方调用
	void log(const QString &message);

private:
	Ui::fileCopierExe *ui;
	QThread* m_workerThread; // <-- 添加线程成员指针
};

#endif // FILECOPIEREXE_H