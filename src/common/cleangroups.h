#pragma once
#include <QString>
#include <QColor>
#include "resultitem.h"

namespace dc {

// MangoDisk 风格的深清理展示分组：把现有扫描条目归并到 8 个可读大类，
// 仅用于首页/清理页分组卡片与聚合展示，不改变底层扫描与风险判定。
enum class CleanGroup {
    UserCache = 0,    // 用户缓存：临时文件 / 预读取 / 缩略图 / 回收站 / 日志 / 转储 / 更新缓存 / 失效快捷方式 / 隐私痕迹
    AppCache,         // 应用缓存：聊天缓存、站点可再生数据
    BrowserData,      // 浏览器数据：Chrome / Edge / Firefox 缓存
    DevTools,         // 开发工具缓存：npm/pip/gradle/maven/yarn/go 等
    ContainerCache,   // 容器缓存：Docker / WSL 镜像与层
    BuildArtifact,    // 项目构建产物：build / target / dist / out 等中间产物
    AiTool,           // AI 工具：客户端 / 运行时缓存
    AiModel           // AI 模型：本地大模型 / 向量库 / 素材模型
};

struct CleanGroupMeta {
    QString name;
    QColor  color;
};

// 单条条目归入哪个深清理分组。
CleanGroup groupOf(const ResultItem& item);

const CleanGroupMeta& groupMeta(CleanGroup group);
int groupCount();

// 路径关键词识别（供 groupOf 与扫描规则复用）。
bool pathMatchesAiModel(const QString& path);
bool pathMatchesAiTool(const QString& path);
bool pathMatchesContainer(const QString& path);
bool pathMatchesBuildArtifact(const QString& path);

} // namespace dc
