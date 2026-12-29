#include "resultitem.h"

namespace dc {

QString categoryName(Category category)
{
    switch (category) {
    case Category::EmptyFolder:    return "空文件夹";
    case Category::JunkFile:       return "垃圾文件";
    case Category::BrowserCache:   return "浏览器缓存";
    case Category::LargeFile:      return "大文件";
    case Category::DuplicateFile:  return "重复文件";
    case Category::IdleFile:       return "闲置文件";
    case Category::InstalledApp:   return "已安装软件";
    case Category::RunningProcess: return "运行进程";
    case Category::StartupEntry:   return "启动项";
    case Category::ProtectedData:   return "个人资料";
    }
    return "未知";
}

QString subCategoryName(SubCategory sub)
{
    switch (sub) {
    case SubCategory::EmptyFolder:    return "空文件夹";
    case SubCategory::TempFile:      return "临时文件";
    case SubCategory::Prefetch:       return "预读取缓存";
    case SubCategory::LogFile:        return "系统日志";
    case SubCategory::CrashDump:      return "崩溃转储";
    case SubCategory::Thumbnail:      return "缩略图缓存";
    case SubCategory::RecycleBin:     return "回收站";
    case SubCategory::BrowserChrome:  return "Chrome 缓存";
    case SubCategory::BrowserEdge:    return "Edge 缓存";
    case SubCategory::BrowserFirefox: return "Firefox 缓存";
    case SubCategory::UpdateCache:    return "Update 缓存";
    case SubCategory::DevCache:       return "开发缓存";
    case SubCategory::BrokenShortcut: return "失效快捷方式";
    case SubCategory::ChatCache:      return "聊天缓存";
    case SubCategory::SiteData:       return "站点数据缓存";
    case SubCategory::RegOrphan:      return "注册表孤儿项";
    case SubCategory::PrivacyTrace:   return "隐私痕迹";
    case SubCategory::LargeFile:      return "大文件";
    case SubCategory::DuplicateFile:  return "重复文件";
    case SubCategory::SimilarImage:  return "相似图片";
    case SubCategory::IdleActive:     return "近期活跃";
    case SubCategory::IdleLow:         return "低频使用";
    case SubCategory::IdleOld:         return "久未使用";
    case SubCategory::IdleStale:       return "长期闲置";
    case SubCategory::InstalledApp:    return "已安装软件";
    case SubCategory::ProcSystem:      return "系统进程";
    case SubCategory::ProcAgent:       return "代理/更新类";
    case SubCategory::ProcUser:         return "用户进程";
    case SubCategory::StartupReg:      return "注册表启动项";
    case SubCategory::StartupFolder:  return "启动文件夹项";
    case SubCategory::StartupTask:    return "计划任务";
    case SubCategory::StartupService: return "系统服务";
    case SubCategory::ProfileBookmark: return "浏览器书签";
    case SubCategory::ProfilePassword: return "保存密码";
    case SubCategory::ProfileCookie:   return "Cookie";
    case SubCategory::ProfileChat:     return "聊天记录";
    case SubCategory::ProfileDoc:      return "工作文档";
    }
    return "未知";
}

QColor subCategoryColor(SubCategory sub)
{
    switch (sub) {
    case SubCategory::EmptyFolder:    return QColor("#9E9E9E");
    case SubCategory::TempFile:      return QColor("#4C8BF5");
    case SubCategory::Prefetch:       return QColor("#26A69A");
    case SubCategory::LogFile:        return QColor("#8D6E63");
    case SubCategory::CrashDump:      return QColor("#EF5350");
    case SubCategory::Thumbnail:      return QColor("#AB47BC");
    case SubCategory::RecycleBin:     return QColor("#FFA726");
    case SubCategory::BrowserChrome:  return QColor("#66BB6A");
    case SubCategory::BrowserEdge:    return QColor("#5C6BC0");
    case SubCategory::BrowserFirefox: return QColor("#FF7043");
    case SubCategory::UpdateCache:    return QColor("#00ACC1");
    case SubCategory::DevCache:       return QColor("#7E57C2");
    case SubCategory::BrokenShortcut: return QColor("#9E9E9E");
    case SubCategory::ChatCache:      return QColor("#43A047");
    case SubCategory::SiteData:       return QColor("#26A69A");
    case SubCategory::RegOrphan:      return QColor("#8D6E63");
    case SubCategory::PrivacyTrace:   return QColor("#795548");
    case SubCategory::LargeFile:      return QColor("#FF7043");
    case SubCategory::DuplicateFile:  return QColor("#EC407A");
    case SubCategory::SimilarImage:  return QColor("#5C6BC0");
    case SubCategory::IdleActive:     return QColor("#4CAF50");
    case SubCategory::IdleLow:        return QColor("#FFC107");
    case SubCategory::IdleOld:        return QColor("#FF9800");
    case SubCategory::IdleStale:      return QColor("#795548");
    case SubCategory::InstalledApp:   return QColor("#607D8B");
    case SubCategory::ProcSystem:      return QColor("#90A4AE");
    case SubCategory::ProcAgent:       return QColor("#FF9800");
    case SubCategory::ProcUser:        return QColor("#4C8BF5");
    case SubCategory::StartupReg:      return QColor("#AB47BC");
    case SubCategory::StartupFolder:   return QColor("#26A69A");
    case SubCategory::StartupTask:     return QColor("#7E57C2");
    case SubCategory::StartupService:  return QColor("#607D8B");
    case SubCategory::ProfileBookmark: return QColor("#1E88E5");
    case SubCategory::ProfilePassword: return QColor("#8E24AA");
    case SubCategory::ProfileCookie:   return QColor("#00897B");
    case SubCategory::ProfileChat:    return QColor("#43A047");
    case SubCategory::ProfileDoc:      return QColor("#FB8C00");
    }
    return QColor("#BDBDBD");
}

QString adviceName(Advice advice)
{
    switch (advice) {
    case Advice::Keep:    return "建议保留";
    case Advice::Disable: return "可禁用";
    case Advice::Caution: return "谨慎判断";
    }
    return "谨慎判断";
}

QString riskName(RiskLevel level)
{
    switch (level) {
    case RiskLevel::Safe:    return "可安全清理";
    case RiskLevel::Caution: return "谨慎确认";
    case RiskLevel::Locked:  return "受保护";
    }
    return "谨慎确认";
}

QColor riskColor(RiskLevel level)
{
    switch (level) {
    case RiskLevel::Safe:    return QColor("#26A69A");
    case RiskLevel::Caution: return QColor("#FFA726");
    case RiskLevel::Locked:  return QColor("#E53935");
    }
    return QColor("#BDBDBD");
}

QString failReasonText(FailReason reason)
{
    switch (reason) {
    case FailReason::InUse:      return "文件被占用，关闭相关应用后重试";
    case FailReason::Permission: return "权限不足，建议以管理员身份运行";
    case FailReason::Missing:    return "文件已不存在";
    case FailReason::Protected:  return "受系统保护，已跳过";
    case FailReason::Unknown:    return "清理失败";
    case FailReason::None:       return "";
    }
    return "清理失败";
}

} // namespace dc
