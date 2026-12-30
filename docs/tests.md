# Проверки · Test coverage

[Русский](../README.md) · [English](#english)

РЕД ОС 7.3 x86_64, ядро 6.1.194, UDisks2 2.9.3, SELinux Enforcing. Использовался одноразовый обычный контейнер 16 МиБ с AES, SHA-512, FAT и стандартным PIM.

| Сборка | Что проверено | Результат |
| --- | --- | --- |
| 1.26.31-6 | Контрольные суммы, пробная транзакция обновления RPM, сверка исходного пакета с деревом репозитория | Успешно |
| 1.26.31-6 | Исполняемый файл из RPM, выбор файла в графическом интерфейсе, один пароль тома, подключение и отключение | Успешно |
| 1.26.31-6 | Запись и повторное открытие только для чтения, флаги монтирования, метки udev, проверка скрипта ярлыка | Успешно |
| 1.26.31-5 | Установка и обновление, новый локальный пользователь без sudo, вход в Cinnamon, появление ярлыка, двойной щелчок, чтение и запись | Успешно |

Для проверки сборки 6 исполняемый файл и скрипт извлечены из RPM. Использовались установленные системные правила сборки 5. Серверная часть подключения, правила udev и скрипты развёртывания в этих сборках совпадают. Полный цикл новой установки и входа пользователя без sudo проверялся на сборке 5. Результаты не заменяют пилот в реальном домене или аудит безопасности.

## Повторная проверка · Repeat after installation

Запустите из каталога проекта в графическом сеансе без sudo. Для проверки ярлыка нужен пакет `desktop-file-utils`. Первый скрипт создаёт временный том, записывает строку, заново открывает том только для чтения и сверяет данные. Второй использует временные каталоги.

```bash
./tests/pilot.sh
./tests/shortcut.sh
```

## English

The test system ran RED OS 7.3 x86_64 with kernel 6.1.194, UDisks2 2.9.3 and SELinux Enforcing. Tests used a disposable 16 MiB normal AES/SHA-512/FAT volume with default PIM.

Build 6 passed package digest checks, an RPM upgrade dry run and comparison of the source RPM with the repository. The extracted GUI binary mounted and dismounted the test file after one volume password. The command-line test verified a write followed by a read-only remount, mount flags and udev properties. The shortcut helper passed separate profile tests.

Build 6 was tested with build 5 system integration already installed. Both builds use identical session backend, udev rules and deployment scripts. Full install, update and first login with a local non-sudo account were tested on build 5, including a double-click on the automatically created Cinnamon desktop icon. Actual domain policies and independent security review remain outside this test.

Run the commands above as a desktop user after installation. The shortcut test requires `desktop-file-utils`. Tests use temporary directories and a disposable volume.
