#include "processadvice.h"
#include "feedbackstore.h"

#include <QRegularExpression>
#include <QFileInfo>

namespace dc::advice {

namespace {

// 系统关键进程与安全软件白名单：命中即直接锁 Keep，不参与加权下调。
bool isKeepName(const QString& n)
{
    static const QStringList keepNames = {
        "system", "system idle process", "idle", "registry", "smss", "csrss",
        "wininit", "winlogon", "services", "lsass", "svchost", "explorer", "dwm",
        "taskhostw", "runtimebroker", "searchhost", "startmenuexperiencehost",
        "shellexperiencehost", "conhost", "fontdrvhost", "spoolsv", "sihost",
        "securityhealthservice", "msmpeng", "mpeng", "defender", "antimalware",
        "securityhealth", "360", "huorong", "hipstray", "rstray", "qqpc", "ksafe",
        "kxetray", "kwatch", "wsctrl"
    };
    for (const QString& k : keepNames) if (n.contains(k)) return true;
    return false;
}

// 厂商自家配套进程（驱动 / 控温 / 键鼠 / 控制中心）：默认谨慎，不自动结束。
bool vendorMatched(const QString& n, const QString& p, const QString& c)
{
    static const QStringList vendorHints = {
        "xiaomi", "redmi", "lenovo", "thinkpad", "thinkbook", "yoga", "legion",
        "huawei", "honor", "matebook", "dell", "hewlett", "hp", "asus", "rog",
        "acer", "msi", "micro-star", "hasee"
    };
    for (const QString& v : vendorHints)
        if (n.contains(v) || p.contains(v) || c.contains(v)) return true;
    return false;
}

// agent / 更新代理 / 助手 / 托盘类：可禁用候选。
bool disableMatched(const QString& n, const QString& p)
{
    static const QStringList agentHints = {
        "agent", "updater", "update", "helper", "assistant", "tray", "buddy",
        "notifier", "notify", "sync", "crashpad", "observer", "daemon", "monitor"
    };
    for (const QString& a : agentHints)
        if (n.contains(a) || p.contains(a)) return true;
    return false;
}

bool inWindowsSystemDir(const QString& p)
{
    static const QRegularExpression winSys(
        "^(\\\\windows\\\\|[a-z]:\\\\windows\\\\|\\\\program files\\\\)");
    return winSys.match(p).hasMatch();
}

} // namespace

ScoreResult scoreNecessity(const ScoreInput& in)
{
    const QString n = in.exeName.toLower();
    const QString p = in.imagePath.toLower();
    const QString c = in.companyName.toLower();
    ScoreResult out;

    // 1) 显式白名单：系统关键 / 安全软件 → 满分保留。
    if (isKeepName(n)) {
        out.advice = Advice::Keep;
        out.score = 96;
        out.reason = "系统关键或安全软件进程，结束可能导致功能异常或失防。";
        return out;
    }

    // 2) 系统目录 + 微软出品：视为系统组件，高分保留。
    const bool msSystem = c.contains("microsoft") && inWindowsSystemDir(p);
    if (msSystem) {
        out.advice = Advice::Keep;
        out.score = 90;
        out.reason = "微软系统组件，位于系统目录，建议保留。";
        return out;
    }

    // 多维加权基线 50 分，按下列维度上调 / 下调。
    int score = 50;
    QStringList reasons;

    // 维度 A：所在目录（程序/系统目录更可能是必需组件；用户目录更可能是可选项）
    if (inWindowsSystemDir(p)) { score += 14; reasons << "位于系统/程序目录"; }
    else if (p.contains("\\program files") || p.contains("\\program files (x86)")) {
        score += 8; reasons << "位于已安装程序目录";
    } else if (p.contains("\\appdata\\roaming") || p.contains("\\appdata\\local\\temp")) {
        score -= 6; reasons << "位于用户数据/临时目录";
    }

    // 维度 B：厂商归属（有明确厂商归属上调；无厂商信息下调）
    const bool vendor = vendorMatched(n, p, c);
    if (vendor) { score += 10; reasons << "硬件/整机厂商配套组件"; }
    if (in.signedKnown && !c.isEmpty()) { score += 6; reasons << QString("发布者：%1").arg(in.companyName); }
    else if (c.isEmpty()) { score -= 4; reasons << "缺少发布者信息"; }

    // 维度 C：启动来源（服务 > 计划任务 > 注册表 > 启动文件夹；服务更接近系统必需）
    if (in.sourceType == "service") { score += 12; reasons << "以系统服务方式自启"; }
    else if (in.sourceType == "task") { score += 5; reasons << "计划任务触发"; }
    else if (in.sourceType == "registry") { score += 0; }
    else if (in.sourceType == "folder") { score -= 4; reasons << "启动文件夹自启"; }

    // 维度 D：内存/驻留占用（占用越高，越需谨慎判断，但不直接等同于可禁用）
    if (in.workingSetBytes >= 256LL * 1024 * 1024) { score += 4; reasons << "内存占用较高"; }
    else if (in.workingSetBytes >= 64LL * 1024 * 1024) { score += 1; }

    // 维度 E：可禁用代理特征（agent/更新/助手/托盘）下调必要性。
    const bool agent = disableMatched(n, p);
    if (agent) { score -= 22; reasons << "更新代理/助手/托盘类常驻进程"; }

    // 厂商配套且不是代理：谨慎保留，避免误杀驱动/控制中心。
    if (vendor && !agent) { score = qMax(score, 66); reasons << "厂商配套，建议保留"; }

    score = qBound(0, score, 100);

    // 用户反馈沉淀：手动保留/删除记录对必要性评分做收敛修正。
    const QString fbKey = (!in.exeName.isEmpty() ? in.exeName : QFileInfo(in.imagePath).fileName()).toLower();
    score = qBound(0, score + FeedbackStore::scoreAdjustment(fbKey), 100);
    out.score = score;

    // 三档：≥75 保留；≤40 可禁用候选；其余人工确认。
    if (score >= 75) {
        out.advice = Advice::Keep;
        out.reason = reasons.isEmpty() ? "必要性较高，建议保留。" : reasons.join("；");
    } else if (score <= 40) {
        out.advice = Advice::Disable;
        out.reason = reasons.isEmpty() ? "非系统必需的常驻项，可按需禁用。" : reasons.join("；");
    } else {
        out.advice = Advice::Caution;
        out.reason = reasons.isEmpty() ? "用途需人工确认，结束前请确认未在使用。" : reasons.join("；");
    }
    return out;
}

Advice classify(const QString& exeName, const QString& imagePath,
                const QString& companyName)
{
    ScoreInput in;
    in.exeName = exeName;
    in.imagePath = imagePath;
    in.companyName = companyName;
    in.sourceType = "running";
    return scoreNecessity(in).advice;
}

} // namespace dc::advice
