@echo off
REM One-click: download cloud source package, overwrite local repo, commit and push.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0sync-from-cloud.ps1" %*
pause
