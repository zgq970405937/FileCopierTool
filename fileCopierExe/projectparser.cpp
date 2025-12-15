#include "projectparser.h"
#include <QFile>
#include <QTextStream>
#include <QRegularExpression>
#include <QDir>
#include <QDomDocument>
#include <QDebug>

QList<ProjectInfo> ProjectParser::parseSolution(const QString& slnPath) {
    QList<ProjectInfo> projects;
    QFile file(slnPath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return projects;

    QTextStream in(&file);
    // VS sln 行格式示例: Project("{GUID}") = "ProjectName", "Relative\Path\To.vcxproj", "{GUID}"
    // 正则捕获组 1: Name, 2: Path
    QRegularExpression re("Project\\(\"\\{.*\\}\"\\) = \"(.*?)\", \"(.*?)\", \"\\{.*\\}\"");
    QDir slnDir = QFileInfo(slnPath).absoluteDir();

    while (!in.atEnd()) {
        QString line = in.readLine();
        QRegularExpressionMatch match = re.match(line);
        if (match.hasMatch()) {
            QString name = match.captured(1);
            QString relPath = match.captured(2);

            // 过滤：只处理 .vcxproj (忽略 C# .csproj 或 虚文件夹)
            if (relPath.endsWith(".vcxproj", Qt::CaseInsensitive)) {
                ProjectInfo info;
                info.name = name;
                // 将相对路径转为绝对路径 (非常重要！)
                info.absolutePath = QDir::cleanPath(slnDir.absoluteFilePath(relPath));

                // 进一步解析该项目包含的文件
                info.files = parseVcxproj(info.absolutePath);

                projects.append(info);
            }
        }
    }
    file.close();
    return projects;
}

QStringList ProjectParser::parseVcxproj(const QString& vcxprojPath) {
    QStringList fileList;
    QFile file(vcxprojPath);
    if (!file.open(QIODevice::ReadOnly)) return fileList;

    QDomDocument doc;
    if (!doc.setContent(&file)) {
        file.close();
        return fileList;
    }
    file.close();

    QDir projDir = QFileInfo(vcxprojPath).absoluteDir();
    QDomElement root = doc.documentElement(); // <Project>

    // 遍历所有 <ItemGroup>
    QDomNodeList itemGroups = root.elementsByTagName("ItemGroup");
    for (int i = 0; i < itemGroups.count(); i++) {
        QDomNode itemGroup = itemGroups.at(i);
        QDomNodeList children = itemGroup.childNodes();

        for (int j = 0; j < children.count(); j++) {
            QDomElement elem = children.at(j).toElement();
            QString tagName = elem.tagName();

            // 关注 ClCompile(cpp), ClInclude(h), CustomBuild(ui/qrc), None(其他)
            if (tagName == "ClCompile" || tagName == "ClInclude" ||
                tagName == "CustomBuild" || tagName == "None" || tagName == "QtMoc") {

                QString relPath = elem.attribute("Include");
                if (!relPath.isEmpty()) {
                    // 转为绝对路径，方便后续处理
                    QString absPath = QDir::cleanPath(projDir.absoluteFilePath(relPath));
                    fileList.append(absPath);
                }
            }
        }
    }
    return fileList;
}