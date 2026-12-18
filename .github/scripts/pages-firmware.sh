#!/usr/bin/env bash
# Keeps firmware images on the gh-pages branch (GitHub Pages, served with
# "Access-Control-Allow-Origin: *"), so the device's web UI can fetch them in the
# browser and upload them to the device. GitHub's release-asset host sends no CORS
# headers, and the ESP32-S2 without PSRAM cannot download over HTTPS reliably.
#   pages-firmware.sh add <file.bin>...   publish as fw/<basename>
#   pages-firmware.sh remove <name.bin>   delete fw/<name>
set -euo pipefail
cmd=$1; shift
repo_dir=$(git rev-parse --show-toplevel)
work=$(mktemp -d)
cd "$work"
git init -q
git remote add origin "$(git -C "$repo_dir" remote get-url origin)"
# reuse the checkout's auth header (actions/checkout persists it in the local config)
auth=$(git -C "$repo_dir" config --get-regexp '^http\..*\.extraheader$' | head -1 || true)
[ -n "$auth" ] && git config "${auth%% *}" "${auth#* }"
git config user.name "github-actions[bot]"
git config user.email "41898282+github-actions[bot]@users.noreply.github.com"
for attempt in 1 2 3; do
  if git fetch -q --depth 1 origin gh-pages; then
    git checkout -q -B gh-pages FETCH_HEAD
  else
    git checkout -q --orphan gh-pages
    git rm -rqf . 2>/dev/null || true
    touch .nojekyll
    printf '<!doctype html><title>M-Bus concentrator firmware</title><p>Firmware images for the web UI update: <a href="fw/">fw/</a></p>\n' > index.html
  fi
  mkdir -p fw
  case "$cmd" in
    add) for f in "$@"; do cp "$f" "fw/$(basename "$f")"; done ;;
    remove) for n in "$@"; do rm -f "fw/$n"; done ;;
    *) echo "usage: $0 add|remove ..." >&2; exit 2 ;;
  esac
  git add -A
  git diff --cached --quiet && { echo "gh-pages unchanged"; exit 0; }
  git commit -qm "firmware: $cmd $*"
  if git push -q origin gh-pages; then
    # Pages (branch source) normally rebuilds on push; ask explicitly in case a token push doesn't
    [ -n "${GH_TOKEN:-}" ] && gh api -X POST "repos/${GITHUB_REPOSITORY}/pages/builds" >/dev/null 2>&1 || true
    exit 0
  fi
  echo "push failed (attempt $attempt), retrying"; sleep $((attempt * 5))
done
exit 1
