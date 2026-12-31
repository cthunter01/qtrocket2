**This is a trial version.** It does what 1.0 is meant to do, but it has run on few computers so far. If something goes wrong, Help > Bug report collects what we need to know. Please post it at https://github.com/cthunter01/qtrocket2/issues.

## Download

| System | File |
| --- | --- |
| Windows 10 and 11, 64-bit | `QtRocket-@VERSION@-windows-x86_64.zip` |
| macOS 14.4 or newer | `QtRocket-@VERSION@-macos-universal.dmg` |
| Linux, 64-bit, from about 2022 on (Ubuntu 22.04, Debian 12 or newer) | `QtRocket-@VERSION@-linux-x86_64.AppImage` |

The files named `QtRocket-cli` hold only the command-line tool. On Windows it is in the zip.

### Your system will ask before the first start

QtRocket is not code-signed. A signature would tell Windows and macOS who made the program. Without one they do not know it, so they stop it and ask you. That does not mean something bad was found, and it does not promise that all is well either: you decide whether you trust this page. Each new version is asked about again.

**Windows**
1. Right-click the zip and choose **Extract All**. QtRocket does not start from inside the zip.
2. Open the folder `bin` and start `QtRocket.exe`. If "Windows protected your PC" appears, click **More info**, then **Run anyway**.

If **Smart App Control** is on (Windows 11), Windows blocks this version, and there is no exception for a single program. Please do not turn it off just for QtRocket. You can see whether it is on under Windows Security > App & browser control.

**macOS**
1. Open the disk image and drag QtRocket to **Applications**.
2. Open it there. macOS says it could not verify QtRocket. Click **Done**, not Move to Trash.
3. Open **System Settings > Privacy & Security**, scroll down to Security and click **Open Anyway**. The button stays for about an hour.
4. macOS asks once more. This time click **Open Anyway** (or **Open**), not Done and not Move to Trash. Then confirm with an administrator's password or Touch ID.

On macOS 14 you can instead Control-click QtRocket, choose **Open** and confirm.

**Linux**
1. Make the file executable: right-click it, open Properties and allow it to run as a program, or use `chmod +x QtRocket-@VERSION@-linux-x86_64.AppImage` in a terminal.
2. Double-click it.

If nothing happens (a terminal shows "Cannot mount AppImage"), install your system's package `fuse3`. Or open a terminal in the file's folder, unpack it once with `./QtRocket-@VERSION@-linux-x86_64.AppImage --appimage-extract` and from then on start `./squashfs-root/AppRun`.

### Check your download

`SHA256SUMS` lists each file's checksum. Compare it with your own file's. Open a terminal (on Windows PowerShell) and go to the folder of your download first, usually with `cd ~/Downloads`:
- Windows (PowerShell): `Get-FileHash QtRocket-@VERSION@-windows-x86_64.zip`. Capital and small letters do not matter.
- macOS: `shasum -a 256 QtRocket-@VERSION@-macos-universal.dmg`
- Linux: `sha256sum --check --ignore-missing SHA256SUMS`, with `SHA256SUMS` downloaded into the same folder

The same number means that your file is the one published here. It does not say who published it. For a file whose name begins with `QtRocket`, GitHub's command-line tool can show that it comes from this repository's release workflow: `gh attestation verify <file> --repo cthunter01/qtrocket2`. The tool wants you to log in to GitHub first.

### Source code

QtRocket's source is the archive "Source code" below. The libraries built into the programs are listed in its file `NOTICE`, each with its version and its address; the build fetches that very version (`cmake/Dependencies.cmake`). The programs use Qt @QT_VERSION@ under the GNU LGPL version 3; its source is attached as `qtbase-everywhere-src-@QT_VERSION@.tar.xz` and `qtsvg-everywhere-src-@QT_VERSION@.tar.xz`. We built the Qt in the Windows zip ourselves from these files, unchanged, with the script `packaging/windows/build-qt.ps1`.

The AppImage starts with the runtime of the AppImage project, which holds libfuse under the GNU LGPL version 2.1, and squashfuse. Their sources are attached as `type2-runtime-20251108.tar.gz`, `fuse-3.15.0.tar.xz` and `squashfuse-0.5.2.tar.gz`.
