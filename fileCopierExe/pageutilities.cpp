#include "pageutilities.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QPushButton>
#include <QLabel>
#include <QUuid>
#include <QCryptographicHash>

PageUtilities::PageUtilities(QWidget* parent) : QWidget(parent) {
    initUI();
}

void PageUtilities::initUI() {
    QVBoxLayout* layout = new QVBoxLayout(this);

    // 1. UUID 生成器
    QGroupBox* grpUuid = new QGroupBox(QString::fromLocal8Bit("GUID/UUID 生成器"));
    QHBoxLayout* layUuid = new QHBoxLayout(grpUuid);

    leUuid = new QLineEdit();
    leUuid->setReadOnly(true);
    QPushButton* btnGen = new QPushButton(QString::fromLocal8Bit("生成"));
    connect(btnGen, &QPushButton::clicked, this, &PageUtilities::onBtnGenUUID);

    layUuid->addWidget(leUuid);
    layUuid->addWidget(btnGen);

    // 2. 哈希计算器
    QGroupBox* grpHash = new QGroupBox(QString::fromLocal8Bit("哈希计算器 (MD5/SHA)"));
    QGridLayout* layHash = new QGridLayout(grpHash);

    leHashInput = new QLineEdit();
    leHashInput->setPlaceholderText(QString::fromLocal8Bit("输入字符串..."));

    comboHashType = new QComboBox();
    comboHashType->addItems({ "MD5", "SHA1", "SHA256" });

    QPushButton* btnHash = new QPushButton(QString::fromLocal8Bit("计算"));
    connect(btnHash, &QPushButton::clicked, this, &PageUtilities::onBtnCalcHash);

    leHashOutput = new QLineEdit();
    leHashOutput->setReadOnly(true);

    layHash->addWidget(new QLabel(QString::fromLocal8Bit("输入:")), 0, 0);
    layHash->addWidget(leHashInput, 0, 1);
    layHash->addWidget(comboHashType, 0, 2);
    layHash->addWidget(btnHash, 0, 3);
    layHash->addWidget(new QLabel(QString::fromLocal8Bit("结果:")), 1, 0);
    layHash->addWidget(leHashOutput, 1, 1, 1, 3);

    layout->addWidget(grpUuid);
    layout->addWidget(grpHash);
    layout->addStretch();
}

void PageUtilities::onBtnGenUUID() {
    // 生成带大括号的 GUID
    QString uuid = QUuid::createUuid().toString().toUpper();
    leUuid->setText(uuid);
}

void PageUtilities::onBtnCalcHash() {
    QString text = leHashInput->text();
    QString type = comboHashType->currentText();
    QByteArray data = text.toUtf8();
    QByteArray hash;

    if (type == "MD5") hash = QCryptographicHash::hash(data, QCryptographicHash::Md5);
    else if (type == "SHA1") hash = QCryptographicHash::hash(data, QCryptographicHash::Sha1);
    else if (type == "SHA256") hash = QCryptographicHash::hash(data, QCryptographicHash::Sha256);

    leHashOutput->setText(hash.toHex());
}