#!/usr/bin/env bash
# check-private.sh: refuse to commit private documents, keys, or personal e-mail addresses.
#
# Usage:
#   scripts/check-private.sh         check the files staged for commit (run by the pre-commit hook)
#   scripts/check-private.sh --all   check every tracked file (for CI)
#
# Content is read from the Git index ("git show :file"), so the check sees exactly what
# will be committed, not what happens to be in the working tree.
set -euo pipefail

EMAIL_RE='[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\.[A-Za-z]{2,}'
# Addresses that are safe to publish: documentation domains (RFC 2606) and GitHub no-reply.
ALLOWED_EMAIL_RE='@(example\.(com|org|net)|users\.noreply\.github\.com)$'
KEY_RE='-----BEGIN ([A-Z]+ )?PRIVATE KEY-----'

fail=0
report() {  # report <file> <reason>
  printf 'check-private: %s: %s\n' "$1" "$2" >&2
  fail=1
}

check_name() {  # check_name <path>
  local f=$1 base=${1##*/} lower=${1,,}
  case "$f" in
    planning/* | */planning/* | private/* | */private/*) report "$f" "file from a private folder" ;;
  esac
  case "$lower" in
    *.docx | *.doc | *.pdf) report "$f" "document file (may contain ID numbers)" ;;
    *.pem | *.key | *.p12 | *.pfx) report "$f" "key or certificate file" ;;
  esac
  case "$base" in
    '~$'*) report "$f" "Office lock file" ;;
    .env | .env.*) [ "$base" = ".env.example" ] || report "$f" "environment file (secrets)" ;;
  esac
}

is_data_file() {  # data files may carry e-mails of real people
  case "${1,,}" in
    *.json | *.tf | *.tfvars | *.tfstate | *.yaml | *.yml | *.csv | *.xml) return 0 ;;
    *) return 1 ;;
  esac
}

# The content goes to a temporary file instead of a pipe: with pipefail, "git show | grep -q"
# can report "no match" when grep exits early and git show is killed by SIGPIPE.
# For the same reason the line list below uses awk, which reads to the end, and not head.
tmp=$(mktemp)
trap 'rm -f "$tmp"' EXIT

check_content() {  # check_content <path>
  local f=$1 lines
  git show ":$f" > "$tmp"
  if grep -IEq -- "$KEY_RE" "$tmp"; then
    report "$f" "contains a private key"
  fi
  if is_data_file "$f"; then
    # Print line numbers only, never the addresses themselves (CI logs may be public).
    lines=$(grep -IEon -- "$EMAIL_RE" "$tmp" | grep -Ev -- "$ALLOWED_EMAIL_RE" | cut -d: -f1 | sort -un | awk 'NR <= 5' | paste -sd, - || true)
    if [ -n "$lines" ]; then
      report "$f" "e-mail address in a data file (line $lines)"
    fi
  fi
}

if [ "${1:-}" = "--all" ]; then
  list=(git ls-files -z)
else
  list=(git diff --cached --name-only --diff-filter=ACMR -z)
fi

while IFS= read -r -d '' file; do
  check_name "$file"
  check_content "$file"
done < <("${list[@]}")

if [ "$fail" -ne 0 ]; then
  echo "check-private: commit blocked. Remove the files above, or unstage them: git restore --staged <file>" >&2
  exit 1
fi
