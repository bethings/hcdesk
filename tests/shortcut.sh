#!/bin/bash
# Run in an ordinary desktop session. All test files live in a temporary tree.
set -euo pipefail
(( EUID != 0 )) || exit 2
helper=${1:-/usr/libexec/hcdesk-shortcut}
[[ -x $helper && -r /usr/share/applications/hcdesk.desktop ]] || exit 2
umask 077
work=$(mktemp -d /tmp/hcdesk-profile.XXXXXXXX)
trap 'find "$work" -xdev -depth -delete' EXIT
export HOME="$work/EXAMPLE/Иван Петров@example.org"
export XDG_CONFIG_HOME="$HOME/.config"
desktop="$work/Перенаправленные папки/Рабочий стол"
mkdir -p "$XDG_CONFIG_HOME" "$desktop"
printf 'XDG_DESKTOP_DIR="%s"\n' "$desktop" > "$XDG_CONFIG_HOME/user-dirs.dirs"
icon="$desktop/hcdesk.desktop"
"$helper"
test -x "$icon"
desktop-file-validate "$icon"
gio info -a metadata::trusted "$icon" | grep -q 'metadata::trusted: true'
ino=$(stat -c %i "$icon")
"$helper"
[[ $(stat -c %i "$icon") == "$ino" ]]
"$helper" --remove
test ! -e "$icon"
echo 'Перенаправленный рабочий стол, повторный запуск и удаление успешно проверены.'
printf 'user file\n' > "$icon"
"$helper"
"$helper" --remove
grep -qx 'user file' "$icon"
test ! -x "$icon"
mv "$icon" "$work/private"
ln -s "$work/private" "$icon"
"$helper"
"$helper" --remove
test -L "$icon"
grep -qx 'user file' "$work/private"
test ! -x "$work/private"
echo 'Пользовательские файлы и ссылки сохранены.'
echo 'XDG_DESKTOP_DIR="$HOME/"' > "$XDG_CONFIG_HOME/user-dirs.dirs"
"$helper"
test ! -e "$HOME/hcdesk.desktop"
echo 'Отключённый рабочий стол не изменён.'
