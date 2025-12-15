#pragma once
#include <QWidget>
#include <QLineEdit>
#include <QTextEdit>
#include <QComboBox>

class PageUtilities : public QWidget {
    Q_OBJECT
public:
    explicit PageUtilities(QWidget* parent = nullptr);

private slots:
    void onBtnGenUUID();
    void onBtnCalcHash();

private:
    void initUI();

    // UUID 部分
    QLineEdit* leUuid;

    // Hash 部分
    QLineEdit* leHashInput;
    QComboBox* comboHashType; // MD5, SHA1, SHA256
    QLineEdit* leHashOutput;
};