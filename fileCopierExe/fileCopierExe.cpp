#include "fileCopierExe.h"

// --- 业务逻辑头文件 ---
#include "projectparser.h"
#include "solutionmanager.h"
#include "decryptionworker.h"
#include "codetowordworker.h"
#include "encodingworker.h"
#include "settingsdialog.h"
#include "pagegithelpers.h"
#include "pageutilities.h"

// --- Qt 头文件 ---
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QApplication>
#include <QStyle>
#include <QPainter>
#include <QPropertyAnimation>
#include <QShortcut>
#include <QDebug>
#include <QDateTime>
#include <QStatusBar>
#include <QMessageBox>
#include <QFileDialog>
#include <QProcess>
#include <QTextCodec>
#include <QDesktopServices>
#include <QUrl> // [修复] 添加缺失的头文件
#include <QMenu> // [修复] 添加缺失的头文件
#include <QSplitter> // [修复] 添加缺失的头文件
#include <QGroupBox> // [修复] 添加缺失的头文件
#include <QGridLayout> // [修复] 添加缺失的头文件
#include <QEnterEvent>

// =========================================================
// 自定义导航按钮 (NavButton) 实现
// =========================================================
NavButton::NavButton(const QIcon& icon, const QString& tooltip, QWidget* parent)
    : QPushButton(parent), m_icon(icon), m_isSelected(false)
{
    setFixedSize(48, 48);
    setCursor(Qt::PointingHandCursor);
    setToolTip(tooltip);
    m_bgColor = QColor("#2d2d30");
    m_anim = new QPropertyAnimation(this, "currentBgColor");
    m_anim->setDuration(150);
}
QColor NavButton::getCurrentBgColor() const { return m_bgColor; }
void NavButton::setCurrentBgColor(const QColor& color) { m_bgColor = color; update(); }
void NavButton::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setBrush(m_bgColor);
    painter.setPen(Qt::NoPen);
    painter.drawRoundedRect(rect(), 8, 8);
    if (m_isSelected) {
        painter.setBrush(QColor("#007acc"));
        painter.drawRoundedRect(0, 12, 4, 24, 2, 2);
    }
    QIcon::Mode mode = isEnabled() ? (m_isSelected ? QIcon::Normal : QIcon::Disabled) : QIcon::Disabled;
    QPixmap pixmap = m_icon.pixmap(QSize(24, 24), mode);
    painter.drawPixmap(12, 12, pixmap);
}
void NavButton::enterEvent(QEvent*)
{
}

void NavButton::enterEvent(QEnterEvent* e) 
{ 
    if (!m_isSelected) 
    { 
        m_anim->setEndValue(QColor("#3e3e42")); 
        m_anim->start(); 
    } 
    QPushButton::enterEvent(e); 
}

void NavButton::leaveEvent(QEvent* e) { if (!m_isSelected) { m_anim->setEndValue(QColor("#2d2d30")); m_anim->start(); } QPushButton::leaveEvent(e); }
void NavButton::setSelected(bool selected) {
    if (m_isSelected == selected) return;
    m_isSelected = selected;
    QColor targetColor = m_isSelected ? QColor("#3e3e42") : QColor("#2d2d30");
    m_anim->setEndValue(targetColor);
    m_anim->start();
    update();
}


// =========================================================
// 主窗口 (fileCopierExe) 实现
// =========================================================
fileCopierExe::fileCopierExe(QWidget* parent)
    : QMainWindow(parent), m_workerThread(nullptr)
{
    initUI();
    applyTheme(true);
    // [逻辑调整] 初始时显示解决方案库，而不是工具节点
    onNavButtonClicked(0); // 默认选中第一个导航按钮

    QShortcut* shortcut_p = new QShortcut(QKeySequence("Ctrl+P"), this);
    connect(shortcut_p, &QShortcut::activated, this, &fileCopierExe::onCommandPaletteTriggered);

    QShortcut* shortcut_b = new QShortcut(QKeySequence("Ctrl+B"), this);
    connect(shortcut_b, &QShortcut::activated, this, [=]() {
        animateSidebar(!sidebarContainer->isVisible());
        });
}

fileCopierExe::~fileCopierExe() {
    if (m_workerThread) {
        if (m_workerThread->isRunning()) { m_workerThread->quit(); m_workerThread->wait(); }
        delete m_workerThread;
    }
}

// =========================================================
// UI 初始化
// =========================================================
void fileCopierExe::initUI()
{
    this->resize(1300, 850);
    this->setWindowTitle("DevToolbox");

    QWidget* centralWidget = new QWidget(this);
    this->setCentralWidget(centralWidget);

    QHBoxLayout* mainLayout = new QHBoxLayout(centralWidget);
    mainLayout->setContentsMargins(0, 0, 0, 0); mainLayout->setSpacing(0);

    // --- 导航轨, 侧边栏, 工作区 ---
    QWidget* railContainer = createNavRail();
    sidebarContainer = createSidebar();
    QWidget* workspaceContainer = createWorkspace();

    mainLayout->addWidget(railContainer);
    mainLayout->addWidget(sidebarContainer);
    mainLayout->addWidget(workspaceContainer, 1);
    // [删除] mainArea = new QStackedWidget(); // 这一行是多余的，并且是问题的根源
}

QWidget* fileCopierExe::createNavRail()
{
    QWidget* rail = new QWidget();
    rail->setFixedWidth(64);
    rail->setObjectName("NavRail");

    QVBoxLayout* layout = new QVBoxLayout(rail);
    layout->setContentsMargins(8, 20, 8, 20);
    layout->setSpacing(10);

    NavButton* btnProject = new NavButton(this->style()->standardIcon(QStyle::SP_DriveHDIcon), QString::fromLocal8Bit("解决方案库"));
    NavButton* btnTools = new NavButton(this->style()->standardIcon(QStyle::SP_ToolBarHorizontalExtensionButton), QString::fromLocal8Bit("工具箱"));

    m_navButtons.append(btnProject);
    m_navButtons.append(btnTools);

    connect(btnProject, &QPushButton::clicked, this, [=]() { onNavButtonClicked(0); });
    connect(btnTools, &QPushButton::clicked, this, [=]() { onNavButtonClicked(1); });

    layout->addWidget(btnProject);
    layout->addWidget(btnTools);
    layout->addStretch();

    QPushButton* btnUser = new QPushButton("A");
    btnUser->setFixedSize(48, 48);
    btnUser->setObjectName("UserAvatar");
    connect(btnUser, &QPushButton::clicked, this, &fileCopierExe::onUserMenuTriggered);
    layout->addWidget(btnUser);

    return rail;
}

