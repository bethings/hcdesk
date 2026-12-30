# Развёртывание · Deployment

[Русский](../README.md) · [English](#english)

## Системные изменения

- HC Desk работает от имени сотрудника. UDisks2 принимает уже открытый файл, выполняет разблокировку и монтирование. Пароль тома передаётся службе по системной шине D-Bus. Для доверенной рабочей станции важны и защита системных служб, и контроль локальных администраторов.
- При отсутствии `/etc/udisks2/tcrypt.conf` установщик создаёт ссылку на пустой файл в `/usr/share/hcdesk/`. Существующие настройки сохраняются. После изменения установщик пытается перезапустить работающий UDisks2 при отсутствии активных заданий. Устанавливайте пакет вне дисковых операций. Если служба занята, настройка применится после её следующего запуска.
- [Правила udev](../packaging/81-hcdesk.rules) исключают из автоматической обработки GVfs некоторые файловые loop-устройства без сигнатур и расшифрованные файловые отображения TCRYPT. Это снижает риск второго диалога PIM. Правила действуют на весь компьютер, включая подходящие образы других приложений. Том может отсутствовать в боковой панели файлового менеджера.
- [Скрипт ярлыка](../packaging/hcdesk-shortcut) запускается от имени сотрудника. Он использует XDG и метаданные доверия GIO. Удалённый ярлык создаётся снова при графическом входе. Одноимённые посторонние файлы и ссылки сохраняются. Если значки отключены политикой, используйте меню приложений.

## Проверка и удаление

Проверьте `loginctl show-session "$XDG_SESSION_ID" -p Active -p Remote` в терминале сотрудника. Для локального сеанса ожидаются `Active=yes` и `Remote=no`. При отказе администратор может проверить журнал UDisks2 и Polkit, а также события SELinux. Скрывайте пути, логины и другие личные данные перед отправкой отчётов. Не публикуйте пароли, ключи или контейнеры.

Для удаления сначала отключите тома и закройте HC Desk. Затем администратор выполняет `sudo dnf remove hcdesk`. Пакет удаляет управляемую ссылку TCRYPT и пытается убрать неизменённые управляемые ярлыки в доступных сеансах. В профилях пользователей, вышедших из системы, ярлыки могут остаться.

## English

- HC Desk runs as the desktop user. The system UDisks2 service receives the open file descriptor and the volume password over the system bus to unlock and mount the volume. Use a trusted workstation and trusted system administrators.
- If missing, `/etc/udisks2/tcrypt.conf` becomes a link to an empty file under `/usr/share/hcdesk/`. Existing settings are preserved. When the setting changes, the installer tries to restart a running UDisks2 service if it has no active jobs. Avoid disk operations during installation. A busy service picks up the change at its next start.
- [udev rules](../packaging/81-hcdesk.rules) suppress GVfs automount attempts for certain unidentified whole-file loop devices and decrypted TCRYPT mappings backed by files. This avoids duplicate password prompts. The rules can also affect images used by other programs. A mounted volume may be missing from the file manager sidebar.
- The [shortcut helper](../packaging/hcdesk-shortcut) runs as the user, follows XDG desktop settings and sets GIO trust metadata. Deleted shortcuts are recreated at graphical login. Unrelated files and symlinks are preserved. Use the applications menu if desktop icons are disabled.
- Check for an active, local session with the `loginctl` command above. Administrators can review UDisks2, Polkit and SELinux logs. Remove identifying information before reporting problems. Never upload passwords, keys or containers.
- Dismount volumes, close HC Desk, then run `sudo dnf remove hcdesk`. Removal cleans up the managed TCRYPT link and tries to remove unmodified managed shortcuts in available sessions. Signed-out users may retain a shortcut.
