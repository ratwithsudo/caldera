#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
version="${CALDERA_VERSION:-0.1.0}"
arch="$(dpkg --print-architecture)"
stage="$(mktemp -d)"
trap 'rm -rf "$stage"' EXIT

cmake -S "$root" -B "$root/build-deb" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr -DCALDERA_VERSION="$version"
cmake --build "$root/build-deb"
DESTDIR="$stage" cmake --install "$root/build-deb"

mkdir -p "$stage/DEBIAN"
cat > "$stage/DEBIAN/control" <<EOF
Package: caldera
Version: ${version}
Section: games
Priority: optional
Architecture: ${arch}
Depends: libqt6gui6, libqt6qml6, libqt6quick6, libqt6quickcontrols2-6, qml6-module-qtquick, qml6-module-qtquick-controls, qml6-module-qtquick-dialogs, libsdl2-2.0-0, libsqlite3-0
Maintainer: Caldera <caldera@localhost>
Description: DualSense game launcher
EOF

mkdir -p "$root/dist"
dpkg-deb --build "$stage" "$root/dist/caldera_${version}_${arch}.deb"
echo "wrote $root/dist/caldera_${version}_${arch}.deb"
