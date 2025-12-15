#include "solutionmanager.h"
#include <QFile>
#include <QDir>
#include <QStandardPaths>
#include <QDomDocument>
#include <QUuid>
#include <QDebug>

QString SolutionManager::getConfigPath() {
    // 配置文件存放在 AppData 或者程序运行目录
    QString configDir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    QDir dir(configDir);
    if (!dir.exists()) dir.mkpath(".");
    return dir.filePath("solutions.xml");
}

QList<SolutionEntry> SolutionManager::loadSolutions() {
    QList<SolutionEntry> list;
    QFile file(getConfigPath());
    if (!file.open(QIODevice::ReadOnly)) return list;

    QDomDocument doc;
    if (!doc.setContent(&file)) { file.close(); return list; }
    file.close();

    QDomNodeList nodes = doc.documentElement().elementsByTagName("Solution");
    for (int i = 0; i < nodes.count(); ++i) {
        QDomElement elem = nodes.at(i).toElement();
        SolutionEntry entry;
        entry.id = elem.attribute("ID");
        entry.name = elem.firstChildElement("Name").text();
        entry.path = elem.firstChildElement("Path").text();
        entry.description = elem.firstChildElement("Description").text();
        entry.lastAccess = QDateTime::fromString(elem.firstChildElement("LastAccess").text(), Qt::ISODate);
        list.append(entry);
    }

    // 按时间倒序排序
    std::sort(list.begin(), list.end(), [](const SolutionEntry& a, const SolutionEntry& b) {
        return a.lastAccess > b.lastAccess;
        });

    return list;
}

void SolutionManager::saveSolutions(const QList<SolutionEntry>& list) {
    QDomDocument doc;
    QDomElement root = doc.createElement("DevToolbox");
    doc.appendChild(root);

    for (const auto& entry : list) {
        QDomElement sol = doc.createElement("Solution");
        sol.setAttribute("ID", entry.id);

        QDomElement name = doc.createElement("Name"); name.appendChild(doc.createTextNode(entry.name));
        QDomElement path = doc.createElement("Path"); path.appendChild(doc.createTextNode(entry.path));
        QDomElement desc = doc.createElement("Description"); desc.appendChild(doc.createTextNode(entry.description));
        QDomElement time = doc.createElement("LastAccess"); time.appendChild(doc.createTextNode(entry.lastAccess.toString(Qt::ISODate)));

        sol.appendChild(name);
        sol.appendChild(path);
        sol.appendChild(desc);
        sol.appendChild(time);
        root.appendChild(sol);
    }

    QFile file(getConfigPath());
    if (file.open(QIODevice::WriteOnly)) {
        QTextStream out(&file);
        out.setCodec("UTF-8"); // XML 强制 UTF-8
        doc.save(out, 4);
        file.close();
    }
}

void SolutionManager::addOrUpdateSolution(SolutionEntry& newEntry) {
    QList<SolutionEntry> list = loadSolutions();
    bool found = false;
    for (auto& entry : list) {
        if (entry.path == newEntry.path) {
            entry.name = newEntry.name; // 更新名字
            entry.description = newEntry.description; // 更新描述
            entry.lastAccess = QDateTime::currentDateTime();
            found = true;
            break;
        }
    }

    if (!found) {
        if (newEntry.id.isEmpty()) newEntry.id = QUuid::createUuid().toString();
        newEntry.lastAccess = QDateTime::currentDateTime();
        list.append(newEntry);
    }
    saveSolutions(list);
}

void SolutionManager::removeSolution(const QString& path) {
    QList<SolutionEntry> list = loadSolutions();
    for (auto it = list.begin(); it != list.end(); ) {
        if (it->path == path) {
            it = list.erase(it);
        }
        else {
            ++it;
        }
    }
    saveSolutions(list);
}