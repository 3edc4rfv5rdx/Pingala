#!/usr/bin/env bash
#
# Pack the ARM build of the newest tag, OUT/arm64 (16-MakeArm.sh), into
# OUT/<project>-<version>-linux-arm64.tar.gz and upload it to the GitHub
# release of that tag. A build of another version is not uploaded.
#
# The tag is to be pushed already (21-PushTag.sh). A release that is not there
# yet is made, and 22-RelUpload.sh gives it its notes.
#
set -e
cd "$(dirname "$0")" || exit 1
. ./98-common

ARM_OUT="$OUT_DIR/arm64"

if [ "${1:-}" = "-h" ] || [ "${1:-}" = "--help" ]; then
    sed -n '2,9p' "$0"
    exit 0
fi

TAG=$(git tag --list 'v*' --sort=-v:refname | head -1)
[ -n "$TAG" ] || die "No tags found. Run ./20-MakeTag.sh first."
VERSION="${TAG#v}"
echo "Tag: $TAG"

[ -x "$ARM_OUT/bin/$PROJECT" ] || die "No $ARM_OUT/bin/$PROJECT. Run ./16-MakeArm.sh first."
built=$(cat "$ARM_OUT/version.txt" 2>/dev/null) || die "No $ARM_OUT/version.txt. Run ./16-MakeArm.sh again."
[ "$built" = "$VERSION" ] || die "$ARM_OUT is $built, not $VERSION. Run ./16-MakeArm.sh again."

NAME="$PROJECT-$VERSION-linux-arm64"
ARCHIVE="$OUT_DIR/$NAME.tar.gz"
echo "=== Packing $ARCHIVE ==="
tar -C "$OUT_DIR" --owner=0 --group=0 --transform "s,^arm64,$NAME," -czf "$ARCHIVE" arm64

echo "=== Uploading ==="
if ! gh release view "$TAG" >/dev/null 2>&1; then
    gh release create "$TAG" --verify-tag --title "Release $TAG" --notes ""
fi
gh release upload "$TAG" "$ARCHIVE" --clobber

echo
echo ">>> OK: $NAME.tar.gz is in the release $TAG"
pause
