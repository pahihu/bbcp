# BlackBox Component Builder cross-platform

## Supported operating systems

List of supported operating systems:
* Windows
* GNU/Linux (amd64, i386)
* OpenBSD (i386)
* FreeBSD (amd64, i386)
* NetBSD (i386)

macOS on Apple Silicon (arm64) is available as a development port on the
`64bit` branch. See [the macOS build and test status](#macos-on-apple-silicon-arm64).

Tested on:
* Windows XP, 7, 10, 11
* GNU/Linux:
  * Ubuntu 16.04/18.04/20.04 LTS
  * Debian 9.3, 9.4, 10.4 (Xfce/Mate/GNOME/Cinnamon)
  * Linux Mint 19.1/19.2/19.3/20 (Cinnamon)
  * Fedora 31
  * Red Hat Enterprise Linux Server 6.3
  * CentOS 8
  * Arch Linux 4.9.6
  * Manjaro Linux 18.0.4, 21.2.0
  * Alt Education 9.1
* OpenBSD 7.8 (i386)
* FreeBSD 14.3 (amd64, i386)
* NetBSD 10.1 (i386)

## Packages

Packages available [here](https://blackbox.oberon.org/download)

## Build

### Install dependencies

#### Ubuntu 20/22 LTS, Mint 20/22 (amd64)

	sudo dpkg --add-architecture i386
	sudo apt update
	sudo apt install libgtk2.0-0:i386 gtk2-engines:i386 gtk2-engines-murrine:i386 libcanberra-gtk-module:i386

#### Debian 9/10 (amd64)

	sudo dpkg --add-architecture i386
	sudo apt update
	sudo apt install libgtk2.0-0:i386 gtk2-engines:i386 gtk2-engines-murrine:i386 libcanberra-gtk-module:i386 gtk2-engines-pixbuf:i386 libatk-adaptor:i386 libgail-common:i386 gnome-themes-standard:i386

#### Arch-based distributions (amd64)

	sudo pacman -S multilib/lib32-gtk2
	sudo pacman -Rc lib32-librsvg

#### Fedora (amd64)

	sudo dnf install gtk2.i686 gtk2-devel.i686

#### Alt Education 9.1 (amd64)

	apt-get install i586-libgtk+2-devel.32bit

#### OpenBSD (i386)

	doas pkg_add libiconv gtk+2

#### FreeBSD (i386)

	pkg install gtk2

#### FreeBSD (amd64)

You need the i386 GTK2 libraries.

They can be installed via an *jail*.

To create an i386 jail, follow the official FreeBSD [Handbook](https://docs.freebsd.org/en/books/handbook/jails/#classic-jail).

Don't forget to change the download link from `amd64` to `i386` when fetching the base system.

Inside the jail:

	pkg install gtk2

Then, specify the path to these labraries before running the BlackBox GUI:

	export LD_32_LIBRARY_PATH=<jail path>/usr/local/lib

Replace `<jail path>` with the path to your jail root (for example, `/usr/jails/containers/i386`).

#### NetBSD (i386)

	pkg_add gtk2+

### Build

#### Build GNU/Linux version

	./build-linux

#### Bootstrap native GNU/Linux amd64

On x86-64 Linux with glibc, run:

	./build-linux-amd64
	cd build/linux-amd64
	./run-BlackBoxInterp

The first build uses the checked-in i686 `dev0Linux` seed and requires an i386
glibc runtime. The generated amd64 interpreter then rebuilds the compiler and
links the native interpreter and GUI. The output uses separate module and symbol
directories. Pass an unused output path to `build-linux-amd64` to change it.

On systems that cannot execute i686 binaries directly, set
`BBCP_I386_RUNNER` to the absolute path of a wrapper that runs its executable
argument under `qemu-i386` with an i386 glibc sysroot. If the seed cannot enumerate
source files on your filesystem, set `TMPDIR` to a writable, executable tmpfs.

Run `./run-BlackBox` from the output directory to start the GUI. It requires
amd64 GTK 2 libraries and an X display. From the repository root,
`./Check/LinuxAmd64/run` exercises the native compiler and dynamic loader.

#### Build OpenBSD version

	./build-openbsd

#### Build FreeBSD version

	./build-freebsd

#### Build NetBSD version

	./build-netbsd

#### Build Windows version

	./build-windows

On Windows, these commands can be run from [MSYS2](https://www.msys2.org/)

There is also a *build-windows.bat* script that can be used to build the Windows version from Windows or Wine

#### Bootstrap native Windows x64

From Command Prompt on Windows x64, run:

	build-windows-amd64.bat
	Check\WindowsAmd64\run.bat

The script uses the checked-in i686 `dev0.exe` under WOW64 for the initial
bootstrap. The first x64 interpreter then rebuilds the compiler and links
`BlackBoxInterp.exe`, `BlackBox.exe`, and `BlackBoxMDI.exe` as PE32+ executables
in `build\windows-amd64`.

To rebuild with an existing x64 installation, supply a new output directory
and the directory containing the existing interpreter and its code files:

	build-windows-amd64.bat build\windows-amd64-next build\windows-amd64

That rebuild uses the x64 compiler throughout. The x64 build includes the
Windows IDE and command-line compiler. The legacy `Com`, `Ctl`, and `Ole`
subsystems require 32-bit COM interface support.

#### macOS on Apple Silicon (arm64)

The native Component Pascal compiler generates AArch64 code, loads OCF
modules through the native runtime, and can rebuild itself. The command-line
compiler and linker can produce a second-generation ARM64 Mach-O executable.
The GUI candidate uses the shared BlackBox GTK 2 backend with Quartz and
includes the document editor and native editor compiler commands.

To try the staged application bundle, run these commands from the repository
root on Apple Silicon with the Apple command-line tools, libffi and an ARM64
GTK 2 Quartz stack installed:

```sh
tar -xzf Check/bbcp-arm64-application-candidate.tar.gz
Dev/Arm64/build-application --finish "$PWD/BlackBox-candidate.app"
open "$PWD/BlackBox-candidate.app"
```

Apple Silicon checks have passed for GTK drawing and native trap backtraces,
including tagged-pointer values and fixed-array previews in the Quartz trap
window. Scalar record-field previews have passed under Linux ARM64/QEMU and
still need a hardware run on macOS. Broader interactive GUI coverage,
including cross-application clipboard use and drag-and-drop, is tracked in
the [Apple Silicon test runbook](Check/bbcp-apple-silicon-tests.md).

See the [ARM64 developer notes](Dev/Arm64/README.md) for bootstrap and
cross-compilation details.

## Install

### Install dependencies

#### Debian-based distributions

	sudo apt install pax

#### Arch-based distributions

	sudo pacman -S pax

#### Fedora

	sudo dnf install pax

### Install

#### GNU/Linux

	./export-linux <outputDirectory>

#### OpenBSD

	./export-openbsd <outputDirectory>

#### FreeBSD

	./export-freebsd <outputDirectory>

#### NetBSD

	./export-netbsd <outputDirectory>

#### Windows

	./export-windows <outputDirectory>

## Run

### BlackBox Component Builder (GUI)

#### On Windows

Run tiled version:

	BlackBox.exe

Run MDI version:

	BlackBoxMDI.exe

#### On other operating systems

	./run-BlackBox

Symbolic link to this script can be created to run from any directory:

	mkdir -p ~/bin && ln -s $(readlink -f run-BlackBox) ~/bin/blackbox

And then BlackBox Component Builder (GUI) can be run with *blackbox* command from anywhere.
The current directory will be used as a BlackBox *secondary* directory.

### BlackBox Component Builder (command line interpreter)

#### On Windows

	BlackBoxInterp.exe

#### On other operating systems

	./run-BlackBoxInterp

Symbolic link to this script can be created to run from any directory:

	mkdir -p ~/bin && ln -s $(readlink -f run-BlackBoxInterp) ~/bin/blackbox-cli

And then BlackBox Component Builder (command line interpreter) can be run with *blackbox-cli* command from anywhere.
The current directory will be used as a BlackBox *secondary* directory.

## Authors

* Oberon microsystems AG
* BlackBox Framework Center
* OberonCore
* Ivan Denisov
* Igor Dehtyarenko
* Anton Dmitriev
* Alexander Shiryaev
* Ketmar Dark
