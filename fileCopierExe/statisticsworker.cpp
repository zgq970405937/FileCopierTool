#include "statisticsworker.h"
#include <QDirIterator>
#include <QFile>
#include <QTextStream>

void StatisticsWorker::process(const QString& sourceDir)
{
    emit logMessage(QString::fromLocal8Bit("开始代码统计..."));

    QDirIterator it(sourceDir, QStringList() << "*.h" << "*.cpp" << "*.ui",
        QDir::Files, QDirIterator::Subdirectories);

    int totalFiles = 0;
    int totalLines = 0;
    int totalCode = 0;

    while (it.hasNext()) {
        QString filePath = it.next();
        QFile file(filePath);
        if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QTextStream in(&file);
            in.setCodec("UTF-8"); // 假设

            int currentCode = 0;
            while (!in.atEnd()) {
                QString line = in.readLine().trimmed();
                totalLines++;
                if (line.isEmpty()) continue; // 空行
                if (line.startsWith("//") || line.startsWith("/*") || line.startsWith("*")) continue; // 简单注释判断

                currentCode++;
            }
            totalCode += currentCode;
            totalFiles++;

            emit logMessage(QString::fromLocal8Bit("分析: %1 (代码行: %2)").arg(it.fileName()).arg(currentCode));
        }
    }

    emit statsFinished(totalFiles, totalLines, totalCode);
    emit finished();
}