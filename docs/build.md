# Сборка HC Desk · Build HC Desk

[Русский](../README.md) · [English](#english)

Собирайте в РЕД ОС 7.3 x86_64 из каталога, где лежит `build.sh`. Установите зависимости от имени администратора, затем запустите сборку под обычным пользователем. Доступ к сети во время компиляции не требуется.

```bash
sudo dnf install rpm-build gcc-c++ make yasm wxGTK3-devel glib2-devel fuse-devel pcsc-lite-devel pkgconfig patch librsvg2-tools tar xz
./build.sh
(cd dist && sha256sum -c SHA256SUMS)
```

Скрипт собирает двоичный и исходный RPM в `dist/`. Для маломощного компьютера используйте `JOBS=2 ./build.sh`. Укажите временный каталог без пробелов через `TMPDIR`, если стандартный `/var/tmp` недоступен. Контрольные суммы относятся к файлам конкретной сборки. Время и окружение могут влиять на результат.

Альтернативный вариант с теми же установленными зависимостями — пересборка из скачанного исходного RPM.

```bash
rpmbuild --rebuild hcdesk-1.26.31-6.el7.src.rpm
```

## English

Start in the root of the source tree on RED OS 7.3 x86_64. Run the dependency installation command above as an administrator. Build as an ordinary user with `./build.sh`. All source inputs are present, so the build itself can run offline. Set `JOBS=2` for a smaller machine. Use a temporary directory without spaces. The default is `/var/tmp`.

The binary RPM, source RPM and checksums are written to `dist/`. The checksums describe a particular build. Timestamps and toolchain differences may change the output. Alternatively, with the same prerequisites, use the `rpmbuild --rebuild` command above.

## Состав исходников · Source layout

- [upstream](../upstream) — файлы для Linux из архива VeraCrypt 1.26.31. Unmodified Linux build inputs from `VeraCrypt_1.26.31_Source.tar.bz2`, SHA-256 `6e9447c63a3a9c6f2b17ae4341caf973ed327bf7c9458b7d0c8f4f7b20a62da2`. Unused platform packages, artwork, binaries and documentation are omitted. [Upstream project](https://github.com/veracrypt/VeraCrypt).
- [backend](../backend) — работа с UDisks2. The session backend passes an open file descriptor over D-Bus and uses non-interactive authorization.
- [packaging/hcdesk.patch](../packaging/hcdesk.patch) — изменения интерфейса и службы. UI, resource, build and service changes applied during RPM preparation.
- [packaging/hcdesk.spec](../packaging/hcdesk.spec) — сборка и системные файлы. RPM build, dependencies and installation hooks.
- [LICENSE](../LICENSE) · [NOTICE](../packaging/NOTICE) — TrueCrypt License 3.0 and Apache License 2.0. Based on TrueCrypt, freely available at [http://www.truecrypt.org/](http://www.truecrypt.org/).
