#pragma once
#include <QDialog>

// Ç°ÖÃÉùÃ÷
class QLineEdit;

class LoginDialog : public QDialog {
    Q_OBJECT
public:
    explicit LoginDialog(QWidget* parent = nullptr);
    QString getUsername() const;
private:
    void initUI();
    void applyStyles();
    QLineEdit* userEdit;
    QLineEdit* passEdit;
};