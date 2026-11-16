# PreToolUse hook: block Claude from editing files owned by other team members.
# Rules come from .claude/owners.json. Exit code 2 = block (stderr is shown to Claude).
$ErrorActionPreference = 'Stop'
[Console]::InputEncoding  = [Text.Encoding]::UTF8
[Console]::OutputEncoding = [Text.Encoding]::UTF8

function Block($msg) { [Console]::Error.WriteLine($msg); exit 2 }
# Fail closed: any unexpected error blocks the edit instead of silently allowing it.
trap { Block "已阻擋：區塊檢查 hook 發生錯誤（$_）。請使用者通知組長。" }

$payload = [Console]::In.ReadToEnd() | ConvertFrom-Json
$target = $payload.tool_input.file_path
if (-not $target) { $target = $payload.tool_input.notebook_path }
if (-not $target) { exit 0 }

$root = $env:CLAUDE_PROJECT_DIR
if (-not $root) { $root = $payload.cwd }
$root = [IO.Path]::GetFullPath($root).TrimEnd('\', '/')
$full = [IO.Path]::GetFullPath($target)

# Files outside the repo are not our concern.
if (-not $full.StartsWith($root + [IO.Path]::DirectorySeparatorChar, [StringComparison]::OrdinalIgnoreCase)) { exit 0 }
$rel = $full.Substring($root.Length + 1).Replace('\', '/')

$owners = Get-Content -Raw -Encoding UTF8 (Join-Path $root '.claude/owners.json') | ConvertFrom-Json
$email = (& git -C $root config user.email) 2>$null

$me = $null; $meName = $null
foreach ($p in $owners.members.PSObject.Properties) {
    if ($email -and $p.Value.git_email -ieq $email) { $me = $p.Value; $meName = $p.Name }
}

function Matches($rule) {
    if ($rule.EndsWith('/')) { return $rel.StartsWith($rule, [StringComparison]::OrdinalIgnoreCase) }
    return $rel -ieq $rule
}

# Another member's area?
foreach ($p in $owners.members.PSObject.Properties) {
    if ($p.Name -eq $meName) { continue }
    foreach ($rule in $p.Value.paths) {
        if (Matches $rule) {
            Block "已阻擋：$rel 屬於組員「$($p.Name)」負責的區塊。不要修改，請改成在自己的區塊實作，或告訴使用者去跟 $($p.Name) 協調。"
        }
    }
}

# Shared area: lead only.
foreach ($rule in $owners.shared) {
    if (Matches $rule) {
        if ($me -and $me.lead) { exit 0 }
        Block "已阻擋：$rel 是共用區塊（$rule），只有組長能改。請把要改的內容整理給使用者，由使用者在 GitHub 開 Issue 或 PR 請組長處理。"
    }
}

if (-not $me) {
    Block "已阻擋：無法辨識目前組員（git user.email = '$email' 不在 .claude/owners.json）。請使用者先設定 git email 或請組長把他加入 owners.json。"
}
exit 0
