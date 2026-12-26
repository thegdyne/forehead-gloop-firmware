#!/usr/bin/env bash
# The whole release, from the Mac: builds the Mac files here and the Linux files on the workstation, and puts them on GitHub as a
# draft that only you can see. Nothing is built on GitHub.
#   LINUX=<user>@<workstation> scripts/release.sh
#   scripts/release.sh --publish                       makes that draft public, and main the same as it
set -euo pipefail
PATH="$PATH:/opt/local/bin:/opt/homebrew/bin:/usr/local/bin"
cd "$(dirname "$0")/.."
[ "$(uname -s)" = Darwin ] || { echo "error: run this on the Mac" >&2; exit 1; }
source scripts/names.sh
gh auth status >/dev/null 2>&1 || { echo "error: gh isn't logged in. Run: gh auth login" >&2; exit 1; }
commit=$(git rev-parse HEAD)
state=$(gh release view "v$VERSION" -R "$REPO" --json isDraft,targetCommitish --jq '"\(.isDraft) \(.targetCommitish)"' 2>/dev/null || true)
[ "${state% *}" != false ] || { echo "$VERSION is out already: https://github.com/$REPO/releases/tag/v$VERSION"; exit 0; }

if [ "${1:-}" = --publish ]; then
  [ "$state" = "true $commit" ] || { echo "error: there is no draft of this commit. Run scripts/release.sh first" >&2; exit 1; }
  git push -q origin "$commit:refs/heads/main"
  gh release edit "v$VERSION" -R "$REPO" --draft=false --latest >/dev/null
  echo "PUBLISHED: https://github.com/$REPO/releases/tag/v$VERSION"
  exit 0
fi

[ -n "${LINUX:-}" ] || { echo "usage: LINUX=<user>@<workstation> scripts/release.sh" >&2; exit 2; }
[ -z "$(git status --porcelain)" ] || { echo "error: there are changes here that aren't committed" >&2; exit 1; }
rm -rf build/release
echo "==> 1 of 3: the Linux files, on the workstation"
ssh "$LINUX" "set -e; mkdir -p ~/src; cd ~/src; [ -d $SLUG-linux ] || git clone -q https://github.com/$REPO $SLUG-linux; cd $SLUG-linux
  git fetch -q origin; git checkout -q --force --detach $commit; rm -rf build/release; scripts/package-linux.sh >&2; tar -C build/release -cf - ." > /tmp/runr-linux.tar
mkdir -p build/release
tar -xf /tmp/runr-linux.tar -C build/release
rm -f /tmp/runr-linux.tar
echo "==> 2 of 3: the Mac files"
scripts/package-mac.sh
echo "==> 3 of 3: the draft"
(cd build/release && shasum -a 256 -- *.zip *.deb *.tar.gz > SHA256SUMS && [ "$(wc -l < SHA256SUMS)" -eq 3 ])
awk -v head="## $VERSION" '$0 == head { on = 1; next } on && /^## / { exit } on' CHANGELOG.md > build/notes.md
[ -z "$state" ] || gh release delete "v$VERSION" -R "$REPO" --yes >/dev/null
gh release create "v$VERSION" -R "$REPO" --draft --target "$commit" --title "$PRODUCT $VERSION" --notes-file build/notes.md build/release/* >/dev/null
echo "DRAFT READY, and nobody else can see it: https://github.com/$REPO/releases"
