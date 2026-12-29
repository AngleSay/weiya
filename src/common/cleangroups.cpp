#include "cleangroups.h"

namespace dc {

namespace {
bool containsLower(const QString& path, const QStringList& keys)
{
    const QString p = path.toLower();
    for (const QString& k : keys) if (p.contains(k)) return true;
    return false;
}
} // namespace

bool pathMatchesAiModel(const QString& path)
{
    return containsLower(path, {
        "/models/", "\\models\\", "ollama", "lm studio", "lmstudio",
        "huggingface", ".cache/huggingface", "comfyui/models", "stable-diffusion",
        "gguf", ".safetensors", ".pth", ".ckpt", "vector-store", "vectors"
    });
}

bool pathMatchesAiTool(const QString& path)
{
    return containsLower(path, {
        "chatgpt", "cursor", "copilot", "claude", "aichat", "deepseek",
        "通义", "文心", "kimi", "豆包", " Tongyi"
    });
}

bool pathMatchesContainer(const QString& path)
{
    return containsLower(path, {
        "docker", "\\docker\\", "/docker/", "wsl", "containers",
        "virtual machines", "hyper-v", ".docker"
    });
}

bool pathMatchesBuildArtifact(const QString& path)
{
    return containsLower(path, {
        "/build/", "\\build\\", "/target/", "\\target\\", "/dist/", "\\dist\\",
        "/out/", "\\out\\", "node_modules", ".gradle", "build-output",
        "/cmake-build", "Debug/", "Release/"
    });
}

CleanGroup groupOf(const ResultItem& item)
{
    // 路径关键词优先：AI 模型 / AI 工具 / 容器 / 构建产物
    if (item.category == Category::LargeFile || item.category == Category::DuplicateFile ||
        item.subCategory == SubCategory::SimilarImage) {
        if (pathMatchesAiModel(item.path))   return CleanGroup::AiModel;
        if (pathMatchesAiTool(item.path))    return CleanGroup::AiTool;
        if (pathMatchesContainer(item.path)) return CleanGroup::ContainerCache;
        if (pathMatchesBuildArtifact(item.path)) return CleanGroup::BuildArtifact;
    }

    switch (item.subCategory) {
    case SubCategory::BrowserChrome:
    case SubCategory::BrowserEdge:
    case SubCategory::BrowserFirefox:
    case SubCategory::SiteData:
        return CleanGroup::BrowserData;
    case SubCategory::DevCache:
        return CleanGroup::DevTools;
    case SubCategory::ChatCache:
        return CleanGroup::AppCache;
    case SubCategory::TempFile:
    case SubCategory::Prefetch:
    case SubCategory::LogFile:
    case SubCategory::CrashDump:
    case SubCategory::Thumbnail:
    case SubCategory::RecycleBin:
    case SubCategory::UpdateCache:
    case SubCategory::BrokenShortcut:
    case SubCategory::PrivacyTrace:
        return CleanGroup::UserCache;
    default:
        break;
    }
    return CleanGroup::UserCache;
}

const CleanGroupMeta& groupMeta(CleanGroup group)
{
    static const CleanGroupMeta meta[] = {
        { "用户缓存",   QColor("#5AA0FF") },
        { "应用缓存",   QColor("#48C9E0") },
        { "浏览器数据", QColor("#40C882") },
        { "开发工具",   QColor("#B08CFF") },
        { "容器缓存",   QColor("#F0883E") },
        { "构建产物",   QColor("#E0A458") },
        { "AI 工具",    QColor("#EC6A8D") },
        { "AI 模型",    QColor("#9B7BFF") },
    };
    return meta[static_cast<int>(group)];
}

int groupCount() { return 8; }

} // namespace dc
