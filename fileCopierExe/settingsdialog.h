#pragma once
#include <QDialog>

// Ç°ÖÃÉùÃ÷
class QListWidget;
class QStackedWidget;
class QComboBox;

class SettingsDialog : public QDialog
{
    Q_OBJECT
public:
    explicit SettingsDialog(QWidget* parent = nullptr);
signals:
    void themeChanged(bool isDark);
private slots:
    void onThemeChanged(int index);
private:
    void initUI();
    void applyStyles();
    QListWidget* navList;
    QStackedWidget* contentStack;
    QComboBox* comboTheme;
};