# PreToolUse hook for Bash: stop Claude from skipping team git hooks, and ask the user before anything lands on main.
. "$PSScriptRoot/common.ps1"

function Block($msg) { [Console]::Error.WriteLine("已阻擋：$msg"); exit 2 }
function Ask($reason) {
    @{ hookSpecificOutput = @{ hookEventName = 'PreToolUse'; permissionDecision = 'ask'; permissionDecisionReason = $reason } } |
        ConvertTo-Json -Compress
    exit 0
}
trap { Block "git 規則檢查 hook 發生錯誤（$_）。請使用者通知組長。" }

$cmd = ([Console]::In.ReadToEnd() | ConvertFrom-Json).tool_input.command
if (-not $cmd -or $cmd -notmatch '\b(git|gh)\b') { exit 0 }

if ($cmd -match '--no-verify' -or $cmd -match "\bgit\s+commit\b[^`"']*\s-[a-zA-Z]*n") {
    Block '不能跳過團隊 git hooks（--no-verify / -n）。'
}
# Setting core.hooksPath to .githooks, or reading it, is fine; anything else changes or bypasses the team hooks.
$rest = $cmd -replace 'core\.hooksPath\s+\.githooks(?![\w./-])', '' -replace 'core\.hooksPath(?=\s*($|[;&|\r\n]))', ''
if ($rest -match 'core\.hooksPath') {
    Block '不能修改 core.hooksPath（必須是 .githooks）。'
}
if ($cmd -match '\bgit\b.*\bpush\b' -and $cmd -match '\b(main|master)\b') {
    Ask '這會把變更推到 main（最終整合）。請確認你自己的功能已經完成並測試過。'
}
if ($cmd -match '\bgh\s+pr\s+merge\b') {
    Ask '這會把 Pull Request 合併進 main（最終整合）。請確認後再繼續。'
}
exit 0
