#pragma once
#include <QString>
#include <QList>
#include "resultitem.h"

namespace dc::rules {

// 一条垃圾扫描目标
struct JunkTarget {
    QString  path;        // 已展开环境变量的绝对路径
    QString  nameFilter;  // 文件名通配（空表示目录内全部）
    QString  description; // 归属说明
    Category category;    // JunkFile / BrowserCache
    SubCategory sub;      // 细分类（用于单独勾选与分布图）
    bool     recursive = false; // 是否递归子目录
};

// 系统临时文件、缓存、日志、崩溃转储、回收站等
QList<JunkTarget> systemJunkTargets();

// 浏览器可再生缓存（Chrome / Edge），不动书签、密码、登录态
QList<JunkTarget> browserCacheTargets();

// 开发工具可再生缓存（npm / pip / gradle / maven / go 等）
QList<JunkTarget> devCacheTargets();

} // namespace dc::rules
