#!/usr/bin/env bash
# Mechanical gate: forbidden tracked files, host tests, AI attribution trailers.
# Every check runs; exit 0 only if all pass. Any git error fails closed.
set -uo pipefail

die() { echo "FAIL setup: $1"; echo "RESULT: FAIL"; exit 1; }

root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd -P) || die "cannot resolve repo root"
cd -- "$root" || die "cannot enter $root"
tmp=$(mktemp -d) || die "mktemp failed"
trap 'rm -rf -- "$tmp"' EXIT

failed=0
pass() { echo "PASS $1"; }
fail() { echo "FAIL $1: $2"; failed=1; }

# a) Files that must never be tracked.
check_tracked() {
    local f bad=""
    git ls-files -z >"$tmp/tracked" || { fail tracked-files "git ls-files failed"; return; }
    while IFS= read -r -d '' f; do
        case "/$f" in
            */libCrane.h) bad+=" $f" ;;
            *.tbd) bad+=" $f" ;;
            *.deb) bad+=" $f" ;;
            */.theos/*) bad+=" $f" ;;
            */packages/*) bad+=" $f" ;;
        esac
    done <"$tmp/tracked"
    if [ -n "$bad" ]; then fail tracked-files "forbidden tracked:$bad"; else pass tracked-files; fi
}

# b) Host tests, built into a fresh temp dir so stale binaries in build-host/ cannot pass.
# Make variables that can inject flags (e.g. -i, -n) or extra makefiles are unset.
check_tests() {
    local rc
    env -u MAKEFLAGS -u GNUMAKEFLAGS -u MFLAGS -u MAKEFILES make -B -f Makefile.host test OUT="$tmp/build" >"$tmp/test.log" 2>&1
    rc=$?
    if [ "$rc" -eq 0 ]; then
        pass "host-tests (make exit 0)"
    else
        fail host-tests "make exit $rc; last 20 log lines follow"
        tail -n 20 "$tmp/test.log" | sed 's/^/  | /'
    fi
}

# c) Trailer forms only, anchored at line start, so rule text mid-sentence is allowed.
anchor='^[^[:alnum:]]*'
tools='(claude|anthropic|copilot|chatgpt|openai|gemini|codex)'
trailer="${anchor}(co-authored-by:|claude-session:|generated (with|by)[[:space:]]+\\[?(github[[:space:]]+)?${tools})"

# Returns 0 if the file has a trailer line, 1 if not, 2 on a read error.
has_trailer() { LC_ALL=C grep -a -i -q -E -e "$trailer" -- "$1"; }

# scan <label> <file>: record a hit or a read error.
scan() {
    has_trailer "$2"
    case $? in
        0) hits+=" [$1]" ;;
        1) ;;
        *) errors+=" [unreadable $1]" ;;
    esac
}

check_attribution() {
    local ref base="" c f mode hits="" errors=""
    for ref in refs/remotes/origin/main refs/heads/main; do
        git rev-parse -q --verify "$ref^{commit}" >/dev/null || continue
        base=$(git merge-base HEAD "$ref") && break
    done
    [ -n "$base" ] || { fail attribution "no merge-base with origin/main or main"; return; }

    # Commit messages in base..HEAD.
    git rev-list "$base..HEAD" >"$tmp/commits" || { fail attribution "git rev-list failed"; return; }
    while IFS= read -r c; do
        git log -1 --format=%B "$c" >"$tmp/msg" || { errors+=" [git log $c]"; continue; }
        scan "commit ${c:0:12}" "$tmp/msg"
    done <"$tmp/commits"

    # Lines added since base, in the working tree and in the index.
    for mode in worktree index; do
        local opt=()
        [ "$mode" = index ] && opt=(--cached)
        git diff ${opt[@]+"${opt[@]}"} --no-renames --name-only -z "$base" >"$tmp/changed" ||
            { errors+=" [git diff $mode]"; continue; }
        while IFS= read -r -d '' f; do
            git --literal-pathspecs diff ${opt[@]+"${opt[@]}"} --no-renames --no-color --no-ext-diff \
                --no-textconv --text -U0 "$base" -- "$f" >"$tmp/patch" || { errors+=" [git diff $f]"; continue; }
            awk '/^diff --git /{h=0; next} /^@@/{h=1; next} h && /^\+/{print substr($0, 2)}' \
                "$tmp/patch" >"$tmp/added" || { errors+=" [awk $f]"; continue; }
            scan "$mode $f" "$tmp/added"
        done <"$tmp/changed"
    done

    # Untracked, non-ignored files. Symlinks are not followed.
    git ls-files -z --others --exclude-standard >"$tmp/untracked" || { fail attribution "git ls-files failed"; return; }
    while IFS= read -r -d '' f; do
        [ -L "$f" ] && continue
        scan "untracked $f" "$f"
    done <"$tmp/untracked"

    if [ -n "$hits$errors" ]; then fail attribution "trailer or error in:$hits$errors"; else pass attribution; fi
}

check_tracked
check_tests
check_attribution

if [ "$failed" -eq 0 ]; then echo "RESULT: PASS"; exit 0; fi
echo "RESULT: FAIL"
exit 1
