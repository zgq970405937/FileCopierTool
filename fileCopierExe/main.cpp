#include "fileCopierExe.h"
#include "logindialog.h" // 引入登录框
#include <QtWidgets/QApplication>
#include <QMessageBox>

int main(int argc, char* argv[])
{
    QApplication a(argc, argv);

    // 1. 显示登录对话框
    LoginDialog login;
    if (login.exec() == QDialog::Accepted) {
        // 2. 登录成功，显示主窗口
        // 这里可以做密码验证
        QString user = login.getUsername();
        if (user == "admin" || user.isEmpty()) { // 简单验证
            fileCopierExe w;
            w.show();
            return a.exec();
        }
        else {
            QMessageBox::warning(nullptr, "Error", "用户名或密码错误");
            return 1;
        }
    }

    return 0; // 用户取消登录
}