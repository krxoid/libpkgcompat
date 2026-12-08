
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

/*
 * Output handling:
 * Pass NULL to discard a stream.
 * Pass a char ** to capture it.
 * Captured strings are null-terminated and must be freed by the caller.
 */

/* System operations */
int pkgcompat_update(Pkgcompat *ctx,
                     char **stdout_output,
                     char **stderr_output);

int pkgcompat_upgrade(Pkgcompat *ctx,
                      char **stdout_output,
                      char **stderr_output);

int pkgcompat_full_upgrade(Pkgcompat *ctx,
                           char **stdout_output,
                           char **stderr_output);

int pkgcompat_autoremove(Pkgcompat *ctx,
                         char **stdout_output,
                         char **stderr_output);

/* Package operations */
int pkgcompat_install(Pkgcompat *ctx,
                      const char *const packages[],
                      int count,
                      char **stdout_output,
                      char **stderr_output);

int pkgcompat_reinstall(Pkgcompat *ctx,
                        const char *const packages[],
                        int count,
                        char **stdout_output,
                        char **stderr_output);

int pkgcompat_upgrade_package(Pkgcompat *ctx,
                              const char *const packages[],
                              int count,
                              char **stdout_output,
                              char **stderr_output);

int pkgcompat_remove(Pkgcompat *ctx,
                     const char *const packages[],
                     int count,
                     char **stdout_output,
                     char **stderr_output);

int pkgcompat_purge(Pkgcompat *ctx,
                    const char *const packages[],
                    int count,
                    char **stdout_output,
                    char **stderr_output);

/* Information operations */
int pkgcompat_search(Pkgcompat *ctx,
                     const char *const keywords[],
                     int count,
                     char **stdout_output,
                     char **stderr_output);

int pkgcompat_show(Pkgcompat *ctx,
                   const char *const packages[],
                   int count,
                   char **stdout_output,
                   char **stderr_output);

int pkgcompat_download(Pkgcompat *ctx,
                       const char *const packages[],
                       int count,
                       char **stdout_output,
                       char **stderr_output);

/* Listing operations */
int pkgcompat_list_all(Pkgcompat *ctx,
                       char **stdout_output,
                       char **stderr_output);

int pkgcompat_list_installed(Pkgcompat *ctx,
                             char **stdout_output,
                             char **stderr_output);

int pkgcompat_is_installed(Pkgcompat *ctx,
                           const char *package,
                           char **stdout_output,
                           char **stderr_output);

int pkgcompat_list_upgradable(Pkgcompat *ctx,
                              char **stdout_output,
                              char **stderr_output);

/* Cache operations */
int pkgcompat_clean(Pkgcompat *ctx,
                    char **stdout_output,
                    char **stderr_output);

int pkgcompat_autoclean(Pkgcompat *ctx,
                        char **stdout_output,
                        char **stderr_output);

/* Generic execution */
int pkgcompat_execute(Pkgcompat *ctx,
                      const char *const argv[],
                      char **stdout_output,
                      char **stderr_output);

#ifdef __cplusplus
}
#endif

#endif
