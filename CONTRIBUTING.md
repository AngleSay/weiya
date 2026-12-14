# 贡献指南

感谢你愿意参与 WeiYa 的改进！提交前请先阅读以下约定。

## 开发环境

- C++17 编译器：MSVC 2022 或 MinGW-w64
- Qt 6（Widgets、Concurrent）
- CMake 3.16+

## 分支约定

- `main`：可构建的稳定分支。
- 功能开发请从 `main` 拉出特性分支，命名如 `feat/xxx`；修复命名为 `fix/xxx`。

## 代码规范

- 开启严格告警：MSVC `/W4 /utf-8`，GCC/Clang `-Wall -Wextra -Wpedantic`，提交前确保无新增告警。
- Windows 专属代码（进程快照、注册表、COM、Win32 头）必须用 `#ifdef _WIN32` 包裹，保证非 Windows 环境可编译。
- 公共工具放在 `src/common/`，扫描器实现 `src/scanner/` 下的 `BaseScanner` 接口，UI 与业务逻辑保持分层。
- 新增扫描分类时，同步更新 `resultitem.h` 的枚举、`processadvice.cpp` / `junkrules.cpp` 的规则，以及 README 的细分类表格。

## 提交信息

建议使用约定式提交：

- `feat: 新增 xxx 功能`
- `fix: 修复 xxx 问题`
- `docs: 更新文档`
- `refactor: 重构 xxx`
- `chore: 构建 / 工程调整`

## 提交 Pull Request

1. Fork 仓库并拉到本地；
2. 在特性分支上完成修改，确保本地构建通过、无新增告警；
3. 提交 Pull Request，描述清楚改动目的、涉及范围与验证方式；
4. 涉及清理规则、进程判定白名单的改动，请在 PR 中说明依据。

## 安全提醒

- 任何清理、结束进程、禁用启动项的改动都必须保留兜底保护与可恢复性。
- 不要在代码或提交中写入本机账号、令牌、路径等敏感信息。
