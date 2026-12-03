#!/usr/bin/env bash
# ============================================================
#  tools/git_log_export.sh —— Git 日志导出（成员A 维护）
#
#  用途：
#    1. 导出全组的提交记录到 docs/git_log.txt
#    2. 统计每个人的提交次数（用于核对自己报告里的"提交记录"章节）
#    3. 检查提交信息是否符合规范
#
#  用法：
#    ./tools/git_log_export.sh            导出日志 + 统计
#    ./tools/git_log_export.sh --stats    只看统计
# ============================================================
set -e
cd "$(dirname "$0")/.."

OUT="docs/git_log.txt"
mkdir -p docs

# ---------- 1. 导出完整日志 ----------
{
    echo "============================================================"
    echo " 迷宫游戏项目 Git 提交记录"
    echo " 导出时间: $(date '+%Y-%m-%d %H:%M:%S')"
    echo " 仓库: $(git remote -v 2>/dev/null | head -1 || echo '本地仓库')"
    echo "============================================================"
    echo ""
    echo "------------------------------------------------------------"
    echo " 一、完整提交日志 (git log --stat)"
    echo "------------------------------------------------------------"
    git log --pretty=format:"commit  %H%nAuthor  %an <%ae>%nDate    %ad%nSubject %s%n" \
            --date=format:"%Y-%m-%d %H:%M:%S" --stat
    echo ""
    echo ""
    echo "------------------------------------------------------------"
    echo " 二、简短列表 (git log --oneline)"
    echo "------------------------------------------------------------"
    git log --oneline --decorate --graph --all
    echo ""
    echo ""
    echo "------------------------------------------------------------"
    echo " 三、按作者统计"
    echo "------------------------------------------------------------"
    git shortlog -sne --all
    echo ""
    echo "------------------------------------------------------------"
    echo " 四、提交类型分布"
    echo "------------------------------------------------------------"
    git log --pretty=format:"%s" | sed 's/:.*//' | sort | uniq -c | sort -rn
    echo ""
    echo ""
    echo "============================================================"
    echo " 说明：每位同学的报告只需截取"自己"的提交记录段落即可。"
    echo "============================================================"
} > "$OUT"

echo "日志已导出到: $OUT"

# ---------- 2. 统计 ----------
if [ "$1" != "--stats-only" ]; then
    echo ""
    echo "------------------------------------------------------------"
    echo " 提交统计"
    echo "------------------------------------------------------------"
    printf "%-20s %s\n" "作者" "提交数"
    git shortlog -sne --all | while read -r count name; do
        printf "%-20s %s\n" "$name" "$count"
    done
    echo ""
    echo "总提交数: $(git rev-list --count --all)"
    echo ""

    # ---------- 3. 规范检查 ----------
    echo "------------------------------------------------------------"
    echo " 提交信息规范检查"
    echo "------------------------------------------------------------"
    bad=$(git log --pretty=format:"%s" | grep -vcE '^(feat|fix|docs|test|chore|refactor|perf|style)(\(.+\))?: .+' || true)
    if [ "$bad" -eq 0 ]; then
        echo "  [OK] 所有提交信息符合 Conventional Commits 规范"
    else
        echo "  [WARN] 有 $bad 条提交信息不符合规范，建议修改："
        git log --pretty=format:"%h %s" | grep -vE '^[0-9a-f]+ (feat|fix|docs|test|chore|refactor|perf|style)(\(.+\))?: .+'
    fi
    echo ""
    echo "------------------------------------------------------------"
    echo " 分支情况"
    echo "------------------------------------------------------------"
    git branch -a
fi
