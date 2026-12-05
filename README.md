# libpkgcompat

A reusable C library that maps generic package-management operations onto the host's native package manager.

`libpkgcompat` provides a unified API for interacting with package managers across different Unix-like operating systems, without requiring applications to implement backend-specific commands themselves.

- **Backend abstraction** — applications use one API regardless of the underlying package manager.
- **Multiple backend detection** — detects all available supported package managers instead of assuming only one exists.
- **Direct execution** — invokes native package-manager executables directly, without relying on PackageKit, D-Bus, or shell command strings.
- **No privilege escalation** — never invokes `sudo` or attempts to elevate privileges automatically.
- **Reusable library** — provides shared and static libraries for integration into other applications.

---

## Supported Systems & Package Managers

The library can detect the following package managers:

| System | Package manager | Executable |
|---|---|---|
| Fedora, RHEL 8+, CentOS Stream, Rocky, AlmaLinux, Amazon Linux, Oracle Linux | dnf | `dnf` |
| Older RHEL/CentOS 7 | yum | `yum` |
| Arch, Manjaro, EndeavourOS, Garuda, MSYS2 | pacman | `pacman` |
| openSUSE Leap / Tumbleweed, SLES | zypper | `zypper` |
| Gentoo, Funtoo | emerge (Portage) | `emerge` |
| Alpine, postmarketOS | apk | `apk` |
| Void Linux | xbps | `xbps-install` |
| OpenWrt | opkg | `opkg` |
| Solus | eopkg | `eopkg` |
| Mageia, OpenMandriva | urpm | `urpmi` |
| Slackware | slackpkg | `slackpkg` |
| NixOS | nix-env | `nix-env` |
| CRUX | prt-get | `prt-get` |
| Guix System | guix | `guix` |
| FreeBSD, GhostBSD | pkg | `pkg` |
| Haiku | pkgman | `pkgman` |
| NuTyX | cards | `cards` |

Detection checks executable availability through `PATH`. Multiple backends can be detected on the same system, which is particularly useful on distributions such as Bedrock Linux.

---

## Supported Operations

The library provides a common interface for the following operations:

### Package management

- `update`
- `upgrade`
- `upgrade_pkg`
- `full_upgrade`
- `autoremove`
- `install`
- `reinstall`
- `remove`
- `purge`

### Package information

- `search`
- `show`
- `list_all`
- `list_installed`
- `list_upgradable`

### Package cache

- `download`
- `clean`
- `autoclean`

### Execution options

- Non-interactive mode
- Simulation / dry-run mode

Backend-specific support varies. Unsupported operations are reported rather than being translated into fabricated commands.

---

## API Overview

The public API is exposed through:

```c
#include <pkgcompat.h>
```

### Backend detection

`pkgcompat_detect()` enumerates the available supported package managers.

```c
PkgcompatBackend *backends = NULL;

int count = pkgcompat_detect(&backends);

if (count < 0) {
    /* Handle detection error */
}

/* Inspect available backends */

pkgcompat_free(backends, count);
```

### Creating a context

A `Pkgcompat` context represents an instance configured for a selected backend.

```c
Pkgcompat *ctx = pkgcompat_create("pacman");

if (!ctx) {
    /* Handle unavailable backend */
}
```

### Configuring options

Options can be configured through `pkgcompat_set_options()`.

```c
PkgcompatOptions options = {
    .noninteractive = 1,
    .simulate = 0
};

pkgcompat_set_options(ctx, &options);
```

### Executing operations

Operations are exposed as library functions and use the selected backend's native command mapping.

```c
pkgcompat_update(ctx);
pkgcompat_install(ctx, packages, count);
pkgcompat_upgrade(ctx);
pkgcompat_remove(ctx, packages, count);
```

The exact signatures and available fields are defined in `include/pkgcompat.h`.

### Cleanup

```c
pkgcompat_destroy(ctx);
```

---

## Version Pinning

Package version syntax differs between package managers.

| Backend | Version format |
|---|---|
| dnf / yum / xbps | `name-version` |
| zypper / apk | `name=version` |
| emerge | `=name-version` |
| Other backends | No equivalent supported format |

Where a backend does not support version pinning, the library strips the requested version and reports a warning rather than generating an invalid command.

---

## Special Backend Behaviour

Some operations require backend-specific handling:

- **pacman:** autoremove is reproduced by identifying orphaned dependencies and removing them.
- **emerge:** installed packages are enumerated by scanning `/var/db/pkg`.
- **slackpkg:** installed packages are enumerated by scanning `/var/log/packages`.
- **apk:** does not provide an autoremove equivalent.

---

## Building

The project uses Make.

```sh
make
```

The build produces:

- `libpkgcompat.so` — shared library.
- `libpkgcompat.a` — static library.

Clean build artifacts:

```sh
make clean
```

---

## Cloud Build (GitHub Actions)

The repository includes a GitHub Actions workflow at `.github/workflows/build.yml`.

The workflow builds the library for:

| Architecture | libc |
|---|---|
| x86_64 | glibc |
| x86_64 | musl |
| aarch64 | glibc |
| aarch64 | musl |

Each build produces both shared (`.so`) and static (`.a`) libraries.

### Workflow triggers

- Pushes to `master` or `main`.
- Pull requests.
- Manual execution through the GitHub Actions interface.
- Version tags matching `v*` trigger a GitHub Release.

Build artifacts are uploaded separately for each architecture and libc combination. Version tags publish the resulting libraries as release assets.

---

## Design Principles

1. **No privilege escalation.**  
   The library never invokes `sudo`. Applications decide how privileged operations are handled.

2. **No shell command construction.**  
   Native package managers are executed directly using argument vectors.

3. **Backend independence.**  
   Applications interact with a common API rather than implementing individual package-manager integrations.

4. **No fabricated operations.**  
   Unsupported operations are reported instead of silently executing unrelated commands.

5. **Explicit resource management.**  
   Contexts and allocated backend lists have corresponding cleanup functions.

6. **Minimal dependencies.**  
   The library relies on native package-manager executables and standard system interfaces.

---

## References

The original package-manager mapping work draws inspiration from:

- `icy/pacapt`
- `Itai-Nelken/aptpac`
- `rami3l/pacaptr`
- `sigoden/upt`

The backend mapping table is maintained in `src/backends.h`.