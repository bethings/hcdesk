<img src="packaging/hcdesk.svg" alt="" width="76" align="right">

# HC Desk 1.0 Beta

[Русский](README.md) · **English** · [Release](https://github.com/bethings/hcdesk/releases/tag/v1.0.0-beta.1)

**HC Desk lets employees open documents in VeraCrypt file containers on RED OS 7.3 without sudo privileges or an administrator password.** They only need the password for the container.

**[Download the x86_64 installer](https://github.com/bethings/hcdesk/releases/download/v1.0.0-beta.1/hcdesk-1.26.31-6.el7.x86_64.rpm)** · [Complete source ZIP](https://github.com/bethings/hcdesk/archive/refs/tags/v1.0.0-beta.1.zip) · [Source RPM](https://github.com/bethings/hcdesk/releases/download/v1.0.0-beta.1/hcdesk-1.26.31-6.el7.src.rpm) · [SHA-256](https://github.com/bethings/hcdesk/releases/download/v1.0.0-beta.1/SHA256SUMS)

> [!WARNING]
> Use only standard volumes with the default PIM and a UTF-8 password. **Never open an outer volume containing a hidden volume.** Writes can destroy the hidden data because this build lacks hidden-volume protection. Test on a backup copy first.

## Why HC Desk exists

An employee opens an encrypted container of work documents every morning on a domain-managed computer. They know the volume password, but VeraCrypt may also ask for an administrator password to mount it. That second prompt can turn a routine task into a daily call to IT.

With HC Desk, an administrator installs the RPM once. Employees then select the container, enter its password, work with their files and dismount the volume themselves. IT can keep the root password private and leave employees on standard accounts.

HC Desk asks the system UDisks2 service to mount the volume. UDisks2 checks the permissions of the current local session. If policy denies the operation, HC Desk reports the denial without prompting for administrator credentials.

## Install

An administrator runs the following command from the download directory. DNF needs access to the configured RED OS dependency repositories.

```bash
sudo dnf install ./hcdesk-1.26.31-6.el7.x86_64.rpm
```

The `.src.rpm` file is for rebuilding. The beta packages are unsigned. Compare the published checksums to detect download corruption and follow your organization's package signing policy.

## Use

1. Open **HC Desk** from the desktop or application menu. The installer attempts to add a shortcut in open graphical sessions. XDG autostart checks the shortcut on each graphical login, including new profiles. Volumes are mounted manually.
2. Pick an empty slot, click **Select File**, then **Mount**. Enter the volume password.
3. Double-click the mounted row to open its folder. UDisks2 chooses the mount path.
4. Close open files and click **Dismount** before logging out. Closing the window alone may leave the volume mounted.

![HC Desk showing available slots in the Russian locale](docs/main.png)

![Volume password prompt with default PIM](docs/password.png)

## Scope

- Tested on RED OS 7.3 x86_64 with kernel 6.1, loop `diskseq`, UDisks2 2.9.3, Cinnamon, Nemo and SELinux Enforcing. The test container used AES, SHA-512 and FAT. Site-specific domain and SSSD policies remain untested.
- The active local session must have UDisks2 permissions. The package preserves Polkit, sudoers and SELinux policies. Desktop icons depend on XDG desktop support and write access.
- The supported beta workflow is opening an existing local file. Keyfiles, custom PIM, hidden volumes, physical drives, partitions and custom mount paths are unsupported. Avoid opening the same container on multiple computers.
- The RPM enables TCRYPT detection and installs system-wide udev rules. Other disk images can be affected. Some diagnostics are in Russian. [System changes and removal](docs/deployment.md#english).

[Build from source](docs/build.md#english) · [Test results](docs/tests.md#english) · [HC Desk patch](packaging/hcdesk.patch) · [Report an issue](https://github.com/bethings/hcdesk/issues)

## Credits and licensing

HC Desk is an independent Linux modification of VeraCrypt 1.26.31. Version 1.0 Beta identifies the first public HC Desk release. The RPM retains the upstream version and build number. Portions are governed by the **TrueCrypt License 3.0** and **Apache License 2.0**. See [LICENSE](LICENSE) for the full text and [NOTICE](packaging/NOTICE) for attribution. Copyright 2003–2012 TrueCrypt Developers Association. Copyright 2013–2026 IDRIX, AM Crypto and other contributors.

Based on TrueCrypt, freely available at [http://www.truecrypt.org/](http://www.truecrypt.org/)

This product uses components written by Paul Le Roux &lt;pleroux@swprofessionals.com&gt;
