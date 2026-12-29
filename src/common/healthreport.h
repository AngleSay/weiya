#pragma once

#include <QString>
#include <QList>
#include "resultitem.h"

namespace dc {

// 一键深度体检报告：汇总系统版本、磁盘占用、自启负载、后台驻留、风险项，
// 导出为可保存的 HTML 或 Markdown。
class HealthReport {
public:
    struct Options {
        bool html = true; // true=HTML，false=Markdown
    };

    // 依据当前扫描条目与系统信息生成报告文本；items 为全部结果条目。
    static QString generate(const QList<ResultItem>& items, const Options& opt);

    // 弹出保存对话框并写入报告文件；返回保存路径（取消/失败返回空串）。
    static QString exportToFile(const QList<ResultItem>& items, QWidget* parent);
};

} // namespace dc
