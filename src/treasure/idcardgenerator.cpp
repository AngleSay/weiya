#include "idcardgenerator.h"

#include <QDate>
#include <QRandomGenerator>
#include <QRegularExpression>

namespace dc::treasure {

namespace {

// 校验位权重（GB 11643-1999）
const int kWeights[17] = {7, 9, 10, 5, 8, 4, 2, 1, 6, 3, 7, 9, 10, 5, 8, 4, 2};
// 余数 0-11 对应的校验字符
const QString kCheckMap = QStringLiteral("10X98765432");

const QRegularExpression kIdRegex(QStringLiteral("^\\d{17}[\\dXx]$"));

} // namespace

const QList<RegionInfo>& allRegions()
{
    static const QList<RegionInfo> regions = {
        {"11", QStringLiteral("北京市")},       {"12", QStringLiteral("天津市")},
        {"13", QStringLiteral("河北省")},       {"14", QStringLiteral("山西省")},
        {"15", QStringLiteral("内蒙古自治区")}, {"21", QStringLiteral("辽宁省")},
        {"22", QStringLiteral("吉林省")},       {"23", QStringLiteral("黑龙江省")},
        {"31", QStringLiteral("上海市")},       {"32", QStringLiteral("江苏省")},
        {"33", QStringLiteral("浙江省")},       {"34", QStringLiteral("安徽省")},
        {"35", QStringLiteral("福建省")},       {"36", QStringLiteral("江西省")},
        {"37", QStringLiteral("山东省")},       {"41", QStringLiteral("河南省")},
        {"42", QStringLiteral("湖北省")},       {"43", QStringLiteral("湖南省")},
        {"44", QStringLiteral("广东省")},       {"45", QStringLiteral("广西壮族自治区")},
        {"46", QStringLiteral("海南省")},       {"50", QStringLiteral("重庆市")},
        {"51", QStringLiteral("四川省")},       {"52", QStringLiteral("贵州省")},
        {"53", QStringLiteral("云南省")},       {"54", QStringLiteral("西藏自治区")},
        {"61", QStringLiteral("陕西省")},       {"62", QStringLiteral("甘肃省")},
        {"63", QStringLiteral("青海省")},       {"64", QStringLiteral("宁夏回族自治区")},
        {"65", QStringLiteral("新疆维吾尔自治区")},
    };
    return regions;
}

QString genderName(Gender gender)
{
    switch (gender) {
    case Gender::Male:   return QStringLiteral("男");
    case Gender::Female: return QStringLiteral("女");
    case Gender::Random:  return QStringLiteral("随机");
    }
    return {};
}

QString checkDigit(const QString& first17)
{
    if (first17.size() != 17) return {};
    int sum = 0;
    for (int i = 0; i < 17; ++i) {
        sum += first17.at(i).digitValue() * kWeights[i];
    }
    return QString(kCheckMap.at(sum % 11));
}

QList<GeneratedIdCard> generateIdCards(Gender gender,
                                      int minAge,
                                      int maxAge,
                                      int count,
                                      QSet<QString>& used)
{
    QList<GeneratedIdCard> out;
    if (count <= 0) return out;
    if (minAge > maxAge) qSwap(minAge, maxAge);

    auto* rng = QRandomGenerator::global();
    const QList<RegionInfo>& regions = allRegions();
    const QDate today = QDate::currentDate();

    int guard = count * 200;
    while (out.size() < count && guard-- > 0) {
        const RegionInfo region = regions.at(rng->bounded(regions.size()));

        // 出生日期：年龄落在 [minAge, maxAge]，月日随机且校验为合法日期
        const int age = minAge + rng->bounded(maxAge - minAge + 1);
        const int year = today.year() - age;
        const int month = 1 + rng->bounded(12);
        const int maxDay = QDate(year, month, 1).daysInMonth();
        const int day = 1 + rng->bounded(maxDay);
        const QDate birth(year, month, day);
        if (!birth.isValid()) continue;

        // 第 17 位奇偶决定性别
        bool wantMale;
        if (gender == Gender::Male) wantMale = true;
        else if (gender == Gender::Female) wantMale = false;
        else wantMale = rng->bounded(2) == 0;

        int seq1 = rng->bounded(100);
        int seq2;
        if (wantMale) {
            seq2 = 1 + 2 * rng->bounded(5);   // 1/3/5/7/9
        } else {
            seq2 = 2 * rng->bounded(5);        // 0/2/4/6/8
        }

        const QString city = QStringLiteral("%1").arg(1 + rng->bounded(20), 2, 10, QLatin1Char('0'));
        const QString county = QStringLiteral("%1").arg(1 + rng->bounded(20), 2, 10, QLatin1Char('0'));
        const QString region6 = region.code2 + city + county;
        const QString birth8 = birth.toString(QStringLiteral("yyyyMMdd"));
        const QString seq3 = QStringLiteral("%1%2").arg(seq1, 2, 10, QLatin1Char('0')).arg(seq2);

        const QString first17 = region6 + birth8 + seq3;
        const QString number = first17 + checkDigit(first17);
        if (used.contains(number)) continue;
        used.insert(number);

        GeneratedIdCard card;
        card.number = number;
        card.regionName = region.name;
        card.birthDate = birth.toString(QStringLiteral("yyyy-MM-dd"));
        card.genderName = wantMale ? QStringLiteral("男") : QStringLiteral("女");
        out.append(card);
    }
    return out;
}

bool isValidIdCard(const QString& id)
{
    if (!kIdRegex.match(id).hasMatch()) return false;
    return checkDigit(id.left(17)) == id.right(1).toUpper();
}

} // namespace dc::treasure
