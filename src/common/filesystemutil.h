#pragma once
#include <QString>
#include <QStringList>
#include <cstdint>

namespace dc::fsutil {

// 字节数格式化（B/KB/MB/GB）
QString formatSize(qint64 bytes);

// 解析盘符根（"C:" -> "C:/"）；空路径返回空串。
QString driveRoot(const QString& path);

// 卷可用空间（字节）；盘符根无法解析时返回 -1。
qint64 freeBytes(const QString& driveRoot);

// 递归统计目录大小（文件字节之和），失败返回 -1；
// 遍历深度 / 条目数受限（depth 受限，maxEntries 为 0 不限制），避免缓存目录海量小文件拖垮扫描。
qint64 directorySize(const QString& path, int maxDepth = 6, int maxEntries = 40000);

// 判断目录是否为空（既无文件也无子目录）
bool isEmptyDirectory(const QString& path);

// 递归删除目录（先删内容再删目录），返回是否全部成功
bool removeDirectoryRecursive(const QString& path);

// 删除单个文件，返回是否成功
bool removeFile(const QString& path);

// 将文件 / 目录移入回收站（Windows IFileOperation，可撤销）；
// 失败返回 false，调用方再决定是否退回永久删除。非 Windows 平台恒为 false。
bool moveToRecycleBin(const QString& path);

// 列出本机可扫描的盘符 / 根目录
// Windows: C:\ D:\ ...；其他平台: "/" 及其挂载点
QStringList listScannableRoots();

// 遍历型扫描器的用户侧根目录：只覆盖用户主目录、文档/下载/桌面与 AppData 缓存，
// 不遍历系统盘与程序目录，避免在 Windows、Program Files、ProgramData 等深层
// 海量目录上空耗时间。遍历型扫描器（大文件 / 重复文件 / 闲置文件 / 空文件夹）使用。
QStringList listUserScanRoots();

// 路径是否存在且可读
bool existsReadable(const QString& path);

// 解析路径所在盘符 / 卷（Windows: C:、D:；其他平台: "/"）
QString driveOf(const QString& path);

// 是否为系统 / 程序 / 受保护目录（Windows 系统盘下的 Windows、Program Files、
// ProgramData、回收站、系统卷信息等）。遍历型扫描器应对其剪枝，避免误判与无谓遍历。
bool isSystemProtectedDir(const QString& path);

// 是否为 Windows 已知用户壳目录（Desktop/Documents/Downloads/Pictures/Music/
// Videos/Favorites/Links/Saved Games/Contacts/Searches/3D Objects/OneDrive，
// 以及 Public 下的同名目录）。这类目录即使为空也属于系统占位，不应作为垃圾删除。
bool isKnownShellDir(const QString& path);

// 是否为扫描遍历中应剪枝的「开发工具 / 运行时数据目录」：node_modules、各类插件
// 与插件自动更新缓存、IDE 配置与索引、WebView/Electron 运行时数据等。这类目录
// 海量小文件、清理价值低，遍历它们是深度扫描耗时的主要来源；遍历型扫描器统一剪枝。
bool isDevDataDir(const QString& path);

// 微信（含 4.x）数据根目录列表：读取 %APPDATA%\Tencent\xwechat\config\*.ini
// 记录的自定义数据目录（文件内容即数据根路径），并以用户 Documents 兜底。
// 返回去重后的根目录（其下应存在 xwechat_files / WeChat Files），结果缓存。
QStringList weChatDataRoots();

} // namespace dc::fsutil
