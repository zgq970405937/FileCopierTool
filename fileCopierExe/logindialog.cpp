#include "logindialog.h"
#include <QVBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QApplication>
#include <QStyle>
#include <QFrame>
#include <QLineEdit> // [修复] 添加头文件

LoginDialog::LoginDialog(QWidget* parent) : QDialog(parent)
{
    initUI();
    applyStyles();
}

void LoginDialog::initUI() {
    setWindowFlags(Qt::FramelessWindowHint | Qt::Dialog);
    setAttribute(Qt::WA_TranslucentBackground);
    setFixedSize(360, 420);

    QFrame* mainFrame = new QFrame(this);
    mainFrame->setObjectName("MainFrame");

    QVBoxLayout* layout = new QVBoxLayout(mainFrame);
    layout->setContentsMargins(30, 30, 30, 30);
    layout->setSpacing(20);

    QLabel* title = new QLabel("DevToolbox");
    title->setObjectName("TitleLabel");
    title->setAlignment(Qt::AlignCenter);

    QLabel* subtitle = new QLabel(QString::fromLocal8Bit("欢迎回来"));
    subtitle->setObjectName("SubtitleLabel");
    subtitle->setAlignment(Qt::AlignCenter);

    userEdit = new QLineEdit();
    userEdit->setPlaceholderText(QString::fromLocal8Bit("用户名 (默认: admin)"));
    userEdit->setFixedHeight(40);

    passEdit = new QLineEdit();
    passEdit->setPlaceholderText(QString::fromLocal8Bit("密码 (任意)"));
    passEdit->setEchoMode(QLineEdit::Password);
    passEdit->setFixedHeight(40);

    QPushButton* btnLogin = new QPushButton(QString::fromLocal8Bit("登 录"));
    btnLogin->setFixedHeight(45);
    btnLogin->setCursor(Qt::PointingHandCursor);
    connect(btnLogin, &QPushButton::clicked, this, &QDialog::accept);

    layout->addWidget(title);
    layout->addWidget(subtitle);
    layout->addSpacing(20);
    layout->addWidget(userEdit);
    layout->addWidget(passEdit);
    layout->addSpacing(10);
    layout->addWidget(btnLogin);

    QVBoxLayout* mainDialogLayout = new QVBoxLayout(this);
    mainDialogLayout->addWidget(mainFrame);
    mainDialogLayout->setContentsMargins(0, 0, 0, 0);
}

void LoginDialog::applyStyles() {
    QString qss = R"(
        QFrame#MainFrame { background-color: #252526; border-radius: 12px; border: 1px solid #3e3e42; }
        QLabel#TitleLabel { font-size: 32px; font-weight: 900; color: #007acc; }
        QLabel#SubtitleLabel { font-size: 16px; color: #888888; }
        QLineEdit { background-color: #3c3c3c; border: 1px solid #3c3c3c; border-radius: 5px; color: #cccccc; padding: 0 10px; font-size: 14px; }
        QLineEdit:focus { border: 1px solid #007acc; }
        QPushButton { background-color: #007acc; color: white; border: none; border-radius: 5px; font-size: 16px; font-weight: bold; }
        QPushButton:hover { background-color: #1187dd; }
        QPushButton:pressed { background-color: #0062a3; }
    )";
    this->setStyleSheet(qss);
}

QString LoginDialog::getUsername() const {
    return userEdit->text();
}