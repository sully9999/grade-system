# 隧道守护脚本：断线后自动重连，保持固定域名 cao-grade-2026
while ($true) {
    $log = Join-Path $PSScriptRoot "tunnel.log"
    "===== $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss') restarted =====" | Out-File -FilePath $log -Append -Encoding utf8
    & npx --yes localtunnel --port 8080 --subdomain cao-grade-2026 *>> $log
    Start-Sleep -Seconds 3
}
