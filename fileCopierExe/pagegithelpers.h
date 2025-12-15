#pragma once
#include <QWidget>
#include <QCheckBox>
#include <QTextEdit>

class PageGitHelpers : public QWidget {
    Q_OBJECT
public:
    explicit PageGitHelpers(QWidget* parent = nullptr);

private slots:
    void onBtnGenerateIgnore();

private:
    void initUI();
    QCheckBox* chkVS;
    QCheckBox* chkQt;
    QCheckBox* chkCpp;
    QTextEdit* txtOutput;
};