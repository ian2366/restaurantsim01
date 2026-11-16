# Team rule check before every commit (called by .githooks/pre-commit).
. "$PSScriptRoot/../.claude/hooks/common.ps1"

function Fail($msg) { [Console]::Error.WriteLine("`n[團隊規則] 已阻擋 commit：$msg`n"); exit 1 }
trap { Fail "檢查時發生錯誤（$_）。請通知組長。" }

$ctx = Get-TeamContext ((& git rev-parse --show-toplevel).Trim())
$v = Get-IdentityViolation $ctx; if ($v) { Fail $v }

# Finishing a merge (e.g. resolving conflicts from main, or integrating your branch into main):
# allowed on your own branch or on main, and merged-in files may belong to others.
if (Test-Path (& git rev-parse --git-path MERGE_HEAD)) {
    if ((Test-OwnBranch $ctx $ctx.Branch) -or $ctx.Branch -in 'main', 'master') { exit 0 }
    Fail (Get-BranchViolation $ctx)
}

$v = Get-BranchViolation $ctx; if ($v) { Fail $v }

$bad = @(& git -c core.quotepath=off diff --cached --name-only |
    ForEach-Object { Get-PathViolation $ctx $_ } | Where-Object { $_ })
if ($bad.Count) {
    Fail ("以下檔案不在你的區塊內，請用 git restore --staged <檔案> 移出這次 commit：`n  " + ($bad -join "`n  "))
}
exit 0