QWidget* fileCopierExe::createSidebar()
{
    QWidget* sidebar = new QWidget();
    sidebar->setFixedWidth(280);
    sidebar->setObjectName("Sidebar");

    QVBoxLayout* layout = new QVBoxLayout(sidebar);
    layout->setContentsMargins(0, 0, 0, 0); layout->setSpacing(0);

    QWidget* header = new QWidget();
    header->setFixedHeight(55);
    header->setObjectName("SidebarHeader");
    QHBoxLayout* headLayout = new QHBoxLayout(header);
    QLabel* lblTitle = new QLabel(QString::fromLocal8Bit("EXPLORER"));
    lblTitle->setObjectName("SidebarTitle");
    headLayout->addWidget(lblTitle);
    layout->addWidget(header);

    sidebarStack = new QStackedWidget();

    projectTree = new QTreeWidget();
    projectTree->setHeaderHidden(true);
    projectTree->setIndentation(18);
    connect(projectTree, &QTreeWidget::itemClicked, this, &fileCopierExe::onSidebarTreeClicked);

    toolList = new QListWidget();
    toolList->setObjectName("ToolListSidebar");
    new QListWidgetItem(this->style()->standardIcon(QStyle::SP_FileDialogNewFolder), QString::fromLocal8Bit("常用工具"), toolList);
    new QListWidgetItem(this->style()->standardIcon(QStyle::SP_FileIcon), QString::fromLocal8Bit("Git 助手"), toolList);
    connect(toolList, &QListWidget::itemClicked, this, &fileCopierExe::onToolListClicked);

    sidebarStack->addWidget(projectTree);
    sidebarStack->addWidget(toolList);

    layout->addWidget(sidebarStack);
    return sidebar;
}

QWidget* fileCopierExe::createWorkspace()
{
    QWidget* workspace = new QWidget();
    workspace->setObjectName("Workspace");
    QVBoxLayout* layout = new QVBoxLayout(workspace);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    QWidget* breadcrumb = new QWidget();
    breadcrumb->setFixedHeight(40);
    breadcrumb->setObjectName("Breadcrumb");
    QHBoxLayout* breadLayout = new QHBoxLayout(breadcrumb);
    breadLayout->setContentsMargins(20, 0, 20, 0);
    workspaceTitle = new QLabel("Welcome");
    workspaceTitle->setObjectName("BreadcrumbTitle");
    breadLayout->addWidget(workspaceTitle);
    layout->addWidget(breadcrumb);

    contentStack = new QStackedWidget();

    pageHome = createHomePage();
    pageWelcome = createWelcomePage();
    pageSolution = createSolutionPage();
    pageProject = createProjectPage();
    pageFile = createFilePage();

    pageUtils = new PageUtilities();
    pageGit = new PageGitHelpers();

    contentStack->addWidget(pageHome);
    contentStack->addWidget(pageWelcome);
    contentStack->addWidget(pageSolution);
    contentStack->addWidget(pageProject);
    contentStack->addWidget(pageFile);
    contentStack->addWidget(pageUtils);
    contentStack->addWidget(pageGit);

    contentStack->setCurrentWidget(pageHome);

    // 日志区
    QWidget* logContainer = new QWidget();
    logContainer->setMinimumHeight(100);
    QVBoxLayout* logLayout = new QVBoxLayout(logContainer);
    logLayout->setContentsMargins(0, 0, 0, 0);
    logLayout->setSpacing(0);

    QLabel* logTitle = new QLabel(QString::fromLocal8Bit(" 输出 (Output)"));
    logTitle->setStyleSheet("background-color: #252526; color: #cccccc; padding: 5px; font-weight: bold; border-top: 1px solid #3e3e42;");

    logOutput = new QTextEdit();
    logOutput->setReadOnly(true);
    logOutput->setStyleSheet("border: none; font-family: Consolas; font-size: 12px; background-color: #1e1e1e; color: #d4d4d4;");

    QSplitter* vSplitter = new QSplitter(Qt::Vertical);
    vSplitter->addWidget(contentStack);
    vSplitter->addWidget(logContainer);
    vSplitter->setStretchFactor(0, 7);
    vSplitter->setStretchFactor(1, 2);
    vSplitter->setHandleWidth(1);

    logLayout->addWidget(logTitle);
    logLayout->addWidget(logOutput);

    layout->addWidget(vSplitter);
    return workspace;
}

