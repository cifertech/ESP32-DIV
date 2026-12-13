#!/usr/bin/env bash
# Publish the pages in wiki/ to this repository's GitHub wiki.
#
# Why this exists: GitHub creates the <repo>.wiki.git repository lazily, the
# first time a page is saved in the web UI. Until someone opens
#   https://github.com/<owner>/<repo>/wiki
# and clicks "Create the first page", `git clone ...wiki.git` returns
# "Repository not found" and no API call can create it — the REST and GraphQL
# APIs have no endpoint for wiki content.
#
# So: save any first page in the web UI once (its text does not matter, it is
# replaced), then run this script. It is safe to run repeatedly.
#
# Usage: tools/publish_wiki.sh [--check]
set -euo pipefail

cd "$(dirname "$0")/.."
ROOT=$(pwd)

owner=$(python3 -c "import json;print(json.load(open('fork.json'))['owner'])")
repo=$(python3 -c "import json;print(json.load(open('fork.json'))['repo'])")
wiki_url="https://github.com/${owner}/${repo}.wiki.git"

if [ ! -d wiki ]; then
  echo "error: no wiki/ directory at $ROOT" >&2
  exit 1
fi

pages=$(find wiki -maxdepth 1 -name '*.md' | wc -l)
echo "publishing $pages page(s) to ${owner}/${repo} wiki"

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

if ! git clone --quiet "$wiki_url" "$tmp/wiki" 2>/dev/null; then
  cat >&2 <<EOF
error: cannot clone $wiki_url

The wiki repository does not exist yet. GitHub only creates it the first time
a page is saved through the web interface, and no API can do it for you.

  1. Open https://github.com/${owner}/${repo}/wiki
  2. Click "Create the first page", save it with any content
  3. Re-run this script (it replaces that page)

EOF
  exit 2
fi

# Copy the pages, and nothing else.
find "$tmp/wiki" -maxdepth 1 -name '*.md' -delete
cp wiki/*.md "$tmp/wiki"/

# A sidebar is only rendered if _Sidebar.md is a file in the wiki root.
if [ ! -f "$tmp/wiki/_Sidebar.md" ]; then
  echo "warning: _Sidebar.md missing; the wiki will have no navigation" >&2
fi

cd "$tmp/wiki"
if git diff --quiet && git diff --cached --quiet && [ -z "$(git status --porcelain)" ]; then
  echo "wiki is already up to date"
  exit 0
fi

if [ "${1:-}" = "--check" ]; then
  echo "would update:"
  git status --short
  exit 0
fi

git add -A
git -c user.name="wiki publisher" -c user.email="noreply@github.com" \
    commit --quiet -m "Publish wiki from repository at $(date -u +%Y-%m-%dT%H:%MZ)"
git push --quiet origin HEAD

echo "published: https://github.com/${owner}/${repo}/wiki"
