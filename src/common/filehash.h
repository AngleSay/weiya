#pragma once
#include <QString>

namespace dc::hash {

// 计算文件内容 SHA-256（十六进制小写）；读取失败返回空串
// 分块读取，避免大文件一次性载入内存
QString fileSha256(const QString& path);

} // namespace dc::hash
