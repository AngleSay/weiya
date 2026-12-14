#pragma once
#include <QString>
#include <QStringList>
#include "resultitem.h"
#include "cleaner.h"

namespace dc {

// 软件卸载与残留清理：先调用官方卸载器，再清理注册表卸载项、缓存 / 配置目录、
// 开始菜单快捷方式与开机启动项。所有删除均限定在该软件明确对应的范围内。
class Uninstaller {
public:
    // 启动官方卸载器（分离进程）。返回是否成功拉起。
    bool runOfficialUninstall(const ResultItem& app);

    // 清理卸载残留：注册表卸载项、残留目录、开始菜单快捷方式、启动项。
    CleanReport purgeResidual(const ResultItem& app);

private:
    // 开始菜单 / 启动文件夹下按软件名匹配到的快捷方式路径。
    QStringList findShortcuts(const QString& displayName) const;
    // 移除与该软件关联的注册表 Run 启动项与启动文件夹快捷方式。
    void removeStartupEntries(const ResultItem& app, CleanReport& report);
    // 路径是否落在允许清理的范围内（排除系统目录 / 盘根 / 用户壳目录）。
    static bool isCleanableResidual(const QString& path, const ResultItem& app);
};

} // namespace dc
