#include "codetowordworker.h"
#include <QAxObject>
#include <QFile>
#include <QTextStream>
#include <QDir>
#include <QTextCodec>
#include <windows.h>

CodeToWordWorker::CodeToWordWorker(QObject* parent) : QObject(parent)
{
}

bool CodeToWordWorker::isTargetFile(const QString& fileName)
{
    return fileName.endsWith(".h", Qt::CaseInsensitive) ||
        fileName.endsWith(".cpp", Qt::CaseInsensitive) ||
        fileName.endsWith(".ui", Qt::CaseInsensitive) ||
        fileName.endsWith(".c", Qt::CaseInsensitive) ||
        fileName.endsWith(".hpp", Qt::CaseInsensitive);
}

bool CodeToWordWorker::isIgnoreDir(const QString& dirName)
{
    QStringList ignores = { ".vs", ".git", "x64", "x86", "Debug", "Release", "bin", "obj", "build", "debug", "release", "packages", ".svn" };
    return ignores.contains(dirName, Qt::CaseInsensitive);
}

void CodeToWordWorker::generateTreeStructure(const QDir& dir, QString& result, int level)
{
    QString indent = QString("    ").repeated(level);
    QString prefix = "|-- ";

    if (level > 0) {
        result += indent + prefix + dir.dirName() + "\n";
    }

    QFileInfoList list = dir.entryInfoList(QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot, QDir::Name);

    for (const QFileInfo& info : list) {
        if (info.isDir()) {
            if (!isIgnoreDir(info.fileName())) {
                generateTreeStructure(QDir(info.filePath()), result, level + 1);
            }
        }
        else {
            if (isTargetFile(info.fileName())) {
                QString subIndent = QString("    ").repeated(level + 1);
                result += subIndent + prefix + info.fileName() + "\n";
            }
        }
    }
}

void CodeToWordWorker::writeCodeContent(const QDir& dir, void* pSelectionPtr)
{
    QAxObject* selection = static_cast<QAxObject*>(pSelectionPtr);
    QFileInfoList list = dir.entryInfoList(QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot, QDir::Name);

    for (const QFileInfo& info : list) {
        if (info.isDir()) {
            if (!isIgnoreDir(info.fileName())) {
                writeCodeContent(QDir(info.filePath()), selection);
            }
        }
        else {
            if (isTargetFile(info.fileName())) {
                emit logMessage(QString::fromLocal8Bit("正在写入文件: ") + info.fileName());

                // 写入文件名
                selection->dynamicCall("TypeParagraph()");
                selection->dynamicCall("TypeText(const QString&)", QString::fromLocal8Bit("文件: ") + info.fileName());
                selection->dynamicCall("Style", QString::fromLocal8Bit("标题 3")); // 使用标题3
                selection->dynamicCall("TypeParagraph()");

                // 写入路径
                selection->dynamicCall("TypeText(const QString&)", QString::fromLocal8Bit("路径: ") + info.filePath());
                selection->dynamicCall("TypeParagraph()");

                // 读取内容
                QFile file(info.filePath());
                if (file.open(QIODevice::ReadOnly)) {
                    QByteArray data = file.readAll();
                    file.close();

                    // 智能编码识别
                    QTextCodec::ConverterState state;
                    QTextCodec* codec = QTextCodec::codecForName("UTF-8");
                    QString content = codec->toUnicode(data.constData(), data.size(), &state);
                    if (state.invalidChars > 0) {
                        content = QString::fromLocal8Bit(data);
                    }

                    // 设置代码字体
                    QAxObject* font = selection->querySubObject("Font");
                    font->setProperty("Name", "Consolas");
                    font->setProperty("Size", 9);

                    selection->dynamicCall("TypeText(const QString&)", content);

                    // 恢复格式
                    selection->dynamicCall("TypeParagraph()");
                    selection->dynamicCall("TypeParagraph()");
                }
            }
        }
    }
}

// [核心修改] 支持处理多个项目目录
void CodeToWordWorker::process(const QStringList& projectDirs, const QString& savePath)
{
    HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);

    QAxObject* word = new QAxObject("Word.Application");
    if (word->isNull()) {
        emit errorOccurred(QString::fromLocal8Bit("未安装 Word 或无法启动 Word。"));
        CoUninitialize();
        emit finished();
        return;
    }

    try {
        word->setProperty("Visible", false);
        QAxObject* documents = word->querySubObject("Documents");
        QAxObject* doc = documents->querySubObject("Add()");
        QAxObject* selection = word->querySubObject("Selection");

        // 循环处理每一个项目目录
        for (int i = 0; i < projectDirs.size(); ++i) {
            QString projDirStr = projectDirs[i];
            QDir projDir(projDirStr);
            QString projName = projDir.dirName();

            emit logMessage(QString::fromLocal8Bit("正在处理项目 (%1/%2): ").arg(i + 1).arg(projectDirs.size()) + projName);

            // 如果不是第一个项目，插入分页符，让每个项目从新页面开始
            if (i > 0) {
                selection->dynamicCall("InsertBreak(int)", 7); // wdPageBreak
            }

            // --- 项目大标题 ---
            selection->dynamicCall("TypeText(const QString&)", QString::fromLocal8Bit("项目：") + projName);
            selection->dynamicCall("Style", QString::fromLocal8Bit("标题 1"));
            selection->dynamicCall("TypeParagraph()");

            // --- 1. 目录结构 ---
            selection->dynamicCall("TypeText(const QString&)", QString::fromLocal8Bit("1. 项目架构"));
            selection->dynamicCall("Style", QString::fromLocal8Bit("标题 2"));
            selection->dynamicCall("TypeParagraph()");

            QString treeText = QString::fromLocal8Bit("目录结构：\n");
            generateTreeStructure(projDir, treeText, 0);

            QAxObject* font = selection->querySubObject("Font");
            font->setProperty("Name", "Consolas");
            font->setProperty("Size", 10);
            selection->dynamicCall("TypeText(const QString&)", treeText);
            selection->dynamicCall("TypeParagraph()");

            // --- 2. 代码内容 ---
            selection->dynamicCall("TypeText(const QString&)", QString::fromLocal8Bit("2. 核心代码实现"));
            selection->dynamicCall("Style", QString::fromLocal8Bit("标题 2"));
            selection->dynamicCall("TypeParagraph()");

            writeCodeContent(projDir, selection);
        }

        // --- 保存 ---
        emit logMessage(QString::fromLocal8Bit("正在保存文档..."));
        QString nativeSavePath = QDir::toNativeSeparators(savePath);
        doc->dynamicCall("SaveAs2(const QString&)", nativeSavePath);
        doc->dynamicCall("Close()");
        word->dynamicCall("Quit()");

        emit logMessage(QString::fromLocal8Bit("文档生成成功: ") + nativeSavePath);

    }
    catch (...) {
        emit errorOccurred(QString::fromLocal8Bit("生成过程中发生未知错误。"));
        word->dynamicCall("Quit()");
    }

    delete word;
    CoUninitialize();
    emit finished();
}