QWidget* fileCopierExe::createHomePage() {
    QWidget* page = new QWidget();
    QVBoxLayout* layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 20, 20, 20);
    layout->setSpacing(10);
    QLabel* header = new QLabel(QString::fromLocal8Bit("解决方案库 (Library)"));
    header->setStyleSheet("font-size: 24px; font-weight: bold; color: #569cd6; border-bottom: 2px solid #3e3e42; padding-bottom: 10px;");
    layout->addWidget(header);
    QHBoxLayout* tbLayout = new QHBoxLayout();
    QPushButton* btnAdd = new QPushButton(QString::fromLocal8Bit("➕ 添加/导入解决方案 (.sln)"));
    btnAdd->setStyleSheet("background-color: #2ea043; font-weight: bold; font-size: 14px; padding: 8px;");
    connect(btnAdd, &QPushButton::clicked, this, &fileCopierExe::onBtnAddSlnClicked);
    QPushButton* btnRemove = new QPushButton(QString::fromLocal8Bit("🗑️ 移除记录"));
    btnRemove->setStyleSheet("background-color: #d9534f;");
    connect(btnRemove, &QPushButton::clicked, this, &fileCopierExe::onBtnRemoveSlnClicked);
    tbLayout->addWidget(btnAdd);
    tbLayout->addStretch();
    tbLayout->addWidget(btnRemove);
    layout->addLayout(tbLayout);
    tableSolutions = new QTableWidget();
    tableSolutions->setColumnCount(4);
    tableSolutions->setHorizontalHeaderLabels({
        QString::fromLocal8Bit("名称"),
        QString::fromLocal8Bit("路径"),
        QString::fromLocal8Bit("备注"),
        QString::fromLocal8Bit("最近访问")
        });
    tableSolutions->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    tableSolutions->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    tableSolutions->horizontalHeader()->setStretchLastSection(false);
    tableSolutions->setSelectionBehavior(QAbstractItemView::SelectRows);
    tableSolutions->setSelectionMode(QAbstractItemView::SingleSelection);
    tableSolutions->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tableSolutions->setAlternatingRowColors(true);
    connect(tableSolutions, &QTableWidget::cellDoubleClicked, this, &fileCopierExe::onTableDoubleClicked);
    layout->addWidget(tableSolutions);
    return page;
}

QWidget* fileCopierExe::createWelcomePage() {
    QWidget* page = new QWidget();
    QVBoxLayout* layout = new QVBoxLayout(page);
    QLabel* title = new QLabel("DevToolbox");
    title->setStyleSheet("font-size: 48px; font-weight: bold; color: #007acc;");
    title->setAlignment(Qt::AlignCenter);
    QLabel* sub = new QLabel(QString::fromLocal8Bit("请在主页添加或打开解决方案"));
    sub->setStyleSheet("font-size: 20px; color: #888888;");
    sub->setAlignment(Qt::AlignCenter);
    layout->addStretch();
    layout->addWidget(title);
    layout->addWidget(sub);
    layout->addStretch();
    return page;
}

QWidget* fileCopierExe::createSolutionPage() {
    QWidget* page = new QWidget();
    QVBoxLayout* layout = new QVBoxLayout(page);
    layout->setContentsMargins(40, 40, 40, 40);
    layout->setSpacing(25);
    QLabel* header = new QLabel(QString::fromLocal8Bit("解决方案管理中心"));
    header->setStyleSheet("font-size: 26px; font-weight: bold; color: #007acc; border-bottom: 2px solid #3e3e42; padding-bottom: 15px;");
    layout->addWidget(header);
    QGroupBox* grpInfo = new QGroupBox(QString::fromLocal8Bit("基本信息"));
    QGridLayout* grid = new QGridLayout(grpInfo);
    grid->setSpacing(15);
    grid->addWidget(new QLabel(QString::fromLocal8Bit("名称:")), 0, 0);
    editSolName = new QLineEdit();
    grid->addWidget(editSolName, 0, 1);
    grid->addWidget(new QLabel(QString::fromLocal8Bit("路径:")), 1, 0);
    editSolPath = new QLineEdit();
    editSolPath->setReadOnly(true);
    grid->addWidget(editSolPath, 1, 1);
    QPushButton* btnOpenDir = new QPushButton(QString::fromLocal8Bit("📂"));
    btnOpenDir->setFixedSize(40, 30);
    connect(btnOpenDir, &QPushButton::clicked, this, &fileCopierExe::onBtnSolOpenDirClicked);
    grid->addWidget(btnOpenDir, 1, 2);
    grid->addWidget(new QLabel(QString::fromLocal8Bit("修改时间:")), 2, 0);
    lblSolTime = new QLabel("--");
    grid->addWidget(lblSolTime, 2, 1);
    textSolDesc = new QTextEdit();
    textSolDesc->setPlaceholderText(QString::fromLocal8Bit("输入备注信息... (.meta)"));
    textSolDesc->setMinimumHeight(80);
    grid->addWidget(new QLabel(QString::fromLocal8Bit("备注:")), 3, 0, Qt::AlignTop);
    grid->addWidget(textSolDesc, 3, 1, 1, 2);
    layout->addWidget(grpInfo);
    QGroupBox* grpBatch = new QGroupBox(QString::fromLocal8Bit("批量操作 (应用到所有项目)"));
    QHBoxLayout* batchLayout = new QHBoxLayout(grpBatch);
    QPushButton* btnSolWord = new QPushButton(QString::fromLocal8Bit("📄 生成汇总文档(Word)"));
    btnSolWord->setMinimumHeight(45);
    connect(btnSolWord, &QPushButton::clicked, this, &fileCopierExe::onBtnSolGenWordClicked);
    QPushButton* btnSolClean = new QPushButton(QString::fromLocal8Bit("🧹 全局清理瘦身"));
    btnSolClean->setMinimumHeight(45);
    connect(btnSolClean, &QPushButton::clicked, this, &fileCopierExe::onBtnSolCleanClicked);
    batchLayout->addWidget(btnSolWord);
    batchLayout->addWidget(btnSolClean);
    layout->addWidget(grpBatch);
    QHBoxLayout* btnLayout = new QHBoxLayout();
    QPushButton* btnSave = new QPushButton(QString::fromLocal8Bit("💾 保存信息"));
    btnSave->setMinimumHeight(45);
    connect(btnSave, &QPushButton::clicked, this, &fileCopierExe::onBtnSolSaveInfoClicked);
    QPushButton* btnDecryptBackup = new QPushButton(QString::fromLocal8Bit("🔓 全量解密备份 (推荐)"));
    btnDecryptBackup->setMinimumHeight(45);
    btnDecryptBackup->setStyleSheet("QPushButton { background-color: #d9534f; font-weight: bold; }");
    connect(btnDecryptBackup, &QPushButton::clicked, this, &fileCopierExe::onBtnSolDecryptBackupClicked);
    QPushButton* btnPack = new QPushButton(QString::fromLocal8Bit("📦 打包压缩 (.zip)"));
    btnPack->setMinimumHeight(45);
    btnPack->setStyleSheet("QPushButton { background-color: #2ea043; font-weight: bold; }");
    connect(btnPack, &QPushButton::clicked, this, &fileCopierExe::onBtnSolPackClicked);
    btnLayout->addStretch();
    btnLayout->addWidget(btnSave);
    btnLayout->addSpacing(10);
    btnLayout->addWidget(btnDecryptBackup);
    btnLayout->addSpacing(10);
    btnLayout->addWidget(btnPack);
    layout->addLayout(btnLayout);
    layout->addStretch();
    return page;
}

