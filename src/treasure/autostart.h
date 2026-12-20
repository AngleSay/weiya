#pragma once
namespace dc::treasure {

// 开机自启（HKCU\...\Run，无需管理员）
bool isAutoStart();
void setAutoStart(bool on);

} // namespace dc::treasure
