# PreToolUse hook for Edit/Write: Claude may only edit files in the current member's area,
# and only while on that member's own <member>/<feature> branch. Rules come from .claude/owners.json.
# Exit code 2 = block (stderr is shown to Claude).
. "$PSScriptRoot/common.ps1"

function Block($msg) { [Console]::Error.WriteLine("已阻擋：$msg"); exit 2 }
# Fail closed: any unexpected error blocks the edit instead of silently allowing it.
trap { Block "區塊檢查 hook 發生錯誤（$_）。請使用者通知組長。" }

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

$ctx = Get-TeamContext $root
$v = Get-IdentityViolation $ctx; if ($v) { Block $v }

if ((& git -C $root config core.hooksPath) -ne '.githooks') {
    Block '尚未啟用團隊 git hooks。請先執行：git config core.hooksPath .githooks'
}

$v = Get-BranchViolation $ctx; if ($v) { Block $v }
$v = Get-PathViolation $ctx $rel; if ($v) { Block "$v 請改成在自己的區塊實作，或把需要的變更整理給使用者，請他找負責人處理。" }
exit 0
