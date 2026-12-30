%global debug_package %{nil}
Name: hcdesk
Version: 1.26.31
Release: 6%{?dist}
Summary: Manual file container mounting via UDisks2
License: Apache-2.0 AND LicenseRef-TrueCrypt-3.0
ExclusiveArch: x86_64
URL: https://github.com/bethings/hcdesk
Source0: hcdesk-linux-1.26.31.tar.xz
Source1: SessionMount.cpp
Source2: SessionMount.h
Source3: hcdesk.desktop
Source4: NOTICE
Source5: 81-hcdesk.rules
Source6: hcdesk-shortcut.desktop
Source7: hcdesk-shortcut
Source8: hcdesk-deploy
Source9: hcdesk.svg
Patch0: hcdesk.patch
BuildRequires: librsvg2-tools, gcc-c++, make, yasm, wxGTK3-devel, glib2-devel, fuse-devel, pcsc-lite-devel, pkgconfig, patch
Requires: udisks2 >= 2.9.3, libblockdev-crypto, polkit, nss, device-mapper, cryptsetup-libs
Requires: libblockdev-loop, libblockdev-fs, python3-gobject-base, gvfs, xdg-user-dirs
Requires: systemd >= 249, systemd-udev, coreutils, bash
%description
Independent Linux GUI based on VeraCrypt for standard password-only containers.
Uses the caller's file descriptor and non-interactive UDisks2 authorization.
Requires a kernel with diskseq and a local session. No sudoers policy is installed.
%prep
%setup -q -c
%patch -P 0 -p1
cp %{SOURCE1} %{SOURCE2} src/Core/Unix/Linux/
%build
cd src
rsvg-convert -w 128 -h 128 -o Main/hcdesk.png %{SOURCE9}
od -An -v -tu1 Main/hcdesk.png | awk '{for(i=1;i<=NF;i++) printf "%%s,", $i; print ""}' > Main/hcdesk.png.h
export WX_CONFIG="${WX_CONFIG:-/usr/lib64/wx/config/gtk3-unicode-3.0}"
make %{?_smp_mflags} TC_EXTRA_CFLAGS="-fstack-protector-strong" TC_EXTRA_CXXFLAGS="-fstack-protector-strong"
%install
install -Dm755 src/Main/veracrypt %{buildroot}/usr/bin/hcdesk
install -Dm644 %{SOURCE9} %{buildroot}/usr/share/icons/hicolor/scalable/apps/hcdesk.svg
install -Dm644 %{SOURCE3} %{buildroot}/usr/share/applications/hcdesk.desktop
install -Dm644 Translations/Language.ru.xml %{buildroot}/usr/share/hcdesk/languages/Language.ru.xml
install -Dm644 License.txt %{buildroot}/usr/share/licenses/hcdesk/License.txt
install -Dm644 %{SOURCE4} %{buildroot}/usr/share/licenses/hcdesk/NOTICE
install -Dm644 %{SOURCE5} %{buildroot}/usr/lib/udev/rules.d/81-hcdesk.rules
install -Dm644 %{SOURCE6} %{buildroot}/etc/xdg/autostart/hcdesk-shortcut.desktop
install -Dm755 %{SOURCE7} %{buildroot}/usr/libexec/hcdesk-shortcut
install -Dm755 %{SOURCE8} %{buildroot}/usr/libexec/hcdesk-deploy
touch %{buildroot}/usr/share/hcdesk/tcrypt.conf
%posttrans
/usr/libexec/hcdesk-deploy install
%preun
if [ "$1" -eq 0 ]; then
    /usr/libexec/hcdesk-deploy remove
fi
%postun
if [ "$1" -eq 0 ] && [ -d /run/systemd/system ]; then
    /usr/bin/udevadm control --reload-rules || :
fi
%files
/usr/bin/hcdesk
/usr/libexec/hcdesk-shortcut
/usr/libexec/hcdesk-deploy
/etc/xdg/autostart/hcdesk-shortcut.desktop
/usr/lib/udev/rules.d/81-hcdesk.rules
/usr/share/icons/hicolor/scalable/apps/hcdesk.svg
/usr/share/applications/hcdesk.desktop
/usr/share/hcdesk
%license /usr/share/licenses/hcdesk
%changelog
* Wed Dec 30 2026 HC Desk contributors <48183077+bethings@users.noreply.github.com> - 1.26.31-6
- Public beta with original icon, English safety warning and public source URL.
* Wed Dec 30 2026 HC Desk build <build@localhost> - 1.26.31-5
- Apply UDisks and udev settings and provision a desktop launcher per graphical user.
* Wed Dec 30 2026 HC Desk build <build@localhost> - 1.26.31-4
- Exclude unrecognized whole-file loops with no partition scan from GVfs automount.
* Wed Dec 30 2026 HC Desk build <build@localhost> - 1.26.31-3
- Prevent GVfs from trying a second mount during UDisks TCRYPT file unlock.
* Wed Dec 30 2026 HC Desk build <build@localhost> - 1.26.31-2
- Handle desktop automount races on a newly unlocked, validated mapping.
* Wed Dec 30 2026 HC Desk build <build@localhost> - 1.26.31-1
- Initial Linux desktop build with non-interactive UDisks2 mounting.
