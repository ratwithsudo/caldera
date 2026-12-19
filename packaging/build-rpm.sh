#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
version="${CALDERA_VERSION:-0.0.1}"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

mkdir -p "$work/rpmbuild"/{BUILD,RPMS,SOURCES,SPECS,SRPMS}
tar -C "$root" --exclude=build --exclude=.git -czf "$work/rpmbuild/SOURCES/caldera-${version}.tar.gz" \
  --transform "s,^,caldera-${version}/," .
rpmbuild --define "_topdir $work/rpmbuild" --define "caldera_version ${version}" -bb "$root/packaging/caldera.spec"
mkdir -p "$root/dist"
cp "$work/rpmbuild/RPMS"/*/*.rpm "$root/dist/"
echo "wrote $(ls "$root/dist"/caldera-${version}*.rpm)"
