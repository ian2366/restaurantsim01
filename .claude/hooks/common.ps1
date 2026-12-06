# Shared helpers for team rule checks, used by Claude hooks (.claude/hooks) and git hooks (.githooks).
# Rules:
#   - Branches are named <member>/<feature>; a member may only change their own branches.
#   - Files listed under another member's paths belong to that member.
#   - Files listed under "shared" may only be changed by the lead.
$ErrorActionPreference = 'Stop'
[Console]::InputEncoding  = [Text.Encoding]::UTF8
[Console]::OutputEncoding = [Text.Encoding]::UTF8

function Get-TeamContext($root) {
    # Rules come from the last commit, not the working tree, so nobody can grant themselves access in the same commit.
    $json = & git -C $root show HEAD:.claude/owners.json
    if ($LASTEXITCODE -eq 0) { $json = $json -join "`n" }
    else { $json = Get-Content -Raw -Encoding UTF8 (Join-Path $root '.claude/owners.json') }
    $owners = $json | ConvertFrom-Json
    $email = & git -C $root config user.email
    $meName = $null; $me = $null
    foreach ($p in $owners.members.PSObject.Properties) {
        if ($email -and $p.Value.git_email -ieq $email) { $meName = $p.Name; $me = $p.Value }
    }
    $branch = & git -C $root symbolic-ref --short -q HEAD
    [pscustomobject]@{ Root = $root; Owners = $owners; Email = $email; MeName = $meName; Me = $me; Branch = $branch }
}

function Get-IdentityViolation($ctx) {
    if ($ctx.Me) { return $null }
    "無法辨識目前組員（git user.email = '$($ctx.Email)' 不在 .claude/owners.json）。請先設定 git email，或請組長把你加入 owners.json。"
}

function Test-OwnBranch($ctx, $branch) {
    $branch -and $branch.StartsWith("$($ctx.MeName)/", [StringComparison]::OrdinalIgnoreCase)
}

# Returns $null when the current branch may be modified by the current member, otherwise the reason.
function Get-BranchViolation($ctx) {
    if (-not $ctx.Branch) { return "目前不在任何分支上（detached HEAD）。請切到自己的分支：git switch $($ctx.MeName)/<功能名稱>" }
    if (Test-OwnBranch $ctx $ctx.Branch) { return $null }
    if ($ctx.Branch -in 'main', 'master') {
        return "不能直接在 $($ctx.Branch) 上修改。請先開自己的分支：git switch -c $($ctx.MeName)/<功能名稱>"
    }
    "分支「$($ctx.Branch)」不是你的（你的分支必須以「$($ctx.MeName)/」開頭）。別人的分支只能讀不能改，請切回自己的分支。"
}

function Test-RuleMatch($rel, $rule) {
    if ($rule.EndsWith('/')) { return $rel.StartsWith($rule, [StringComparison]::OrdinalIgnoreCase) }
    $rel -ieq $rule
}

# Returns $null when the current member may modify $rel (repo-relative, forward slashes), otherwise the reason.
function Get-PathViolation($ctx, $rel) {
    # Own paths win over shared ones (e.g. Source/restaurantsim01/Systems/ inside the shared Source/).
    # Rules come from HEAD's owners.json, so members still cannot grant themselves new paths.
    foreach ($rule in $ctx.Me.paths) {
        if (Test-RuleMatch $rel $rule) { return $null }
    }
    foreach ($p in $ctx.Owners.members.PSObject.Properties) {
        if ($p.Name -eq $ctx.MeName) { continue }
        foreach ($rule in $p.Value.paths) {
            if (Test-RuleMatch $rel $rule) { return "$rel 屬於組員「$($p.Name)」負責的區塊，不能修改。" }
        }
    }
    foreach ($rule in $ctx.Owners.shared) {
        if ((Test-RuleMatch $rel $rule) -and -not $ctx.Me.lead) { return "$rel 是共用區塊（$rule），只有組長能改。" }
    }
    $null
}
