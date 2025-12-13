#include "fileCopierExe.h"
#include "ui_fileCopierExe.h"
#include "decryptionworker.h" // <-- 包含我们的新工作类
#include <QFileDialog>
#include <QMessageBox>
#include <QDir>

// 构造函数：初始化线程指针
fileCopierExe::fileCopierExe(QWidget *parent)
	: QMainWindow(parent)
	, ui(new Ui::fileCopierExe)
	, m_workerThread(nullptr) // <-- 初始化为空指针
{
	ui->setupUi(this);
	this->setWindowTitle(QString::fromLocal8Bit("文件处理工具"));
}

fileCopierExe::~fileCopierExe()
{
	// 确保程序退出时，线程能被安全地终止
	if (m_workerThread) {
		// 如果线程还在运行，请求退出并等待
		if (m_workerThread->isRunning()) {
			m_workerThread->quit();
			m_workerThread->wait();
		}
		delete m_workerThread;
		m_workerThread = nullptr;
	}
	delete ui;
}

void fileCopierExe::log(const QString &message)
{
	ui->logTextEdit->append(message);
}

// “选择源文件夹” 和 “选择目标文件夹” 的槽函数保持不变...
void fileCopierExe::on_selectSourceButton_clicked()
{
	QString dir = QFileDialog::getExistingDirectory(this, QString::fromLocal8Bit("选择源文件夹"), "",
		QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);
	if (!dir.isEmpty()) {
		ui->sourcePathLineEdit->setText(QDir::toNativeSeparators(dir));
		log(QString::fromLocal8Bit("已选择源文件夹: ") + dir);
	}
}

void fileCopierExe::on_selectDestButton_clicked()
{
	QString dir = QFileDialog::getExistingDirectory(this, QString::fromLocal8Bit("选择目标文件夹"), "",QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);
	if (!dir.isEmpty()) {
		ui->destPathLineEdit->setText(QDir::toNativeSeparators(dir));
		log(QString::fromLocal8Bit("已选择目标文件夹: ") + dir);
	}
}

// “开始处理”按钮的槽函数 - **完全重写**
void fileCopierExe::on_startButton_clicked()
{
	QString sourceDirStr = ui->sourcePathLineEdit->text();
	QString destDirStr = ui->destPathLineEdit->text();

	if (sourceDirStr.isEmpty() || destDirStr.isEmpty()) {
		QMessageBox::warning(this, QString::fromLocal8Bit("警告"), QString::fromLocal8Bit("请先选择源文件夹和目标文件夹！"));
		return;
	}
	if (sourceDirStr == destDirStr) {
		QMessageBox::warning(this, QString::fromLocal8Bit("警告"), QString::fromLocal8Bit("源文件夹和目标文件夹不能相同！"));
		return;
	}

	// 禁用按钮，防止重复点击
	ui->startButton->setEnabled(false);
	ui->logTextEdit->clear();
	log(QString::fromLocal8Bit("开始处理..."));

	if (m_workerThread) {
		m_workerThread->quit();
		m_workerThread->wait();
		delete m_workerThread;
		m_workerThread = nullptr;
	}

	// 1. 创建线程和工作对象
	m_workerThread = new QThread();
	DecryptionWorker* worker = new DecryptionWorker();

	// 2. 将工作对象移动到新线程中
	worker->moveToThread(m_workerThread);

	// 3. 连接信号和槽
	//    a. 当线程启动时，调用 worker 的处理函数
	connect(m_workerThread, &QThread::started, [=]() {
		worker->processFiles(sourceDirStr, destDirStr);
	});

	//    b. 将 worker 的日志信号连接到主界面的 log 函数
	connect(worker, &DecryptionWorker::logMessage, this, &fileCopierExe::log);

	//    c. 将 worker 的错误信号连接到主界面的错误处理函数
	connect(worker, &DecryptionWorker::errorOccurred, this, &fileCopierExe::handleWorkerError);

	//    d. 当 worker 完成后，触发主界面的完成处理函数
	connect(worker, &DecryptionWorker::finished, this, &fileCopierExe::onProcessingFinished);

	//    e. 线程退出后，自动清理 worker 和 thread 对象
	connect(m_workerThread, &QThread::finished, worker, &QObject::deleteLater);

	// 4. 启动线程
	m_workerThread->start();
}

// 新增的错误处理槽函数
void fileCopierExe::handleWorkerError(const QString& error)
{
	log(QString::fromLocal8Bit("错误: ") + error);
	QMessageBox::critical(this, QString::fromLocal8Bit("处理出错"), error);
	// 如果线程仍在运行，也需要在这里停止它并恢复UI
	if (m_workerThread && m_workerThread->isRunning()) {
		onProcessingFinished();
	}
}

// 新增的处理完成槽函数
void fileCopierExe::onProcessingFinished()
{
	if (m_workerThread) {
		m_workerThread->quit();
		m_workerThread->wait();
		delete m_workerThread;
		m_workerThread = nullptr; // 关键：置空指针，防止析构函数再次访问
	}

	log("-------------------------");
	log(QString::fromLocal8Bit("所有文件处理完成！"));
	QMessageBox::information(this, QString::fromLocal8Bit("完成"), QString::fromLocal8Bit("所有文件已处理完成！"));

	ui->startButton->setEnabled(true);
}