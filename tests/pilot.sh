#!/bin/bash
# Non-interactive smoke test for the installed RPM. No user-supplied paths.
set -euo pipefail
if (( EUID == 0 || $# != 0 )); then echo 'Запускайте без sudo и без аргументов.' >&2; exit 2; fi
bin=/usr/bin/hcdesk
if ! grants=$(LC_ALL=C pkcheck --list-temp); then
    echo 'Не удалось проверить временные разрешения Polkit.' >&2
    exit 2
fi
if grep -q 'org.freedesktop.udisks2\.' <<<"$grants"; then
    echo 'Есть временное разрешение UDisks2. Повторите тест после его истечения.' >&2
    exit 2
fi
getenforce
umask 077
work=$(mktemp -d /tmp/hcdesk-pilot.XXXXXXXX)
file=$work/probe.hc
export HOME=$work XDG_CONFIG_HOME=$work
secret=$(od -An -N24 -tx1 /dev/urandom | tr -d ' \n')
[[ ${#secret} == 48 ]]
mounted=0
cleanup() {
    if (( mounted )); then
        "$bin" -t --non-interactive -d "$file" || {
            echo "Не удалось отключить тестовый том $file. Закройте открытые файлы и отключите его в HC Desk." >&2
            return
        }
    fi
    if grep -Fxsq "$file" /sys/block/loop*/loop/backing_file; then
        echo "Проверьте оставшееся устройство для $file." >&2
        return
    fi
    unlink "$file" 2>/dev/null || true
    rmdir "$work" 2>/dev/null || true
}
trap cleanup EXIT
"$bin" -t --version
printf '%s\n' "$secret" | "$bin" -t --non-interactive --stdin --create "$file" \
    --volume-type=normal --size=16M --encryption=AES --hash=SHA-512 \
    --filesystem=FAT --pim=0 --keyfiles='' --random-source=/dev/urandom >/dev/null
for mode in rw ro; do
    opts=()
    if [[ "$mode" == ro ]]; then opts+=(-m ro); fi
    printf '%s\n' "$secret" | "$bin" -t --non-interactive --stdin --pim=0 --keyfiles='' \
        --protect-hidden=no "${opts[@]}" "$file"
    mounted=1
    point=$("$bin" -t --list "$file" | sed -n 's|^[0-9][0-9]*: [^ ]* /dev/[^ ]* ||p')
    [[ -n "$point" && "$point" == /run/media/* ]] && mountpoint -q "$point" || exit 3
    for flag in "$mode" nodev nosuid noexec; do
        findmnt -rn -o OPTIONS --target "$point" | grep -qw "$flag" || exit 4
    done
    dev=$(findmnt -rn -o SOURCE --target "$point")
    if ! udevadm info -q property -n "$dev" | grep -qx 'UDISKS_IGNORE=1'; then
        echo 'Правило udev не сработало. Проверьте 81-hcdesk.rules.' >&2
        exit 5
    fi
    mapped=$(basename "$(readlink -f "$dev")")
    parents=(/sys/class/block/"$mapped"/slaves/loop*)
    loop=${parents[0]##*/}
    if [[ ${#parents[@]} != 1 || ! "$loop" =~ ^loop[0-9]+$ ]] || ! udevadm info -q property -n "/dev/$loop" | grep -qx 'UDISKS_IGNORE=1'; then
        echo 'GVfs может запросить PIM. Проверьте правило для зашифрованного loop в 81-hcdesk.rules.' >&2
        exit 5
    fi
    if [[ "$mode" == rw ]]; then
        printf 'HC Desk\n' > "$point/pilot.txt"
    else
        [[ $(cat "$point/pilot.txt") == 'HC Desk' ]]
    fi
    "$bin" -t --non-interactive -d "$file"
    mounted=0
    echo "$mode — успешно"
done
grants=$(LC_ALL=C pkcheck --list-temp)
if grep -q 'org.freedesktop.udisks2\.' <<<"$grants"; then
    echo 'Обнаружено временное разрешение UDisks2. Результат недействителен.' >&2
    exit 6
fi
echo 'Тестовый том подключён, проверен и отключён.'
