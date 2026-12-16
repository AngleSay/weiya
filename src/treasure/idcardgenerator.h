#pragma once
#include <QList>
#include <QSet>
#include <QString>

namespace dc::treasure {

// 性别选择（身份证第 17 位：奇数男、偶数女）
enum class Gender {
    Random,   // 随机
    Male,     // 男
    Female    // 女
};

struct RegionInfo {
    QString code2;  // 省级 2 位行政区划代码
    QString name;   // 省级名称
};

struct GeneratedIdCard {
    QString number;     // 18 位身份证号（含校验位）
    QString regionName; // 省份名称
    QString birthDate;   // 出生日期 YYYY-MM-DD
    QString genderName; // 性别：男 / 女
};

// 省级行政区划代码表（仅用于随机占位，不代表真实户籍地）
const QList<RegionInfo>& allRegions();

// 按性别枚举取展示名
QString genderName(Gender gender);

// 计算 18 位身份证最后一位校验码（前 17 位为数字串）
QString checkDigit(const QString& first17);

// 批量生成：在所选性别 / 年龄区间内随机，批次内与历史结果统一去重
QList<GeneratedIdCard> generateIdCards(Gender gender,
                                       int minAge,
                                       int maxAge,
                                       int count,
                                       QSet<QString>& used);

// 18 位身份证号格式与校验位校验
bool isValidIdCard(const QString& id);

} // namespace dc::treasure
