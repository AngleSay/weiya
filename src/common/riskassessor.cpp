#include "riskassessor.h"

namespace dc {

RiskLevel assessRisk(const ResultItem& item, QString* reasonOut)
{
    // 红线：个人资料永不自动清理，不可勾选
    if (item.category == Category::ProtectedData) {
        if (reasonOut) *reasonOut = "个人资料，默认受保护不参与清理";
        return RiskLevel::Locked;
    }

    // 进程 / 启动项：跟随 Advice
    if (item.category == Category::RunningProcess) {
        if (item.advice == Advice::Keep) {
            if (reasonOut) *reasonOut = "系统关键或安全进程，建议保留";
            return RiskLevel::Locked;
        }
        if (item.advice == Advice::Disable) {
            if (reasonOut) *reasonOut = "代理/更新类，可按需禁用";
            return RiskLevel::Caution;
        }
        if (reasonOut) *reasonOut = "普通进程，结束前请确认未在使用";
        return RiskLevel::Caution;
    }
    if (item.category == Category::StartupEntry) {
        if (item.advice == Advice::Keep) {
            if (reasonOut) *reasonOut = "关键启动项，建议保留";
            return RiskLevel::Locked;
        }
        if (reasonOut) *reasonOut = "开机自启项，禁用前请确认用途";
        return RiskLevel::Caution;
    }

    // 可再生缓存类：删除后应用/系统会自动重建，安全档
    switch (item.subCategory) {
    case SubCategory::TempFile:
    case SubCategory::Prefetch:
    case SubCategory::LogFile:
    case SubCategory::CrashDump:
    case SubCategory::Thumbnail:
    case SubCategory::BrowserChrome:
    case SubCategory::BrowserEdge:
    case SubCategory::BrowserFirefox:
    case SubCategory::UpdateCache:
    case SubCategory::DevCache:
    case SubCategory::SiteData:
    case SubCategory::BrokenShortcut:
    case SubCategory::RecycleBin:
        if (reasonOut) *reasonOut = "可再生缓存/临时文件，删除后自动重建";
        return RiskLevel::Safe;
    case SubCategory::ChatCache:
        if (reasonOut) *reasonOut = "聊天软件缓存（不含聊天记录），可清理";
        return RiskLevel::Safe;
    case SubCategory::RegOrphan:
        if (reasonOut) *reasonOut = "注册表卸载残留，已自动备份可还原";
        return RiskLevel::Safe;
    case SubCategory::PrivacyTrace:
        if (reasonOut) *reasonOut = "访问痕迹，不影响账号与文件";
        return RiskLevel::Caution;
    case SubCategory::EmptyFolder:
        if (reasonOut) *reasonOut = "空文件夹，可安全删除";
        return RiskLevel::Safe;
    default:
        break;
    }

    // 需要人工判断的：闲置、大文件、重复文件、已安装软件
    switch (item.category) {
    case Category::IdleFile:
        if (reasonOut) *reasonOut = "久未使用，确认不再需要后再删除";
        return RiskLevel::Caution;
    case Category::LargeFile:
        if (reasonOut) *reasonOut = "占用较大文件，请人工确认用途";
        return RiskLevel::Caution;
    case Category::DuplicateFile:
        if (reasonOut) *reasonOut = "重复副本，保留原件后可清理其余";
        return RiskLevel::Caution;
    case Category::InstalledApp:
        if (reasonOut) *reasonOut = "已安装软件，建议走官方卸载流程";
        return RiskLevel::Caution;
    default:
        break;
    }

    if (reasonOut) *reasonOut = "建议人工确认后清理";
    return RiskLevel::Caution;
}

void applyRiskAssessment(QList<ResultItem>& items)
{
    for (auto& it : items) {
        QString reason;
        it.risk = assessRisk(it, &reason);
        it.riskReason = reason;
        // 安全档默认勾选；谨慎档不预勾；锁定档不可勾选
        it.selected = (it.risk == RiskLevel::Safe);
    }
}

} // namespace dc
