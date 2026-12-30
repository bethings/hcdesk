#!/bin/bash
# SPDX-License-Identifier: Apache-2.0
set -euo pipefail
cd "$(dirname "$0")"
top=$(mktemp -d "${TMPDIR:-/var/tmp}/hcdesk-build.XXXXXXXX")
trap 'rm -rf -- "$top"' EXIT
mkdir -p "$top"/{SOURCES,SPECS,BUILD,BUILDROOT,RPMS,SRPMS} dist
tar -C upstream --sort=name --owner=0 --group=0 --numeric-owner --mtime=@0 \
    -cJf "$top/SOURCES/hcdesk-linux-1.26.31.tar.xz" License.txt src Translations
cp backend/SessionMount.{h,cpp} packaging/{hcdesk.patch,hcdesk.desktop,hcdesk.svg,NOTICE,81-hcdesk.rules,hcdesk-shortcut.desktop,hcdesk-shortcut,hcdesk-deploy} "$top/SOURCES/"
cp packaging/hcdesk.spec "$top/SPECS/"
rpmbuild -ba --define "_topdir $top" --define "_smp_mflags -j${JOBS:-6}" --define "_buildhost hcdesk.local" "$@" "$top/SPECS/hcdesk.spec"
version=$(rpmspec -q --qf '%{VERSION}-%{RELEASE}' "$top/SPECS/hcdesk.spec")
cp "$top/RPMS/x86_64/hcdesk-$version.x86_64.rpm" "$top/SRPMS/hcdesk-$version.src.rpm" dist/
(cd dist && sha256sum "hcdesk-$version."{src,x86_64}.rpm > SHA256SUMS)
