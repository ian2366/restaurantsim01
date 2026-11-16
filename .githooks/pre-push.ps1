# Team rule check before every push (called by .githooks/pre-push).
# Allowed targets: your own <member>/<feature> branches, and main (final integration).
. "$PSScriptRoot/../.claude/hooks/common.ps1"

function Fail($msg) { [Console]::Error.WriteLine("`n[團隊規則] 已阻擋 push：$msg`n"); exit 1 }
trap { Fail "檢查時發生錯誤（$_）。請通知組長。" }

$ctx = Get-TeamContext ((& git rev-parse --show-toplevel).Trim())
$v = Get-IdentityViolation $ctx; if ($v) { Fail $v }

foreach ($line in [Console]::In.ReadToEnd() -split "`n") {
    $parts = $line.Trim() -split '\s+'
    if ($parts.Count -lt 4) { continue }
    $remoteRef = $parts[2]
    if (-not $remoteRef.StartsWith('refs/heads/')) { continue }
    $branch = $remoteRef.Substring('refs/heads/'.Length)
    $deleting = $parts[1] -match '^0+$'

    if ($branch -in 'main', 'master') {
        if ($deleting) { Fail "不能刪除 $branch。" }
        continue
    }
    if (-not (Test-OwnBranch $ctx $branch)) {
        Fail "「$branch」不是你的分支（你的分支必須以「$($ctx.MeName)/」開頭）。別人的分支只能讀不能推。"
    }
}
exit 0
