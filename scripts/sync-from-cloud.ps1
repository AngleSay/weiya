#Requires -Version 5.1
# 从云端源码包同步到本机仓库并提交推送。
# 用法：
#   scripts\sync-from-cloud.bat
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\sync-from-cloud.ps1
param(
    [string]$ZipUrl  = "https://aka.doubaocdn.com/s/HWKPwWofbc",
    [string]$RepoDir = "D:\play\weiya"
)

$ErrorActionPreference = "Stop"

if (-not (Test-Path $RepoDir)) {
    New-Item -ItemType Directory -Force -Path $RepoDir | Out-Null
}

$zip      = Join-Path $env:TEMP "weiya-sync.zip"
$extract  = Join-Path $env:TEMP "weiya-sync-extract"

Write-Host "[1/4] 下载源码包 ..."
Invoke-WebRequest -Uri $ZipUrl -OutFile $zip

if (Test-Path $extract) { Remove-Item $extract -Recurse -Force }
Write-Host "[2/4] 解压 ..."
Expand-Archive -Path $zip -DestinationPath $extract -Force

$src = Join-Path $extract "weiya"
if (-not (Test-Path $src)) { throw "解压目录结构异常：未找到 weiya/" }

Write-Host "[3/4] 覆盖源码到 $RepoDir（保留 .git） ..."
Copy-Item -Path (Join-Path $src "*") -Destination $RepoDir -Recurse -Force

Set-Location $RepoDir
Write-Host "[4/4] 提交并推送 ..."
git add -A

# 没有改动时跳过提交
$cached = git diff --cached --quiet
if ($LASTEXITCODE -ne 0) {
    $msgFile = Join-Path $env:TEMP "weiya-commit-msg.txt"
    @(
        "feat(P1): 聊天/站点缓存细分、注册表孤儿项、隐私痕迹、系统品牌识别",
        "",
        "- 聊天软件可再生缓存扫描（不含消息库）",
        "- 浏览器站点数据细分（Local Storage/IndexedDB/SW 数据库）",
        "- 注册表孤儿卸载项线索、最近文档隐私痕迹扫描",
        "- 系统版本与整机品牌机型识别，厂商配套进程不误杀",
        "- 磁盘范围可选：默认全盘，支持单选 C:/D:/其他盘"
    ) | Set-Content -Path $msgFile -Encoding UTF8
    git commit -F $msgFile
} else {
    Write-Host "无代码改动，跳过提交。"
}

git push origin main
Write-Host "完成。"
