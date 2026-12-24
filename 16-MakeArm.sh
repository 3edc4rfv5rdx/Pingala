#!/usr/bin/env bash
#
# Build the program for 64-bit ARM (as Armbian on an Amlogic S912) on this
# computer, into OUT/arm64. It is compiled in an arm64 Debian container under
# emulation, so it is slow. The compiler and Qt are put into an image of its
# own, once, and taken from there later.
# Run it on Debian 12, Ubuntu 24.04 or newer.
#
# Docker and the arm64 emulation are installed by apt when they are missing.
# Docker is started for the build and stopped after it, unless other containers
# are running.
#
# Copy OUT/arm64 to the ARM computer as a whole (the help is in share/) and
# once there:
#   sudo apt install libqt6widgets6 libqt6network6 libqt6multimedia6 qt6-qpa-plugins qt6-translations-l10n
#
# The build number is left as it is, and no tests are run.
#
set -e
cd "$(dirname "$0")" || exit 1
. ./98-common

# The oldest system the program is to run on.
BASE_IMAGE=debian:bookworm
# The same with what the build needs.
IMAGE="$PROJECT-arm64-build"
PLATFORM=linux/arm64
BUILD_DIR=build-arm64
ARM_OUT="$OUT_DIR/arm64"

if [ "${1:-}" = "-h" ] || [ "${1:-}" = "--help" ]; then
    sed -n '2,18p' "$0"
    exit 0
fi

version_load

# ---------- tools ----------
EMULATION=/proc/sys/fs/binfmt_misc/qemu-aarch64
missing=()
command -v docker >/dev/null || missing+=(docker.io)
[ -e "$EMULATION" ] || missing+=(qemu-user-static binfmt-support)
if [ ${#missing[@]} -gt 0 ]; then
    echo ">>> Installing ${missing[*]}"
    sudo apt-get update
    sudo apt-get install -y "${missing[@]}"
fi
[ -e "$EMULATION" ] || die "No arm64 emulation: $EMULATION is not there"

CONTAINER="$PROJECT-arm64-$$"
DOCKER=(docker)

stop_docker() {
    # An interrupted build leaves its container running.
    "${DOCKER[@]}" rm -f "$CONTAINER" >/dev/null 2>&1 || true
    if [ -n "$("${DOCKER[@]}" ps -q)" ]; then
        echo ">>> Other containers are running, docker is left on"
        return
    fi
    echo ">>> Stopping docker"
    # The socket too, or the next request starts the service again.
    sudo systemctl stop docker.socket docker.service || true
}

echo ">>> Starting docker"
sudo systemctl start docker.service || die "Docker does not start"
# Outside the docker group its socket is closed to the user.
docker info >/dev/null 2>&1 || DOCKER=(sudo docker)
trap stop_docker EXIT

# Made anew only when this list changes; otherwise docker takes it from its cache.
"${DOCKER[@]}" build --platform "$PLATFORM" --force-rm -t "$IMAGE" - <<EOF || die "No build image"
FROM $BASE_IMAGE
RUN apt-get update && apt-get install -y build-essential cmake ninja-build \\
    qt6-base-dev qt6-multimedia-dev libx11-dev qt6-tools-dev qt6-l10n-tools
EOF

rm -rf "$ARM_OUT"
# What the container writes belongs to root; it is given back to the user even
# after a failure.
"${DOCKER[@]}" run --rm --name "$CONTAINER" --platform "$PLATFORM" -v "$PWD":/src -w /src \
    -e OWNER="$(id -u):$(id -g)" -e BUILD_DIR="$BUILD_DIR" -e ARM_OUT="$ARM_OUT" \
    -e OUT_DIR="$OUT_DIR" "$IMAGE" bash -c '
        set -e
        trap "chown -R $OWNER $BUILD_DIR $OUT_DIR 2>/dev/null || true" EXIT
        cmake -S . -B "$BUILD_DIR" -G Ninja -DCMAKE_BUILD_TYPE=Release
        cmake --build "$BUILD_DIR" --target pingala
        cmake --install "$BUILD_DIR" --prefix "/src/$ARM_OUT"
    '

[ -x "$ARM_OUT/bin/$PROJECT" ] || die "No $ARM_OUT/bin/$PROJECT"
# What 17-ArmUpload.sh checks against the tag.
echo "$version" > "$ARM_OUT/version.txt"
echo
echo ">>> OK: $ARM_OUT/bin/$PROJECT, version $version"
pause
