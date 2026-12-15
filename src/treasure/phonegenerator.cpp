#include "phonegenerator.h"

#include <QRandomGenerator>
#include <QRegularExpression>

namespace dc::treasure {

namespace {

// 134 号段中 1349 为卫星电话专用，普通移动号段第 4 位限定 0-8
const QRegularExpression kMobileRegex(QStringLiteral("^1[3-9]\\d{9}$"));

QList<CarrierInfo> buildCarriers()
{
    return {
        {Carrier::Mobile,  "mobile",  "中国移动",
         {"134", "135", "136", "137", "138", "139", "147", "150", "151", "152",
          "157", "158", "159", "172", "178", "182", "183", "184", "187", "188",
          "195", "197", "198"}},
        {Carrier::Unicom,  "unicom",  "中国联通",
         {"130", "131", "132", "145", "155", "156", "166", "175", "176", "185",
          "186", "196"}},
        {Carrier::Telecom, "telecom", "中国电信",
         {"133", "149", "153", "173", "177", "180", "181", "189", "190", "191",
          "193", "199"}},
        {Carrier::Broadnet, "broadnet", "中国广电",
         {"192"}},
    };
}

const CarrierInfo* infoFor(Carrier carrier)
{
    const QList<CarrierInfo>& all = allCarriers();
    for (const CarrierInfo& info : all) {
        if (info.carrier == carrier) return &info;
    }
    return nullptr;
}

} // namespace

const QList<CarrierInfo>& allCarriers()
{
    static const QList<CarrierInfo> all = buildCarriers();
    return all;
}

QString carrierName(Carrier carrier)
{
    const CarrierInfo* info = infoFor(carrier);
    return info ? info->name : QString();
}

QString carrierNameForPrefix(const QString& prefix3)
{
    if (prefix3.size() != 3) return {};
    for (const CarrierInfo& info : allCarriers()) {
        if (info.prefixes.contains(prefix3)) return info.name;
    }
    return {};
}

QString generateNumber(Carrier carrier, QSet<QString>& used)
{
    const CarrierInfo* info = infoFor(carrier);
    if (!info || info->prefixes.isEmpty()) return {};

    auto* rng = QRandomGenerator::global();

    // 单运营商号段资源约 10^8 × 号段数，冲突概率极低；限定重试次数避免极端情况下死循环
    constexpr int kMaxRetries = 200;
    for (int attempt = 0; attempt < kMaxRetries; ++attempt) {
        const QString prefix = info->prefixes.at(rng->bounded(info->prefixes.size()));
        QString suffix;
        suffix.reserve(8);
        for (int i = 0; i < 8; ++i) {
            suffix.append(QLatin1Char('0' + rng->bounded(10)));
        }

        // 134 号段排除 1349 卫星电话：第 4 位必须为 0-8
        if (prefix == QLatin1String("134") && suffix.at(0) == QLatin1Char('9')) {
            suffix.replace(0, 1, QString::number(rng->bounded(9)));
        }

        const QString number = prefix + suffix;
        if (!used.contains(number)) {
            used.insert(number);
            return number;
        }
    }
    return {};
}

QList<GeneratedNumber> generateNumbers(const QList<Carrier>& carriers,
                                      int count,
                                      QSet<QString>& used)
{
    QList<GeneratedNumber> out;
    if (carriers.isEmpty() || count <= 0) return out;

    // 轮转分配，保证多运营商时结果大致均匀
    int carrierIdx = 0;
    int guard = count * 20; // 去重冲突时的总重试上限
    while (out.size() < count && guard-- > 0) {
        const Carrier carrier = carriers.at(carrierIdx % carriers.size());
        carrierIdx++;
        const QString number = generateNumber(carrier, used);
        if (number.isEmpty()) continue;
        out.append({number, carrierName(carrier)});
    }
    return out;
}

bool isValidMobileNumber(const QString& number)
{
    return kMobileRegex.match(number).hasMatch();
}

} // namespace dc::treasure
