#pragma once
#include <QString>
#include <QList>
#include <QDateTime>

struct SolutionEntry {
    QString id;             // 唯一标识 (UUID)
    QString name;           // 显示名称
    QString path;           // .sln 绝对路径
    QString description;    // 备注
    QDateTime lastAccess;   // 最后访问时间
};

class SolutionManager {
public:
    static QString getConfigPath();

    // 加载/保存
    static QList<SolutionEntry> loadSolutions();
    static void saveSolutions(const QList<SolutionEntry>& list);

    // 辅助操作
    static void addOrUpdateSolution(SolutionEntry& entry);
    static void removeSolution(const QString& path);
};