QWidget* fileCopierExe::createProjectPage() {
    QWidget* page = new QWidget();
    QVBoxLayout* layout = new QVBoxLayout(page);
    layout->setContentsMargins(30, 30, 30, 30);
    layout->setSpacing(20);
    QLabel* header = new QLabel(QString::fromLocal8Bit("项目工具箱"));
    header->setStyleSheet("font-size: 24px; font-weight: bold; color: #007acc;");
    layout->addWidget(header);
    QHBoxLayout* infoLayout = new QHBoxLayout();
    lblProjName = new QLabel("-");
    lblProjName->setStyleSheet("font-size: 18px; font-weight: bold;");
    infoLayout->addWidget(lblProjName);
    infoLayout->addStretch();
    layout->addLayout(infoLayout);
    lblProjPath = new QLabel("-");
    lblProjPath->setStyleSheet("color: #888; margin-bottom: 10px;");
    layout->addWidget(lblProjPath);
    QGroupBox* grp1 = new QGroupBox(QString::fromLocal8Bit("代码处理"));
    QGridLayout* g1 = new QGridLayout(grp1);
    QPushButton* b1 = new QPushButton(QString::fromLocal8Bit("🔒 VS解密项目"));
    connect(b1, &QPushButton::clicked, this, &fileCopierExe::onBtnProjDecryptClicked);
    QPushButton* b2 = new QPushButton(QString::fromLocal8Bit("🔣 编码转换 (UTF-8 BOM)"));
    connect(b2, &QPushButton::clicked, this, &fileCopierExe::onBtnProjEncodingClicked);
    g1->addWidget(b1, 0, 0); g1->addWidget(b2, 0, 1);
    layout->addWidget(grp1);
    QGroupBox* grp2 = new QGroupBox(QString::fromLocal8Bit("项目管理"));
    QGridLayout* g2 = new QGridLayout(grp2);
    QPushButton* b4 = new QPushButton(QString::fromLocal8Bit("🧹 项目瘦身"));
    connect(b4, &QPushButton::clicked, this, &fileCopierExe::onBtnProjCleanClicked);
    QPushButton* b5 = new QPushButton(QString::fromLocal8Bit("🌱 Git 状态"));
    connect(b5, &QPushButton::clicked, this, &fileCopierExe::onBtnProjGitDiffClicked);
    g2->addWidget(b4, 0, 0); g2->addWidget(b5, 0, 1);
    layout->addWidget(grp2);
    layout->addStretch();
    return page;
}

QWidget* fileCopierExe::createFilePage() {
    QWidget* page = new QWidget();
    QVBoxLayout* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    QWidget* toolbar = new QWidget();
    toolbar->setFixedHeight(40);
    toolbar->setStyleSheet("background-color: #2d2d30; border-bottom: 1px solid #3e3e42;");
    QHBoxLayout* tb = new QHBoxLayout(toolbar);
    QPushButton* btnOpenDir = new QPushButton(QString::fromLocal8Bit("📂 打开目录"));
    btnOpenDir->setStyleSheet("border: none; color: #cccccc;");
    connect(btnOpenDir, &QPushButton::clicked, this, &fileCopierExe::onBtnFileOpenDirClicked);
    tb->addStretch(); tb->addWidget(btnOpenDir);
    codePreview = new QTextEdit();
    codePreview->setReadOnly(true);
    codePreview->setFont(QFont("Consolas", 11));
    codePreview->setLineWrapMode(QTextEdit::NoWrap);
    codePreview->setStyleSheet("background-color: #1e1e1e; color: #dcdcdc; border: none;");
    layout->addWidget(toolbar);
    layout->addWidget(codePreview);
    return page;
}

