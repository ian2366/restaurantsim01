# Sourced by the team git hooks: finds PowerShell or fails closed.
PS=$(command -v powershell || command -v pwsh) || {
  echo "[團隊規則] 找不到 PowerShell，無法檢查團隊規則。" >&2
  exit 1
}
ROOT=$(git rev-parse --show-toplevel)
