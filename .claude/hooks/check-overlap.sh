#!/usr/bin/env bash
# .claude/hooks/check-overlap.sh
# PostToolUse on Edit / Write / MultiEdit / NotebookEdit: the first time a
# session changes a file, asks who else is changing it - the open pull
# requests and the branches pushed to in the last days that have none yet
# (scripts/check_pr_overlap.py --paths) - and puts the answer in front of the
# assistant.
#
# Why this exists. AGENTS.md (Branch and pull-request rules, rule 4) asked for
# check_pr_overlap.py before opening a pull request and before every push to
# one. That is the end of a task. In December 2026 two sessions each built the
# in-memory decompression limit and sanitizer fuzzing for the same five
# readers, for a day, in the same seventeen files; the second learned of the
# first when it was asked for its pull request (#1492), and most of its work
# was put aside. The first edit of a file is the earliest moment a hook knows
# what a task is about, and a question asked then costs two seconds.
#
# What it does not do: block. Another branch in the same file is often fine
# (two fixes in one large file); the assistant is told, reads what the other
# work does, and says in its reply what it decided.
#
# Quiet by design:
#   - each file is asked about once per session;
#   - a branch is named at most three times per session - after that the
#     session knows it is there (a branch being rebuilt on top of another's
#     pull request would otherwise hear of it at every file);
#   - the remote is fetched at most every thirty minutes, and a failed fetch
#     only means older refs are compared;
#   - files git ignores, files outside the repository and changelog fragments
#     (a change's own file by construction) are not asked about.
# State is kept under .git/ (never in the tree: it would show as uncommitted
# work and count towards the closing line).
#
# Version: 1.0.0
# Last Modified: 2026-12-05
# Author: UltraCanvas Framework
set -u

command -v jq >/dev/null 2>&1 || exit 0
command -v python3 >/dev/null 2>&1 || exit 0

payload="$(cat 2>/dev/null || true)"

cd "${CLAUDE_PROJECT_DIR:-.}" 2>/dev/null || exit 0
top="$(git rev-parse --show-toplevel 2>/dev/null)" || exit 0
git_dir="$(git rev-parse --absolute-git-dir 2>/dev/null)" || exit 0
[ -f "$top/scripts/check_pr_overlap.py" ] || exit 0

file="$(printf '%s' "$payload" | jq -r '.tool_input.file_path // .tool_input.notebook_path // empty' 2>/dev/null)"
[ -n "$file" ] || exit 0
case "$file" in
    /*) ;;
    *) file="$PWD/$file" ;;
esac
# Repository-relative, or not ours to ask about.
case "$file" in
    "$top"/*) rel="${file#"$top"/}" ;;
    *) exit 0 ;;
esac
case "$rel" in
    .git/*|*/changelog.d/*|llms.txt|llms-full.txt) exit 0 ;;
esac
git check-ignore -q -- "$rel" 2>/dev/null && exit 0

session="$(printf '%s' "$payload" | jq -r '.session_id // empty' 2>/dev/null)"
[ -n "$session" ] || session="${CLAUDE_CODE_SESSION_ID:-default}"
session="$(printf '%s' "$session" | tr -c 'A-Za-z0-9_-' '_')"
state_dir="$git_dir/claude-overlap/$session"
mkdir -p "$state_dir" 2>/dev/null || exit 0
asked="$state_dir/asked"
named="$state_dir/named"
stamp="$git_dir/claude-overlap/fetched"
touch "$asked" "$named" 2>/dev/null || exit 0

grep -qxF -- "$rel" "$asked" 2>/dev/null && exit 0
printf '%s\n' "$rel" >> "$asked"

# Fresh refs every thirty minutes; in between, what the last fetch brought.
fetch="--no-fetch"
if [ -z "$(find "$stamp" -mmin -30 2>/dev/null)" ]; then
    fetch=""
    touch "$stamp" 2>/dev/null
fi

# shellcheck disable=SC2086
report="$(cd "$top" && python3 scripts/check_pr_overlap.py $fetch --paths "$rel" 2>/dev/null)" || exit 0

# One line per branch: "  PR #12 (claude/x) changes ..." or "  claude/x changes ...".
lines=""
while IFS= read -r line; do
    case "$line" in
        "  "*" changes "*) ;;
        *) continue ;;
    esac
    branch="$(printf '%s' "$line" | sed -E 's/^  (PR #[0-9]+ \()?([^ )]+)\)? changes .*$/\2/')"
    count="$(grep -cxF -- "$branch" "$named" 2>/dev/null)"
    [ "${count:-0}" -ge 3 ] && continue
    printf '%s\n' "$branch" >> "$named"
    lines="$lines$line
"
done <<EOF_REPORT
$report
EOF_REPORT

[ -n "$lines" ] || exit 0

jq -nc --arg c "Other work in progress changes $rel, the file just edited (scripts/check_pr_overlap.py --paths):
$lines
Before going further, find out what that work does (the pull request's description; git log and git diff origin/main...origin/<branch> -- <file>). If it is the same task or the same lines: stop and tell the user - build on that branch, wait for it, or split the work - rather than doing it a second time. If it only happens to be in the same file, carry on and say in your reply that the branches meet there. To see all of it for an area: python3 scripts/check_pr_overlap.py --paths <folder>. This is said once per file, and three times per branch." \
    '{hookSpecificOutput:{hookEventName:"PostToolUse", additionalContext:$c}}'
exit 0
