#include "riskassessor.h"

namespace dc {

RiskLevel assessRisk(const ResultItem& item, QString* reasonOut)
{
    // 红线：个人资料永不自动清理，不可勾选
    if (item.category == Category::ProtectedData) {
        if (reasonOut) *reasonOut = "受保护：个人资料（书签/密码/聊天记录/文档），不参与自动清理，避免误删。";
        return RiskLevel::Locked;
    }

    // 进程 / 启动项：跟随 Advice
    if (item.category == Category::RunningProcess) {
        if (item.advice == Advice::Keep) {
            if (reasonOut) *reasonOut = "关键进程：系统关键组件或安全软件，结束可能导致功能异常或失防，建议保留。";
            return RiskLevel::Locked;
        }
        if (item.advice == Advice::Disable) {
            if (reasonOut) *reasonOut = "可按需禁用：更新代理/助手/托盘类常驻，非系统必需；结束前确认未在同步或下载。";
            return RiskLevel::Caution;
        }
        if (reasonOut) *reasonOut = "普通进程：用途需人工确认，结束前请确认未在使用其功能或保存数据。";
        return RiskLevel::Caution;
    }
    if (item.category == Category::StartupEntry) {
        if (item.advice == Advice::Keep) {
            if (reasonOut) *reasonOut = "关键启动项：系统或安全软件自启，禁用可能影响功能或开机安全，建议保留。";
            return RiskLevel::Locked;
        }
        if (reasonOut) *reasonOut = "自启项：开机随系统拉起，禁用前请确认用途；禁用不删除程序，可随时恢复。";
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
        if (reasonOut) *reasonOut = "可安全清理：可再生缓存/临时文件，删除后系统或应用会自动重建，不影响账号与个人文件。";
        return RiskLevel::Safe;
    case SubCategory::ChatCache:
        if (reasonOut) *reasonOut = "可安全清理：聊天软件图片/文件缓存，不含聊天记录与账号信息，可按需清理。";
        return RiskLevel::Safe;
    case SubCategory::RegOrphan:
        if (reasonOut) *reasonOut = "可安全清理：软件卸载残留注册表项，删除前已自动导出 .reg 备份，可还原。";
        return RiskLevel::Safe;
    case SubCategory::PrivacyTrace:
        if (reasonOut) *reasonOut = "需确认：访问/最近使用痕迹，清理不影响账号与文件，但属个人使用记录，由你确认后再删。";
        return RiskLevel::Caution;
    case SubCategory::EmptyFolder:
        if (reasonOut) *reasonOut = "可安全清理：空目录不含文件，删除不影响已有数据；系统占位目录已自动排除。";
        return RiskLevel::Safe;
    default:
        break;
    }

    // 需要人工判断的：闲置、大文件、重复文件、已安装软件
    switch (item.category) {
    case Category::IdleFile:
        if (reasonOut) *reasonOut = "需确认：久未使用的文件，可能是旧素材/安装包；确认不再需要后再删除，误删可从回收站恢复。";
        return RiskLevel::Caution;
    case Category::LargeFile:
        if (reasonOut) *reasonOut = "需确认：占用较大的文件，请先确认用途（安装包/素材/视频），避免误删工作文件。";
        return RiskLevel::Caution;
    case Category::DuplicateFile:
        if (item.subCategory == SubCategory::SimilarImage) {
            if (reasonOut) *reasonOut = "需确认：感知哈希近似的图片（可能不同压缩/裁剪/表情变体），保留最新版本后可核对其余；建议人工确认后再删。";
        } else if (reasonOut) {
            *reasonOut = "需确认：内容相同的副本，保留优先级高的原件后可清理其余；建议核对后再删。";
        }
        return RiskLevel::Caution;
    case Category::InstalledApp:
        if (reasonOut) *reasonOut = "需确认：已安装软件，请勿直接删目录；建议走官方卸载流程，避免残留与注册表问题。";
        return RiskLevel::Caution;
    default:
        break;
    }

    if (reasonOut) *reasonOut = "需人工确认：规则未能判定其安全性，请结合路径与用途判断后再清理。";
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
