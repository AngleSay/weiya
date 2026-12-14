#pragma once
#include <QString>

namespace dc::hash {

// 计算文件内容 SHA-256（十六进制小写）；读取失败返回空串
// 分块读取，避免大文件一次性载入内存
QString fileSha256(const QString& path);

// 仅计算文件头部 maxBytes 字节内容的 SHA-256，用于重复文件快速预筛：
// 头部不同的文件必然不重复，无需全量读取。
QString fileSha256Head(const QString& path, qint64 maxBytes);

} // namespace dc::hash
