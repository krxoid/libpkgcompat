
#ifndef PKGCOMPAT_H
#define PKGCOMPAT_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct Pkgcompat Pkgcompat;

typedef struct {
    const char *name;
} PkgcompatBackend;

/* Backend management */
int pkgcompat_detect(PkgcompatBackend **backends);
void pkgcompat_free(PkgcompatBackend *backends, int count);

/* Execution options */
typedef struct {
    int noninteractive;
    int simulate;
    int download_only;
    const char *const *extra_args;
    int extra_args_count;
} PkgcompatOptions;

/* Context management */
Pkgcompat *pkgcompat_create(const char *backend);
void pkgcompat_destroy(Pkgcompat *ctx);
int pkgcompat_set_options(Pkgcompat *ctx, PkgcompatOptions options);

/* System operations */
int pkgcompat_update(Pkgcompat *ctx);
int pkgcompat_upgrade(Pkgcompat *ctx);
int pkgcompat_full_upgrade(Pkgcompat *ctx);
int pkgcompat_autoremove(Pkgcompat *ctx);

/* Package operations */
int pkgcompat_install(Pkgcompat *ctx, const char *const packages[], int count);
int pkgcompat_reinstall(Pkgcompat *ctx, const char *const packages[], int count);
int pkgcompat_upgrade_package(Pkgcompat *ctx, const char *const packages[], int count);
int pkgcompat_remove(Pkgcompat *ctx, const char *const packages[], int count);
int pkgcompat_purge(Pkgcompat *ctx, const char *const packages[], int count);

/* Information operations */
int pkgcompat_search(Pkgcompat *ctx, const char *const keywords[], int count);
int pkgcompat_show(Pkgcompat *ctx, const char *const packages[], int count);
int pkgcompat_download(Pkgcompat *ctx, const char *const packages[], int count);

/* Listing operations */
int pkgcompat_list_all(Pkgcompat *ctx);
int pkgcompat_list_installed(Pkgcompat *ctx);
int pkgcompat_is_installed(Pkgcompat *ctx, const char *package);
int pkgcompat_list_upgradable(Pkgcompat *ctx);

/* Cache operations */
int pkgcompat_clean(Pkgcompat *ctx);
int pkgcompat_autoclean(Pkgcompat *ctx);

/* Generic execution */
int pkgcompat_execute(Pkgcompat *ctx, const char *const argv[]);

#ifdef __cplusplus
}
#endif

#endif
