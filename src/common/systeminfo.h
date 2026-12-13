#pragma once
#include <QString>

namespace dc::sysinfo {

struct SysInfo {
    QString osCaption;       // 操作系统名称与版本
    QString osBuild;        // 系统内部版本号
    QString arch;           // CPU 架构
    QString manufacturer;   // 整机制造商（原始值）
    QString model;          // 整机型号（原始值）
    QString vendor;         // 归类后的厂商系（小米/红米、联想、华为…）
};

// 采集当前系统与整机信息；Windows 下读取注册表，其他平台退回 QSysInfo。
SysInfo collect();

// 根据制造商 / 型号关键词归类厂商系
QString classifyVendor(const QString& manufacturer, const QString& model);

} // namespace dc::sysinfo
