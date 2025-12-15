#include "settingsdialog.h"
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QComboBox>
#include <QPushButton>
#include <QGroupBox>
#include <QListWidget>    // [修复] 添加头文件
#include <QStackedWidget> // [修复] 添加头文件

SettingsDialog::SettingsDialog(QWidget* parent) : QDialog(parent)
{
    initUI();
    applyStyles();

    navList->setCurrentRow(0);
}

void SettingsDialog::initUI() {
    setWindowTitle(QString::fromLocal8Bit("设置中心"));
    setFixedSize(700, 500);

    QHBoxLayout* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    // --- 左侧导航 ---
    navList = new QListWidget();
    navList->setFixedWidth(180);
    navList->setObjectName("SettingsNav");

    new QListWidgetItem(QIcon(), QString::fromLocal8Bit("  🎨 外观"), navList);
    new QListWidgetItem(QIcon(), QString::fromLocal8Bit("  👤 账户"), navList);
    new QListWidgetItem(QIcon(), QString::fromLocal8Bit("  💾 备份与恢复"), navList);

    connect(navList, &QListWidget::currentRowChanged, this, [=](int row) {
        contentStack->setCurrentIndex(row);
        });

    // --- 右侧内容区 ---
    contentStack = new QStackedWidget();
    contentStack->setObjectName("SettingsContent");

    // [页面1: 外观]
    QWidget* pageAppearance = new QWidget();
    QVBoxLayout* lay1 = new QVBoxLayout(pageAppearance);
    lay1->setContentsMargins(30, 20, 30, 20);

    QGroupBox* grpTheme = new QGroupBox(QString::fromLocal8Bit("主题设置"));
    QHBoxLayout* themeLayout = new QHBoxLayout(grpTheme);
    comboTheme = new QComboBox();
    comboTheme->addItems({ QString::fromLocal8Bit("深色主题 (Dark)"), QString::fromLocal8Bit("亮色主题 (Light)") });
    connect(comboTheme, SIGNAL(currentIndexChanged(int)), this, SLOT(onThemeChanged(int)));
    themeLayout->addWidget(new QLabel(QString::fromLocal8Bit("界面主题:")));
    themeLayout->addWidget(comboTheme);

    lay1->addWidget(grpTheme);
    lay1->addStretch();

    // [页面2: 账户]
    QWidget* pageAccount = new QWidget();
    QVBoxLayout* lay2 = new QVBoxLayout(pageAccount);
    lay2->addWidget(new QLabel(QString::fromLocal8Bit("账户信息页面")));
    lay2->addStretch();

    // [页面3: 备份]
    QWidget* pageBackup = new QWidget();
    QVBoxLayout* lay3 = new QVBoxLayout(pageBackup);
    lay3->addWidget(new QLabel(QString::fromLocal8Bit("备份设置页面")));
    lay3->addStretch();

    contentStack->addWidget(pageAppearance);
    contentStack->addWidget(pageAccount);
    contentStack->addWidget(pageBackup);

    layout->addWidget(navList);
    layout->addWidget(contentStack, 1);
}

void SettingsDialog::applyStyles() {
    QString qss = R"(
        QDialog { background-color: #2d2d30; }
        
        QListWidget#SettingsNav {
            background-color: #252526;
            border-right: 1px solid #3e3e42;
            outline: none;
        }
        QListWidget#SettingsNav::item {
            height: 40px;
            padding-left: 20px;
            border-radius: 5px;
            margin: 5px;
            font-size: 14px;
        }
        QListWidget#SettingsNav::item:hover {
            background-color: #3e3e42;
        }
        QListWidget#SettingsNav::item:selected {
            background-color: #007acc;
            color: white;
            font-weight: bold;
        }

        QWidget#SettingsContent {
            background-color: #2d2d30;
        }
        QGroupBox {
            border: 1px solid #3e3e42;
            border-radius: 5px;
            margin-top: 15px;
        }
        QGroupBox::title {
            subcontrol-origin: margin;
            subcontrol-position: top left;
            padding: 0 5px;
            color: #888888;
        }
    )";
    this->setStyleSheet(qss);
}

void SettingsDialog::onThemeChanged(int index) {
    emit themeChanged(index == 0); // 0=深色, 1=亮色
}