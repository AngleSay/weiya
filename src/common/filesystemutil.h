#pragma once
#include <QString>
#include <QStringList>
#include <cstdint>

namespace dc::fsutil {

// 字节数格式化（B/KB/MB/GB）
QString formatSize(qint64 bytes);

// 递归统计目录大小（文件字节之和），失败返回 -1
qint64 directorySize(const QString& path);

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

// 微信（含 4.x）数据根目录列表：读取 %APPDATA%\Tencent\xwechat\config\*.ini
// 记录的自定义数据目录（文件内容即数据根路径），并以用户 Documents 兜底。
// 返回去重后的根目录（其下应存在 xwechat_files / WeChat Files），结果缓存。
QStringList weChatDataRoots();

} // namespace dc::fsutil
