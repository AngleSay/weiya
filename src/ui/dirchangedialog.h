#pragma once
#include <QDialog>
#include "common/dirsnapshot.h"

class QTableWidget;
class QLabel;

namespace dc {

// 目录占用变化对比对话框：展示两次扫描之间各顶层目录的新增 / 增长 / 缩小 / 消失。
class DirChangeDialog : public QDialog {
    Q_OBJECT
public:
    explicit DirChangeDialog(const QList<DirChange>& changes, QWidget* parent = nullptr);

private:
    QTableWidget* table_  = nullptr;
    QLabel*       summary_ = nullptr;
};

} // namespace dc
