#!/usr/bin/env bash
# Checks the C++ lines that changed since the main branch against .clang-tidy.
# Usage: scripts/checkStandards.sh [branch to compare with, origin/main by default]
set -euo pipefail
cd "$(dirname "$0")/.."

base=$(git merge-base "${1:-origin/main}" HEAD)
build=build/standards

untracked=$(git ls-files --others --exclude-standard -- '*.cpp' '*.hpp')
if [[ -n "$untracked" ]]; then
    printf 'These new files are not checked until you git add them:\n%s\n\n' "$untracked" >&2
fi

# clang-tidy needs to know how each file is compiled, but nothing has to be built
cmake -S . -B "$build" -DPROJECTEMERALD_ENABLE_TESTS=ON -DCMAKE_EXPORT_COMPILE_COMMANDS=ON > /dev/null

# A checkout made on Windows can have Windows line endings, which are not changes
git diff -U0 --no-color --no-ext-diff --ignore-cr-at-eol --src-prefix=a/ --dst-prefix=b/ "$base" -- '*.cpp' '*.hpp' |
    sed -E 's/^(@@ [^@]* @@).*/\1/' | # drops the code git quotes there, which can confuse clang-tidy-diff
    PYTHONWARNINGS=ignore clang-tidy-diff-19.py -clang-tidy-binary clang-tidy-19 -p1 -path "$build" -j "$(nproc)" -quiet
