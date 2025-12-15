#include "encodingworker.h"
#include <QDirIterator>
#include <QFile>
#include <QTextStream>
#include <QTextCodec>
#include <QFileInfo>
#include <QDir>
#include <QDebug>

void EncodingWorker::convertProjectToUtf8Bom(const QString& inputPath) {
    QFileInfo info(inputPath);
    QDir searchDir;

    // 1. 智能判断路径
    if (info.isDir()) {
        searchDir = QDir(inputPath);
    }
    else {
        // 如果是文件 (.vcxproj)，取其所在目录
        searchDir = info.absoluteDir();
    }

    emit logMessage(QString::fromLocal8Bit("编码转换搜索目录: ") + searchDir.absolutePath());

    // 2. 定义要处理的文件类型
    QStringList filters;
    filters << "*.h" << "*.cpp" << "*.c" << "*.hpp" << "*.cxx" << "*.ui" << "*.qrc";

    // 3. 开始遍历
    QDirIterator it(searchDir.absolutePath(), filters,
        QDir::Files | QDir::NoDotAndDotDot,
        QDirIterator::Subdirectories);

    int foundCount = 0;
    int convertedCount = 0;

    while (it.hasNext()) {
        QString filePath = it.next();
        foundCount++;

        QFile file(filePath);
        if (!file.open(QIODevice::ReadOnly)) {
            emit logMessage(QString::fromLocal8Bit("  -> 无法读取: ") + it.fileName());
            continue;
        }

        QByteArray data = file.readAll();
        file.close();

        // 4. 检测是否已经是 UTF-8 BOM
        if (data.startsWith("\xEF\xBB\xBF")) {
            // 已经是目标格式，跳过，不计入转换数，但计入扫描数
            continue;
        }

        // 5. 智能解码 (探测是 GBK 还是 UTF-8 无BOM)
        QString content;
        QTextCodec::ConverterState state;
        QTextCodec* utf8Codec = QTextCodec::codecForName("UTF-8");
        QString tryUtf8 = utf8Codec->toUnicode(data.constData(), data.size(), &state);

        if (state.invalidChars > 0) {
            // 无效 UTF-8 字符 -> 认为是 GBK (Windows ANSI)
            content = QString::fromLocal8Bit(data);
            emit logMessage(QString::fromLocal8Bit("  [GBK -> UTF-8 BOM] ") + it.fileName());
        }
        else {
            // 有效 UTF-8 但没 BOM -> 转为带 BOM
            content = tryUtf8;
            emit logMessage(QString::fromLocal8Bit("  [UTF-8 -> UTF-8 BOM] ") + it.fileName());
        }

        // 6. 写入带 BOM 的 UTF-8
        if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            QTextStream out(&file);
            out.setCodec("UTF-8");
            out.setGenerateByteOrderMark(true); // 关键：强制写入 BOM
            out << content;
            file.close();
            convertedCount++;
        }
        else {
            emit logMessage(QString::fromLocal8Bit("  -> 写入失败: ") + it.fileName());
        }
    }

    emit logMessage(QString::fromLocal8Bit("任务结束: 扫描 %1 个文件，转换 %2 个文件。").arg(foundCount).arg(convertedCount));

    if (foundCount == 0) {
        emit logMessage(QString::fromLocal8Bit("警告: 未找到任何代码文件，请检查目录是否正确。"));
    }
    else if (convertedCount == 0) {
        emit logMessage(QString::fromLocal8Bit("提示: 所有文件均已是 UTF-8 BOM 格式，无需转换。"));
    }

    emit finished();
}