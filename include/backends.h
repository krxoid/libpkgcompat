
#ifndef PKGCOMPAT_BACKENDS_H
#define PKGCOMPAT_BACKENDS_H

/* Version pinning formats */
enum {
    PIN_DASH,   /* name-version   (dnf/yum/xbps) */
    PIN_EQ,     /* name=version   (zypper/apk)   */
    PIN_EMERGE, /* =name-version  (emerge)       */
    PIN_NONE    /* Unsupported: remove version and warn (pacman, etc.) */
};

/* Each operation is a NULL-terminated argv prefix template.
 * Operations that require a package name (install/remove/.../show)
 * append the package name after this template.
 * A value of {0} (first element is empty) indicates that the backend
 * does not support this operation. */
typedef struct {
    const char *name;               /* Executable name used for detection/execution */
    int pin;                        /* PIN_* */
    const char *update[8];
    const char *upgrade[8];         /* Upgrade all installed packages */
    const char *upgrade_pkg[8];     /* Upgrade only the specified package (--only-upgrade) */
    const char *full_upgrade[8];    /* Full system upgrade that may remove/install packages */
    const char *autoremove[8];
    const char *install[8];
    const char *reinstall[8];       /* {0} -> fall back to install */
    const char *remove[8];
    const char *purge[8];           /* {0} -> fall back to remove */
    const char *search[8];
    const char *show[8];
    const char *download[8];
    const char *list_all[8];
    const char *list_installed[8];  /* {0} -> use special implementation */
    const char *is_installed[8];
    const char *list_upgradable[8];
    const char *clean[8];
    const char *autoclean[8];
    const char *noninteractive[8];  /* Non-interactive flag, appended after the template */
    const char *simulate[8];        /* Simulation flag, appended after the template */
} Backend;

extern Backend g_backends[];
extern int g_backend_count;

#endif
