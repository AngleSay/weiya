#pragma once
#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>

namespace dc::treasure {

// 中国大陆手机号运营商（号段按工信部初始分配；携号转网后号段与实际运营商可能不一致）
enum class Carrier {
    Mobile,    // 中国移动
    Unicom,    // 中国联通
    Telecom,   // 中国电信
    Broadnet   // 中国广电（原任务表述“光电”，实际为第四家基础运营商中国广电，192 号段）
};

struct CarrierInfo {
    Carrier     carrier;
    QString     key;        // 内部标识
    QString     name;       // 展示名
    QStringList prefixes;   // 3 位号段
};

struct GeneratedNumber {
    QString number;       // 11 位手机号
    QString carrierName;  // 归属运营商名（按号段初始分配）
};

// 四大运营商号段表（不含 170/171/162/165/167 等虚拟运营商号段，不含卫星 / 物联网专用号段）
const QList<CarrierInfo>& allCarriers();

// 按枚举取运营商名
QString carrierName(Carrier carrier);

// 按 3 位号段反查运营商；未命中返回空字符串
QString carrierNameForPrefix(const QString& prefix3);

// 生成一个未落入 used 集合的号码；号段资源穷尽（理论上不会发生）时返回空串
QString generateNumber(Carrier carrier, QSet<QString>& used);

// 批量生成：在所选运营商间轮转分配，批次内与历史结果统一去重
QList<GeneratedNumber> generateNumbers(const QList<Carrier>& carriers,
                                       int count,
                                       QSet<QString>& used);

// 中国大陆手机号格式校验：1 开头，第二位 3-9，共 11 位数字
bool isValidMobileNumber(const QString& number);

} // namespace dc::treasure
