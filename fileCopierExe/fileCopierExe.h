#pragma once

#include <QMainWindow>
#include <QTreeWidget>
#include <QTextEdit>
#include <QStackedWidget>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSplitter>
#include <QGroupBox>
#include <QComboBox>
#include <QThread>
#include <QFileInfo>
#include <QTableWidget>
#include <QMenu>
#include <QListWidget>

// --- 前置声明 ---
class NavButton;
class PageUtilities;
class PageGitHelpers;
class QThread;
struct SolutionEntry;
class QPropertyAnimation;
class QEnterEvent;

// --- 枚举 ---
enum TreeItemType {
    TypeSolution = 0, TypeProject, TypeFile,
    TypeToolUtils = 1001, TypeToolGit = 1002
};

class fileCopierExe : public QMainWindow
{
    Q_OBJECT

public:
    fileCopierExe(QWidget* parent = nullptr);
    ~fileCopierExe();

    void applyTheme(bool isDark);
    void log(const QString& msg);

private slots:
    // --- 核心导航 ---
    void onNavButtonClicked(int index);
    void onSidebarTreeClicked(QTreeWidgetItem* item, int column);
    void onToolListClicked(QListWidgetItem* item);
    void animateSidebar(bool show);

    // --- 用户 & 设置 ---
    void onUserMenuTriggered();
    void onSettingsClicked();

    // --- 主页 (解决方案库) ---
    void onBtnAddSlnClicked();
    void onBtnRemoveSlnClicked();
    void onTableDoubleClicked(int row, int col);
   // void onBtnHomeClicked();
   // void onBtnLoadSlnClicked(); // 旧接口适配

    // --- 解决方案管理 ---
    void onBtnSolSaveInfoClicked();
    void onBtnSolPackClicked();
    void onBtnSolOpenDirClicked();
    void onBtnSolGenWordClicked();
    void onBtnSolCleanClicked();
    void onBtnSolDecryptBackupClicked();

    // --- 项目管理 ---
    void onBtnProjDecryptClicked();
    void onBtnProjEncodingClicked();
    void onBtnProjCleanClicked();
    void onBtnProjGitDiffClicked();

    // --- 文件管理 ---
    void onBtnFileOpenDirClicked();

    // --- 通用 ---
    void onCommandPaletteTriggered();
    void handleWorkerError(const QString& error);
    void onProcessingFinished();

private:
    // UI 初始化
    void initUI();
    void initStyle();
    void createToolsNode();

    // [核心修复] 补全UI构建块的声明
    QWidget* createNavRail();
    QWidget* createSidebar();
    QWidget* createWorkspace();

    // 页面构建器
    QWidget* createWelcomePage();
    QWidget* createHomePage();
    QWidget* createSolutionPage();
    QWidget* createProjectPage();
    QWidget* createFilePage();

    // 逻辑
    void refreshSolutionList();
    void openSolution(const QString& path);
    void loadSolutionDetails(const QString& slnPath);
    void updateProjectDashboard(const QString& projName, const QString& projPath);

    // --- 成员 ---
    QThread* m_workerThread = nullptr;
    QString m_currentSlnPath;
    QString m_currentProjPath;
    QString m_currentFilePath;

    // --- UI 组件 ---
    QList<NavButton*> m_navButtons;

    QWidget* sidebarContainer;
    QStackedWidget* sidebarStack;
    QTreeWidget* projectTree;
    QListWidget* toolList;

    QLabel* workspaceTitle;
    QStackedWidget* contentStack;
    QTextEdit* logOutput;

    // 页面指针
    QWidget* pageHome;
    QWidget* pageWelcome;
    QWidget* pageSolution;
    QWidget* pageProject;
    QWidget* pageFile;
    PageUtilities* pageUtils;
    PageGitHelpers* pageGit;

    // 主页
    QTableWidget* tableSolutions;

    // 解决方案页
    QLineEdit* editSolName;
    QLineEdit* editSolPath;
    QLabel* lblSolTime;
    QTextEdit* textSolDesc;

    // 项目页
    QLabel* lblProjName;
    QLabel* lblProjPath;

    // 文件页
    QTextEdit* codePreview;
    QStackedWidget* mainArea;
};

// --- 自定义按钮 (实现移至 .cpp) ---
class NavButton : public QPushButton {
    Q_OBJECT
        Q_PROPERTY(QColor currentBgColor READ getCurrentBgColor WRITE setCurrentBgColor)
public:
    NavButton(const QIcon& icon, const QString& tooltip, QWidget* parent = nullptr);
    QColor getCurrentBgColor() const;
    void setCurrentBgColor(const QColor& color);
    void setSelected(bool selected);
protected:
    void paintEvent(QPaintEvent*) override;
    void enterEvent(QEvent*) override;
    void enterEvent(QEnterEvent* e);
    void leaveEvent(QEvent*) override;
private:
    QPropertyAnimation* m_anim;
    QColor m_bgColor;
    QIcon m_icon;
    bool m_isSelected = false;
};