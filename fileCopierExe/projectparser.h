#pragma once
#include <QString>
#include <QList>
#include <QFileInfo>

// 定义项目结构信息
struct ProjectInfo {
    QString name;           // 项目名
    QString absolutePath;   // .vcxproj 文件的绝对路径
    QStringList files;      // 项目包含的所有源文件(.h, .cpp, .ui等)绝对路径
};

class ProjectParser {
public:
    // 解析 .sln 文件，返回项目列表
    static QList<ProjectInfo> parseSolution(const QString& slnPath);

private:
    // 解析单个 .vcxproj 文件，提取文件列表
    static QStringList parseVcxproj(const QString& vcxprojPath);
};