void fileCopierExe::applyTheme(bool isDark) {
    QString qss = R"(
        QMainWindow, QWidget#centralwidget { background-color: #1e1e1e; }
        QWidget { background-color: #252526; color: #cccccc; font-family: 'Segoe UI', 'Microsoft YaHei UI'; }
        QWidget#NavRail { background-color: #333337; }
        QWidget#Sidebar { background-color: #252526; }
        QWidget#SidebarHeader { background-color: #252526; border-bottom: 1px solid #3e3e42; }
        QLabel#SidebarTitle { color: #cccccc; font-weight: bold; padding-left: 15px; }
        QWidget#Workspace { background-color: #1e1e1e; }
        QWidget#Breadcrumb { background-color: #252526; }
        QLabel#BreadcrumbTitle { color: #cccccc; font-weight: bold; }
        QSplitter::handle { background-color: #3e3e42; }
        QSplitter::handle:hover { background-color: #007acc; }
        QTreeWidget, QListWidget { background-color: #252526; border: none; outline: none; }
        QTreeWidget::item, QListWidget::item { height: 26px; border-radius: 3px; padding-left: 5px; }
        QTreeWidget::item:hover, QListWidget::item:hover { background-color: #2a2d2e; }
        QTreeWidget::item:selected, QListWidget::item:selected { background-color: #37373d; color: white; }
        QLineEdit, QTextEdit { background-color: #3c3c3c; border: 1px solid #555555; color: #cccccc; padding: 5px; border-radius: 2px; }
        QLineEdit:focus, QTextEdit:focus { border-color: #007acc; }
        QPushButton { background-color: #0e639c; color: white; border: none; padding: 8px 14px; border-radius: 3px; font-size: 13px; }
        QPushButton:hover { background-color: #1177bb; }
        QPushButton:disabled { background-color: #3e3e42; color: #888888; }
        QPushButton#UserAvatar { background-color: #007acc; color: white; font-size: 20px; font-weight: bold; border-radius: 24px; }
        QGroupBox { border: 1px solid #3e3e42; margin-top: 20px; padding: 20px 10px 10px 10px; border-radius: 4px; }
        QGroupBox::title { subcontrol-origin: margin; subcontrol-position: top left; padding: 0 5px; margin-left: 10px; color: #569cd6; font-weight: bold; background-color: #252526; }
        QTableWidget { background-color: #252526; gridline-color: #3e3e42; selection-background-color: #04395e; alternate-background-color: #2d2d30; border: 1px solid #3e3e42; }
        QHeaderView::section { background-color: #333337; padding: 6px; border: none; border-right: 1px solid #3e3e42; font-weight: bold; }
        QScrollBar:vertical { border: none; background: #252526; width: 10px; margin: 0px 0px 0px 0px; }
        QScrollBar::handle:vertical { background: #555555; min-height: 20px; border-radius: 5px; }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0px; }
        QMenu { background-color: #2d2d30; border: 1px solid #444; color: #ccc; }
        QMenu::item:selected { background-color: #007acc; }
    )";
    this->setStyleSheet(qss);
}


void fileCopierExe::createToolsNode() {
    projectTree->clear();
    QTreeWidgetItem* rootTools = new QTreeWidgetItem(projectTree);
    rootTools->setText(0, QString::fromLocal8Bit("工具箱 (Utilities)"));
    rootTools->setIcon(0, QApplication::style()->standardIcon(QStyle::SP_ToolBarHorizontalExtensionButton));
    rootTools->setExpanded(true);
    QTreeWidgetItem* itemUtils = new QTreeWidgetItem(rootTools);
    itemUtils->setText(0, QString::fromLocal8Bit("常用转换 (UUID/Hash)"));
    itemUtils->setData(0, Qt::UserRole, TypeToolUtils);
    QTreeWidgetItem* itemGit = new QTreeWidgetItem(rootTools);
    itemGit->setText(0, QString::fromLocal8Bit("Git 助手 (.gitignore)"));
    itemGit->setData(0, Qt::UserRole, TypeToolGit);
}

// =========================================================
// 逻辑实现
// =========================================================

void fileCopierExe::log(const QString& msg) {
    if (logOutput) { logOutput->append(QDateTime::currentDateTime().toString("[HH:mm:ss] ") + msg); }
}

void fileCopierExe::onNavButtonClicked(int index) {
    for (int i = 0; i < m_navButtons.size(); ++i) { m_navButtons[i]->setSelected(i == index); }
    sidebarStack->setCurrentIndex(index);
    if (index == 0) { // 解决方案库
        projectTree->clear(); // 清空树
        contentStack->setCurrentWidget(pageHome);
        workspaceTitle->setText(QString::fromLocal8Bit("解决方案库"));
        refreshSolutionList();
    }
    else if (index == 1) { // 工具箱
        toolList->setCurrentRow(0);
        onToolListClicked(toolList->currentItem());
    }
}

void fileCopierExe::onUserMenuTriggered() {
    QPushButton* btn = qobject_cast<QPushButton*>(sender());
    if (!btn) return;
    QMenu menu(this);
    menu.addAction(QString::fromLocal8Bit("个人信息..."));
    menu.addAction(QString::fromLocal8Bit("设置..."), this, &fileCopierExe::onSettingsClicked);
    menu.addSeparator();
    menu.addAction(QString::fromLocal8Bit("退出登录"));
    QPoint pos = btn->mapToGlobal(QPoint(btn->width() / 2 - menu.sizeHint().width() / 2, -menu.sizeHint().height() - 5));
    menu.exec(pos);
}

void fileCopierExe::onSettingsClicked() {
    SettingsDialog dlg(this);
    dlg.exec();
}

void fileCopierExe::onCommandPaletteTriggered() {
    this->statusBar()->showMessage(QString::fromLocal8Bit("命令面板已触发 (Ctrl+P)"), 2000);
}

void fileCopierExe::animateSidebar(bool show) {
    int start = sidebarContainer->width();
    int end = show ? 280 : 0;
    QPropertyAnimation* anim = new QPropertyAnimation(sidebarContainer, "maximumWidth");
    anim->setDuration(200);
    anim->setStartValue(start);
    anim->setEndValue(end);
    anim->setEasingCurve(QEasingCurve::InOutSine);
    if (show) {
        sidebarContainer->setMaximumWidth(0);
        sidebarContainer->show();
    }
    else {
        connect(anim, &QPropertyAnimation::finished, sidebarContainer, &QWidget::hide);
    }
    anim->start(QAbstractAnimation::DeleteWhenStopped);
}


void fileCopierExe::refreshSolutionList() {
    tableSolutions->setRowCount(0);
    QList<SolutionEntry> list = SolutionManager::loadSolutions();
    for (const auto& entry : list) {
        int row = tableSolutions->rowCount();
        tableSolutions->insertRow(row);
        QTableWidgetItem* nameItem = new QTableWidgetItem(entry.name);
        nameItem->setData(Qt::UserRole, entry.path);
        nameItem->setIcon(QApplication::style()->standardIcon(QStyle::SP_DriveHDIcon));
        tableSolutions->setItem(row, 0, nameItem);
        tableSolutions->setItem(row, 1, new QTableWidgetItem(entry.path));
        tableSolutions->setItem(row, 2, new QTableWidgetItem(entry.description));
        tableSolutions->setItem(row, 3, new QTableWidgetItem(entry.lastAccess.toString("yyyy-MM-dd HH:mm")));
    }
}

void fileCopierExe::onBtnAddSlnClicked() {
    QString path = QFileDialog::getOpenFileName(this, QString::fromLocal8Bit("选择 Visual Studio 解决方案"), "", "Solution Files (*.sln)");
    if (path.isEmpty()) return;
    QFileInfo fi(path);
    SolutionEntry entry;
    entry.name = fi.completeBaseName();
    entry.path = fi.absoluteFilePath();
    entry.description = QString::fromLocal8Bit("新导入");
    SolutionManager::addOrUpdateSolution(entry);
    refreshSolutionList();
    openSolution(path);
}

void fileCopierExe::onBtnRemoveSlnClicked() {
    int row = tableSolutions->currentRow();
    if (row < 0) return;
    QString path = tableSolutions->item(row, 0)->data(Qt::UserRole).toString();
    if (QMessageBox::question(this, "Confirm", QString::fromLocal8Bit("确定从库中移除？这不会删除物理文件。")) == QMessageBox::Yes) {
        SolutionManager::removeSolution(path);
        refreshSolutionList();
    }
}

void fileCopierExe::onTableDoubleClicked(int row, int col) {
    if (row < 0) return;
    QString path = tableSolutions->item(row, 0)->data(Qt::UserRole).toString();
    openSolution(path);
}

void fileCopierExe::openSolution(const QString& path) {
    if (!QFile::exists(path)) {
        QMessageBox::warning(this, "Error", QString::fromLocal8Bit("文件不存在！已从库中移除。"));
        SolutionManager::removeSolution(path);
        refreshSolutionList();
        return;
    }
    log(QString::fromLocal8Bit("正在解析: ") + path);
    QApplication::setOverrideCursor(Qt::WaitCursor);
    QFileInfo fi(path);
    SolutionEntry entry;
    entry.path = fi.absoluteFilePath();
    entry.name = fi.completeBaseName();
    SolutionManager::addOrUpdateSolution(entry); // 更新访问时间

    projectTree->clear(); // 清理旧的解决方案树
    QTreeWidgetItem* root = new QTreeWidgetItem(projectTree);
    root->setText(0, fi.baseName());
    root->setIcon(0, QApplication::style()->standardIcon(QStyle::SP_DriveHDIcon));
    root->setData(0, Qt::UserRole, TypeSolution);
    root->setData(0, Qt::UserRole + 1, path);
    root->setExpanded(true);

    QList<ProjectInfo> projects = ProjectParser::parseSolution(path);
    for (const auto& proj : projects) {
        QTreeWidgetItem* projItem = new QTreeWidgetItem(root);
        projItem->setText(0, proj.name);
        projItem->setIcon(0, QApplication::style()->standardIcon(QStyle::SP_DirIcon));
        projItem->setData(0, Qt::UserRole, TypeProject);
        projItem->setData(0, Qt::UserRole + 1, proj.absolutePath);
        for (const QString& file : proj.files) {
            QFileInfo fInfo(file);
            QTreeWidgetItem* fileItem = new QTreeWidgetItem(projItem);
            fileItem->setText(0, fInfo.fileName());
            fileItem->setIcon(0, QApplication::style()->standardIcon(QStyle::SP_FileIcon));
            fileItem->setData(0, Qt::UserRole, TypeFile);
            fileItem->setData(0, Qt::UserRole + 1, file);
        }
    }
    QApplication::restoreOverrideCursor();

    // [修复] 使用 contentStack
    contentStack->setCurrentWidget(pageSolution);
    loadSolutionDetails(path);
    log(QString::fromLocal8Bit("加载完成。"));
}

void fileCopierExe::onSidebarTreeClicked(QTreeWidgetItem* item, int column) {
    if (!item) return;
    int type = item->data(0, Qt::UserRole).toInt();
    QString path = item->data(0, Qt::UserRole + 1).toString();
    QString text = item->text(0);

    workspaceTitle->setText(text);

    // [修复] 全部使用 contentStack
    if (type == TypeSolution) {
        contentStack->setCurrentWidget(pageSolution);
        loadSolutionDetails(path);
    }
    else if (type == TypeProject) {
        contentStack->setCurrentWidget(pageProject);
        m_currentProjPath = path;
        updateProjectDashboard(text, path);
    }
    else if (type == TypeFile) {
        contentStack->setCurrentWidget(pageFile);
        m_currentFilePath = path;
        QFile f(path);
        if (f.open(QIODevice::ReadOnly)) {
            QByteArray data = f.readAll();
            f.close();
            QTextCodec::ConverterState state;
            QTextCodec* codec = QTextCodec::codecForName("UTF-8");
            QString content = codec->toUnicode(data.constData(), data.size(), &state);
            if (state.invalidChars > 0) content = QString::fromLocal8Bit(data);
            codePreview->setText(content);
        }
        else {
            codePreview->setText(QString::fromLocal8Bit("// 无法读取文件: ") + path);
        }
    }
    else if (type == TypeToolUtils) {
        contentStack->setCurrentWidget(pageUtils);
        workspaceTitle->setText(QString::fromLocal8Bit("常用转换"));
    }
    else if (type == TypeToolGit) {
        contentStack->setCurrentWidget(pageGit);
        workspaceTitle->setText(QString::fromLocal8Bit("Git 助手"));
    }
}

void fileCopierExe::onToolListClicked(QListWidgetItem* item) {
    if (!item) return;
    QString text = item->text();
    workspaceTitle->setText(text);

    // [修复] 全部使用 contentStack
    if (text.contains(QString::fromLocal8Bit("常用工具"))) {
        contentStack->setCurrentWidget(pageUtils);
    }
    else if (text.contains(QString::fromLocal8Bit("Git 助手"))) {
        contentStack->setCurrentWidget(pageGit);
    }
}

void fileCopierExe::loadSolutionDetails(const QString& slnPath) {
    m_currentSlnPath = slnPath;
    QFileInfo fi(slnPath);
    editSolName->setText(fi.completeBaseName());
    editSolPath->setText(QDir::toNativeSeparators(fi.absoluteFilePath()));
    lblSolTime->setText(fi.lastModified().toString("yyyy-MM-dd HH:mm:ss"));
    QFile metaFile(slnPath + ".meta");
    if (metaFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        textSolDesc->setText(QString::fromLocal8Bit(metaFile.readAll()));
        metaFile.close();
    }
    else {
        textSolDesc->clear();
    }
}

void fileCopierExe::onBtnSolSaveInfoClicked() {
    if (m_currentSlnPath.isEmpty()) return;
    QFile metaFile(m_currentSlnPath + ".meta");
    if (metaFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
        metaFile.write(textSolDesc->toPlainText().toLocal8Bit());
        metaFile.close();
        SolutionEntry entry;
        entry.path = QFileInfo(m_currentSlnPath).absoluteFilePath();
        entry.name = editSolName->text();
        entry.description = textSolDesc->toPlainText();
        SolutionManager::addOrUpdateSolution(entry);
        log(QString::fromLocal8Bit("信息已保存。"));
        QMessageBox::information(this, "Success", QString::fromLocal8Bit("保存成功"));
    }
}

void fileCopierExe::onBtnSolPackClicked() {
    if (m_currentSlnPath.isEmpty()) return;
    QString srcDir = QFileInfo(m_currentSlnPath).absolutePath();
    QString zipName = QFileInfo(m_currentSlnPath).completeBaseName() + "_Backup_" + QDateTime::currentDateTime().toString("MMddHHmm") + ".zip";
    QString destZip = QFileDialog::getSaveFileName(this, QString::fromLocal8Bit("选择压缩包保存位置"), srcDir + "/" + zipName, "Zip Files (*.zip)");
    if (destZip.isEmpty()) return;

    log(QString::fromLocal8Bit("打包中..."));
    QString cmd = QString("powershell Compress-Archive -Path '%1\\*' -DestinationPath '%2' -Force").arg(QDir::toNativeSeparators(srcDir)).arg(QDir::toNativeSeparators(destZip));
    QApplication::setOverrideCursor(Qt::WaitCursor);
    QProcess process;
    process.start(cmd);
    process.waitForFinished(-1); // 等待完成
    QApplication::restoreOverrideCursor();

    if (process.exitCode() == 0 && QFile::exists(destZip)) {
        log(QString::fromLocal8Bit("打包完成: ") + destZip);
        QMessageBox::information(this, "Done", QString::fromLocal8Bit("打包完成！\n路径: ") + destZip);
    }
    else {
        log(QString::fromLocal8Bit("打包失败: ") + process.readAllStandardError());
        QMessageBox::critical(this, "Error", QString::fromLocal8Bit("打包失败，请检查 PowerShell 是否可用。"));
    }
}

void fileCopierExe::onBtnSolOpenDirClicked() {
    if (!m_currentSlnPath.isEmpty())
        QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(m_currentSlnPath).absolutePath()));
}

void fileCopierExe::onBtnSolGenWordClicked() {
    if (m_currentSlnPath.isEmpty()) return;
    QString savePath = QFileDialog::getSaveFileName(this, QString::fromLocal8Bit("保存汇总文档"), QFileInfo(m_currentSlnPath).absolutePath() + "/" + QFileInfo(m_currentSlnPath).completeBaseName() + ".docx", "Word (*.docx)");
    if (savePath.isEmpty()) return;
    QList<ProjectInfo> projects = ProjectParser::parseSolution(m_currentSlnPath);
    QStringList projDirs;
    for (const auto& p : projects) projDirs << QFileInfo(p.absolutePath).absolutePath();
    if (m_workerThread && m_workerThread->isRunning()) { m_workerThread->quit(); m_workerThread->wait(); delete m_workerThread; m_workerThread = nullptr; }
    m_workerThread = new QThread();
    CodeToWordWorker* worker = new CodeToWordWorker();
    worker->moveToThread(m_workerThread);
    connect(m_workerThread, &QThread::started, [=]() { worker->process(projDirs, savePath); });
    connect(worker, &CodeToWordWorker::logMessage, this, &fileCopierExe::log);
    connect(worker, &CodeToWordWorker::finished, this, &fileCopierExe::onProcessingFinished);
    connect(m_workerThread, &QThread::finished, worker, &QObject::deleteLater);
    m_workerThread->start();
}

void fileCopierExe::onBtnSolCleanClicked() {
    if (m_currentSlnPath.isEmpty()) return;
    if (QMessageBox::question(this, "Confirm", QString::fromLocal8Bit("该操作会删除所有项目的 Debug/Release 等编译目录，不可恢复，确定清理？")) != QMessageBox::Yes) return;
    QDir slnDir = QFileInfo(m_currentSlnPath).absoluteDir();
    if (slnDir.exists(".vs")) {
        if (QDir(slnDir.filePath(".vs")).removeRecursively()) {
            log(".vs 目录已删除。");
        }
    }
    QList<ProjectInfo> projects = ProjectParser::parseSolution(m_currentSlnPath);
    QStringList trash = { "Debug", "Release", "x64", "x86", "obj", "bin" };
    int count = 0;
    for (const auto& p : projects) {
        QDir projDir = QFileInfo(p.absolutePath).absoluteDir();
        for (const auto& t : trash) {
            QDir subDir(projDir.filePath(t));
            if (subDir.exists()) {
                if (subDir.removeRecursively()) {
                    log(QString("Removed: %1").arg(subDir.path()));
                    count++;
                }
            }
        }
    }
    log(QString::fromLocal8Bit("清理完成，移除 %1 个目录。").arg(count));
    QMessageBox::information(this, "Done", QString::fromLocal8Bit("清理完成"));
}

void fileCopierExe::onBtnSolDecryptBackupClicked() {
    if (m_currentSlnPath.isEmpty()) return;
    QFileInfo slnInfo(m_currentSlnPath);
    QString sourceDir = slnInfo.absolutePath();
    QString destDir = sourceDir + "_DecryptedBackup_" + QDateTime::currentDateTime().toString("yyyyMMdd_HHmm");
    if (QMessageBox::question(this, "Confirm", QString::fromLocal8Bit("将对整个解决方案目录进行解密，并完整备份到新目录:\n") + destDir + QString::fromLocal8Bit("\n\n是否继续？")) != QMessageBox::Yes) return;
    if (m_workerThread && m_workerThread->isRunning()) { m_workerThread->quit(); m_workerThread->wait(); delete m_workerThread; m_workerThread = nullptr; }
    m_workerThread = new QThread();
    DecryptionWorker* worker = new DecryptionWorker();
    worker->moveToThread(m_workerThread);
    connect(m_workerThread, &QThread::started, [=]() { worker->processFiles(sourceDir, destDir); });
    connect(worker, &DecryptionWorker::logMessage, this, &fileCopierExe::log);
    connect(worker, &DecryptionWorker::finished, this, &fileCopierExe::onProcessingFinished);
    connect(m_workerThread, &QThread::finished, worker, &QObject::deleteLater);
    log(QString::fromLocal8Bit(">> 启动全量解密备份..."));
    m_workerThread->start();
}

void fileCopierExe::updateProjectDashboard(const QString& name, const QString& path) {
    lblProjName->setText(name);
    lblProjPath->setText(QDir::toNativeSeparators(path));
}

void fileCopierExe::onBtnProjDecryptClicked() {
    if (m_currentProjPath.isEmpty()) return;
    QString projDir = QFileInfo(m_currentProjPath).absolutePath();
    QString destDir = projDir + "_Decrypted";
    if (QMessageBox::question(this, "Confirm", QString::fromLocal8Bit("将对项目目录进行解密，并备份到新目录:\n") + destDir + QString::fromLocal8Bit("\n\n是否继续？")) != QMessageBox::Yes) return;
    if (m_workerThread && m_workerThread->isRunning()) { m_workerThread->quit(); m_workerThread->wait(); delete m_workerThread; m_workerThread = nullptr; }
    m_workerThread = new QThread();
    DecryptionWorker* worker = new DecryptionWorker();
    worker->moveToThread(m_workerThread);
    connect(m_workerThread, &QThread::started, [=]() { worker->processFiles(projDir, destDir); });
    connect(worker, &DecryptionWorker::logMessage, this, &fileCopierExe::log);
    connect(worker, &DecryptionWorker::finished, this, &fileCopierExe::onProcessingFinished);
    connect(m_workerThread, &QThread::finished, worker, &QObject::deleteLater);
    m_workerThread->start();
}

void fileCopierExe::onBtnProjEncodingClicked() {
    if (m_currentProjPath.isEmpty()) return;
    if (QMessageBox::question(this, "Confirm", QString::fromLocal8Bit("该操作会直接修改项目源文件编码为 UTF-8 with BOM，建议先做好备份。是否继续？")) != QMessageBox::Yes) return;
    if (m_workerThread && m_workerThread->isRunning()) { m_workerThread->quit(); m_workerThread->wait(); delete m_workerThread; m_workerThread = nullptr; }
    m_workerThread = new QThread();
    EncodingWorker* worker = new EncodingWorker();
    worker->moveToThread(m_workerThread);
    connect(m_workerThread, &QThread::started, [=]() { worker->convertProjectToUtf8Bom(m_currentProjPath); });
    connect(worker, &EncodingWorker::logMessage, this, &fileCopierExe::log);
    connect(worker, &EncodingWorker::finished, this, &fileCopierExe::onProcessingFinished);
    connect(m_workerThread, &QThread::finished, worker, &QObject::deleteLater);
    m_workerThread->start();
}

void fileCopierExe::onBtnProjCleanClicked() {
    if (m_currentProjPath.isEmpty()) return;
    if (QMessageBox::question(this, "Confirm", QString::fromLocal8Bit("确定清理该项目的编译目录？")) != QMessageBox::Yes) return;
    QDir dir = QFileInfo(m_currentProjPath).absoluteDir();
    QStringList trash = { ".vs", "Debug", "Release", "x64", "x86", "obj", "bin" };
    for (const auto& t : trash) {
        QDir subDir(dir.filePath(t));
        if (subDir.exists()) {
            if (subDir.removeRecursively()) {
                log(QString::fromLocal8Bit("已删除: ") + subDir.path());
            }
        }
    }
    log(QString::fromLocal8Bit("清理完成"));
    QMessageBox::information(this, "Done", QString::fromLocal8Bit("项目清理完成"));
}

void fileCopierExe::onBtnProjGitDiffClicked() {
    if (m_currentProjPath.isEmpty()) return;
    QProcess* git = new QProcess(this); // [修复] 指定 parent，便于自动内存管理
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("LANG", "zh_CN.UTF-8");
    git->setProcessEnvironment(env);
    git->setProgram("git");
    git->setArguments(QStringList() << "gui");
    git->setWorkingDirectory(QFileInfo(m_currentProjPath).absolutePath());
    git->start();
    connect(git, static_cast<void(QProcess::*)(int, QProcess::ExitStatus)>(&QProcess::finished), git, &QObject::deleteLater);
}

void fileCopierExe::onBtnFileOpenDirClicked() {
    if (!m_currentFilePath.isEmpty())
        QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(m_currentFilePath).absolutePath()));
}

void fileCopierExe::handleWorkerError(const QString& error) {
    log(QString::fromLocal8Bit("错误: ") + error);
    QMessageBox::critical(this, "Error", error);
}

void fileCopierExe::onProcessingFinished() {
    if (m_workerThread && m_workerThread->isRunning()) {
        m_workerThread->quit(); m_workerThread->wait();
    }
    // 不在这里 delete m_workerThread, 因为线程的 finished 信号可能还没处理完 worker 的 deleteLater
    // QThread::finished 信号之后会自动处理
    log(QString::fromLocal8Bit(">> 任务完成。"));
    QMessageBox::information(this, "Done", QString::fromLocal8Bit("操作完成"));
}