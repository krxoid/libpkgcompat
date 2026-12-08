
#define _GNU_SOURCE

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <errno.h>
#include <dirent.h>
#include <fcntl.h>
#include <poll.h>

#include "pkgcompat.h"
#include "backends.h"

struct Pkgcompat {
    Backend *backend;
    PkgcompatOptions options;
};

typedef struct {
    char **v;
    size_t n;
    size_t cap;
} Argv;

/* ---------- Argument handling ---------- */

static void av_init(Argv *a)
{
    a->v = NULL;
    a->n = 0;
    a->cap = 0;
}

static int av_push(Argv *a, const char *s)
{
    if (a->n + 2 > a->cap) {
        size_t nc = a->cap ? a->cap * 2 : 16;
        char **nv = realloc(a->v, nc * sizeof(char *));

        if (!nv)
            return -1;

        a->v = nv;
        a->cap = nc;
    }

    a->v[a->n++] = (char *)s;
    a->v[a->n] = NULL;

    return 0;
}

static void av_free(Argv *a)
{
    free(a->v);
    av_init(a);
}

static int push_template(Argv *a, const char *const tmpl[])
{
    if (!tmpl)
        return 0;

    for (size_t i = 0; tmpl[i]; i++)
        if (av_push(a, tmpl[i]) < 0)
            return -1;

    return 0;
}

static int push_packages(Argv *a,
                         const char *const packages[],
                         int count)
{
    for (int i = 0; i < count; i++)
        if (av_push(a, packages[i]) < 0)
            return -1;

    return 0;
}

/* ---------- PATH lookup ---------- */

static int has_cmd(const char *name)
{
    if (!name || !*name)
        return 0;

    const char *path = getenv("PATH");

    if (!path || !*path)
        path = "/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin";

    if (strchr(name, '/'))
        return access(name, X_OK) == 0;

    const char *p = path;

    for (;;) {
        const char *colon = strchr(p, ':');
        size_t plen = colon ? (size_t)(colon - p) : strlen(p);

        size_t needed = plen + strlen(name) + 2;
        char *buf = malloc(needed);

        if (!buf)
            return 0;

        if (plen == 0)
            snprintf(buf, needed, "./%s", name);
        else
            snprintf(buf, needed, "%.*s/%s", (int)plen, p, name);

        struct stat st;
        int found = access(buf, X_OK) == 0 &&
                    stat(buf, &st) == 0 &&
                    S_ISREG(st.st_mode);

        free(buf);

        if (found)
            return 1;

        if (!colon)
            break;

        p = colon + 1;
    }

    return 0;
}

/* ---------- Backend detection ---------- */

int pkgcompat_detect(PkgcompatBackend **backends)
{
    if (!backends)
        return -1;

    *backends = NULL;

    PkgcompatBackend *found =
        calloc((size_t)g_backend_count, sizeof(*found));

    if (!found && g_backend_count > 0)
        return -1;

    int count = 0;

    for (int i = 0; i < g_backend_count; i++) {
        if (has_cmd(g_backends[i].name))
            found[count++].name = g_backends[i].name;
    }

    if (count == 0) {
        free(found);
        return 0;
    }

    *backends = found;
    return count;
}

void pkgcompat_free(PkgcompatBackend *backends, int count)
{
    (void)count;
    free(backends);
}

/* ---------- Context management ---------- */

Pkgcompat *pkgcompat_create(const char *backend)
{
    if (!backend)
        return NULL;

    for (int i = 0; i < g_backend_count; i++) {
        if (strcmp(g_backends[i].name, backend) == 0 &&
            has_cmd(g_backends[i].name)) {

            Pkgcompat *ctx = calloc(1, sizeof(*ctx));

            if (!ctx)
                return NULL;

            ctx->backend = &g_backends[i];
            return ctx;
        }
    }

    return NULL;
}

void pkgcompat_destroy(Pkgcompat *ctx)
{
    free(ctx);
}

int pkgcompat_set_options(Pkgcompat *ctx, PkgcompatOptions options)
{
    if (!ctx || options.extra_args_count < 0)
        return -1;

    if (options.extra_args_count > 0 && !options.extra_args)
        return -1;

    ctx->options = options;
    return 0;
}

/* ---------- Process execution ---------- */

static int run(char *const argv[],
               char **stdout_output,
               char **stderr_output)
{
    if (stdout_output)
        *stdout_output = NULL;

    if (stderr_output)
        *stderr_output = NULL;

    if (!argv || !argv[0])
        return 127;

    int out_pipe[2] = {-1, -1};
    int err_pipe[2] = {-1, -1};

    if (stdout_output && pipe(out_pipe) < 0)
        return 127;

    if (stderr_output && pipe(err_pipe) < 0)
        goto error;

    pid_t pid = fork();

    if (pid < 0)
        goto error;

    if (pid == 0) {
        if (stdout_output) {
            if (dup2(out_pipe[1], STDOUT_FILENO) < 0)
                _exit(127);
        } else {
            int fd = open("/dev/null", O_WRONLY);
            if (fd < 0 || dup2(fd, STDOUT_FILENO) < 0)
                _exit(127);
            close(fd);
        }

        if (stderr_output) {
            if (dup2(err_pipe[1], STDERR_FILENO) < 0)
                _exit(127);
        } else {
            int fd = open("/dev/null", O_WRONLY);
            if (fd < 0 || dup2(fd, STDERR_FILENO) < 0)
                _exit(127);
            close(fd);
        }

        if (out_pipe[0] >= 0) close(out_pipe[0]);
        if (out_pipe[1] >= 0) close(out_pipe[1]);
        if (err_pipe[0] >= 0) close(err_pipe[0]);
        if (err_pipe[1] >= 0) close(err_pipe[1]);

        execvp(argv[0], argv);
        _exit(127);
    }

    if (out_pipe[1] >= 0) close(out_pipe[1]);
    if (err_pipe[1] >= 0) close(err_pipe[1]);

    char *out = NULL;
    char *err = NULL;
    size_t out_len = 0;
    size_t err_len = 0;

    int out_fd = out_pipe[0];
    int err_fd = err_pipe[0];

    while (out_fd >= 0 || err_fd >= 0) {
        struct pollfd fds[2];
        nfds_t nfds = 0;

        if (out_fd >= 0)
            fds[nfds++] = (struct pollfd) {
                .fd = out_fd,
                .events = POLLIN
            };

        if (err_fd >= 0)
            fds[nfds++] = (struct pollfd) {
                .fd = err_fd,
                .events = POLLIN
            };

        int ret;

        do {
            ret = poll(fds, nfds, -1);
        } while (ret < 0 && errno == EINTR);

        if (ret < 0)
            goto read_error;

        for (nfds_t i = 0; i < nfds; i++) {
            if (!(fds[i].revents & (POLLIN | POLLHUP | POLLERR)))
                continue;

            int fd = fds[i].fd;
            int is_out = (fd == out_fd);
            char buffer[4096];

            ssize_t n = read(fd, buffer, sizeof(buffer));

            if (n > 0) {
                char **target = is_out ? &out : &err;
                size_t *len = is_out ? &out_len : &err_len;

                char *tmp = realloc(*target, *len + (size_t)n + 1);

                if (!tmp)
                    goto read_error;

                *target = tmp;
                memcpy(*target + *len, buffer, (size_t)n);
                *len += (size_t)n;
                (*target)[*len] = '\0';
            } else if (n == 0) {
                close(fd);

                if (is_out)
                    out_fd = -1;
                else
                    err_fd = -1;
            } else if (errno != EINTR) {
                goto read_error;
            }
        }
    }

    if (stdout_output)
        *stdout_output = out;
    else
        free(out);

    if (stderr_output)
        *stderr_output = err;
    else
        free(err);

    {
        int status;

        while (waitpid(pid, &status, 0) < 0) {
            if (errno == EINTR)
                continue;
            return 127;
        }

        if (WIFEXITED(status))
            return WEXITSTATUS(status);

        if (WIFSIGNALED(status))
            return 128 + WTERMSIG(status);
    }

    return 127;

read_error:
    if (out_fd >= 0) close(out_fd);
    if (err_fd >= 0) close(err_fd);

    free(out);
    free(err);

    while (waitpid(pid, NULL, 0) < 0 && errno == EINTR);

    return 127;

error:
    if (out_pipe[0] >= 0) close(out_pipe[0]);
    if (out_pipe[1] >= 0) close(out_pipe[1]);
    if (err_pipe[0] >= 0) close(err_pipe[0]);
    if (err_pipe[1] >= 0) close(err_pipe[1]);

    return 127;
}

/* ---------- Argument construction ---------- */

static int append_options(Pkgcompat *ctx, Argv *a)
{
    if (ctx->options.noninteractive &&
        push_template(a, ctx->backend->noninteractive) < 0)
        return -1;

    if (ctx->options.simulate &&
        push_template(a, ctx->backend->simulate) < 0)
        return -1;

    for (int i = 0; i < ctx->options.extra_args_count; i++)
        if (av_push(a, ctx->options.extra_args[i]) < 0)
            return -1;

    return 0;
}

static int execute_template(Pkgcompat *ctx,
                            const char *const tmpl[],
                            const char *const packages[],
                            int count,
                            char **stdout_output,
                            char **stderr_output)
{
    if (stdout_output)
        *stdout_output = NULL;

    if (stderr_output)
        *stderr_output = NULL;

    if (!ctx || !ctx->backend || !tmpl || !tmpl[0])
        return 1;

    if (count < 0 || (count > 0 && !packages))
        return 1;

    Argv a;
    av_init(&a);

    int failed =
        push_template(&a, tmpl) < 0 ||
        append_options(ctx, &a) < 0 ||
        push_packages(&a, packages, count) < 0;

    if (failed) {
        av_free(&a);
        return 127;
    }

    int rc = run(a.v, stdout_output, stderr_output);

    av_free(&a);
    return rc;
}

/* ---------- Version translation ---------- */

static char *translate_pin(Backend *backend, const char *spec)
{
    if (!spec)
        return NULL;

    const char *eq = strchr(spec, '=');

    if (!eq)
        return strdup(spec);

    size_t n = (size_t)(eq - spec);
    const char *version = eq + 1;
    char *out = NULL;

    switch (backend->pin) {
        case PIN_DASH:
            if (asprintf(&out, "%.*s-%s", (int)n, spec, version) < 0)
                return NULL;
            break;

        case PIN_EQ:
            if (asprintf(&out, "%.*s=%s", (int)n, spec, version) < 0)
                return NULL;
            break;

        case PIN_EMERGE:
            if (asprintf(&out, "=%.*s-%s", (int)n, spec, version) < 0)
                return NULL;
            break;

        default:
            out = strndup(spec, n);
            break;
    }

    return out;
}

static char *strip_version(const char *spec)
{
    const char *eq = strchr(spec, '=');

    return eq ? strndup(spec, (size_t)(eq - spec))
              : strdup(spec);
}

static char **transform_packages(Backend *backend,
                                 const char *const packages[],
                                 int count,
                                 int strip)
{
    if (count < 0 || (count > 0 && !packages))
        return NULL;

    char **result = calloc((size_t)count + 1, sizeof(char *));

    if (!result)
        return NULL;

    for (int i = 0; i < count; i++) {
        result[i] = strip
            ? strip_version(packages[i])
            : translate_pin(backend, packages[i]);

        if (!result[i]) {
            for (int j = 0; j < i; j++)
                free(result[j]);
            free(result);
            return NULL;
        }
    }

    return result;
}

static void free_packages(char **packages, int count)
{
    if (!packages)
        return;

    for (int i = 0; i < count; i++)
        free(packages[i]);

    free(packages);
}

/* ---------- System operations ---------- */

int pkgcompat_update(Pkgcompat *ctx,
                     char **stdout_output,
                     char **stderr_output)
{
    return ctx
        ? execute_template(ctx, ctx->backend->update, NULL, 0,
                           stdout_output, stderr_output)
        : 1;
}

int pkgcompat_upgrade(Pkgcompat *ctx,
                      char **stdout_output,
                      char **stderr_output)
{
    return ctx
        ? execute_template(ctx, ctx->backend->upgrade, NULL, 0,
                           stdout_output, stderr_output)
        : 1;
}

int pkgcompat_full_upgrade(Pkgcompat *ctx,
                           char **stdout_output,
                           char **stderr_output)
{
    return ctx
        ? execute_template(ctx, ctx->backend->full_upgrade, NULL, 0,
                           stdout_output, stderr_output)
        : 1;
}

int pkgcompat_autoremove(Pkgcompat *ctx,
                         char **stdout_output,
                         char **stderr_output)
{
    if (stdout_output) *stdout_output = NULL;
    if (stderr_output) *stderr_output = NULL;

    if (!ctx)
        return 1;

    Backend *b = ctx->backend;

    if (!strcmp(b->name, "apk")) {
        fprintf(stderr, "pkgcompat: apk has no autoremove equivalent.\n");
        return 0;
    }

    if (!strcmp(b->name, "pacman")) {
        fprintf(stderr,
                "pkgcompat: pacman autoremove requires special orphan-package handling.\n");
        return 1;
    }

    return execute_template(ctx, b->autoremove, NULL, 0,
                            stdout_output, stderr_output);
}

/* ---------- Package operations ---------- */

int pkgcompat_install(Pkgcompat *ctx,
                      const char *const packages[],
                      int count,
                      char **stdout_output,
                      char **stderr_output)
{
    if (stdout_output) *stdout_output = NULL;
    if (stderr_output) *stderr_output = NULL;

    if (!ctx || count <= 0)
        return 1;

    char **translated =
        transform_packages(ctx->backend, packages, count, 0);

    if (!translated)
        return 127;

    int rc = execute_template(ctx,
                              ctx->options.download_only
                                  ? ctx->backend->download
                                  : ctx->backend->install,
                              (const char *const *)translated,
                              count,
                              stdout_output,
                              stderr_output);

    free_packages(translated, count);
    return rc;
}

int pkgcompat_reinstall(Pkgcompat *ctx,
                        const char *const packages[],
                        int count,
                        char **stdout_output,
                        char **stderr_output)
{
    if (stdout_output) *stdout_output = NULL;
    if (stderr_output) *stderr_output = NULL;

    if (!ctx || count <= 0)
        return 1;

    char **translated =
        transform_packages(ctx->backend, packages, count, 0);

    if (!translated)
        return 127;

    const char *const *tmpl =
        ctx->backend->reinstall[0]
            ? ctx->backend->reinstall
            : ctx->backend->install;

    int rc = execute_template(ctx, tmpl,
                              (const char *const *)translated, count,
                              stdout_output, stderr_output);

    free_packages(translated, count);
    return rc;
}

int pkgcompat_upgrade_package(Pkgcompat *ctx,
                              const char *const packages[],
                              int count,
                              char **stdout_output,
                              char **stderr_output)
{
    if (stdout_output) *stdout_output = NULL;
    if (stderr_output) *stderr_output = NULL;

    if (!ctx || count <= 0)
        return 1;

    char **translated =
        transform_packages(ctx->backend, packages, count, 0);

    if (!translated)
        return 127;

    int rc = execute_template(ctx, ctx->backend->upgrade_pkg,
                              (const char *const *)translated, count,
                              stdout_output, stderr_output);

    free_packages(translated, count);
    return rc;
}

int pkgcompat_remove(Pkgcompat *ctx,
                     const char *const packages[],
                     int count,
                     char **stdout_output,
                     char **stderr_output)
{
    if (stdout_output) *stdout_output = NULL;
    if (stderr_output) *stderr_output = NULL;

    if (!ctx || count <= 0)
        return 1;

    char **translated =
        transform_packages(ctx->backend, packages, count, 1);

    if (!translated)
        return 127;

    int rc = execute_template(ctx, ctx->backend->remove,
                              (const char *const *)translated, count,
                              stdout_output, stderr_output);

    free_packages(translated, count);
    return rc;
}

int pkgcompat_purge(Pkgcompat *ctx,
                    const char *const packages[],
                    int count,
                    char **stdout_output,
                    char **stderr_output)
{
    if (stdout_output) *stdout_output = NULL;
    if (stderr_output) *stderr_output = NULL;

    if (!ctx || count <= 0)
        return 1;

    char **translated =
        transform_packages(ctx->backend, packages, count, 1);

    if (!translated)
        return 127;

    const char *const *tmpl =
        ctx->backend->purge[0]
            ? ctx->backend->purge
            : ctx->backend->remove;

    int rc = execute_template(ctx, tmpl,
                              (const char *const *)translated, count,
                              stdout_output, stderr_output);

    free_packages(translated, count);
    return rc;
}

/* ---------- Information operations ---------- */

int pkgcompat_search(Pkgcompat *ctx,
                     const char *const keywords[],
                     int count,
                     char **stdout_output,
                     char **stderr_output)
{
    return ctx && count > 0
        ? execute_template(ctx, ctx->backend->search, keywords, count,
                           stdout_output, stderr_output)
        : 1;
}

int pkgcompat_show(Pkgcompat *ctx,
                   const char *const packages[],
                   int count,
                   char **stdout_output,
                   char **stderr_output)
{
    return ctx && count > 0
        ? execute_template(ctx, ctx->backend->show, packages, count,
                           stdout_output, stderr_output)
        : 1;
}

int pkgcompat_download(Pkgcompat *ctx,
                       const char *const packages[],
                       int count,
                       char **stdout_output,
                       char **stderr_output)
{
    if (stdout_output) *stdout_output = NULL;
    if (stderr_output) *stderr_output = NULL;

    if (!ctx || count <= 0)
        return 1;

    char **translated =
        transform_packages(ctx->backend, packages, count, 0);

    if (!translated)
        return 127;

    int rc = execute_template(ctx, ctx->backend->download,
                              (const char *const *)translated, count,
                              stdout_output, stderr_output);

    free_packages(translated, count);
    return rc;
}

/* ---------- Listing operations ---------- */

static int list_directory(Pkgcompat *ctx,
                          const char *directory,
                          int category,
                          char **stdout_output)
{
    DIR *d = opendir(directory);

    if (!d)
        return 1;

    FILE *stream = NULL;

    if (stdout_output) {
        stream = open_memstream(stdout_output, &(size_t){0});

        if (!stream) {
            closedir(d);
            return 127;
        }
    }

    struct dirent *entry;

    while ((entry = readdir(d))) {
        if (entry->d_name[0] == '.')
            continue;

        if (category) {
            char path[4096];

            snprintf(path, sizeof(path), "%s/%s",
                     directory, entry->d_name);

            DIR *subdir = opendir(path);

            if (!subdir)
                continue;

            struct dirent *pkg;

            while ((pkg = readdir(subdir))) {
                if (pkg->d_name[0] != '.')
                    fprintf(stream, "%s/%s\n",
                            entry->d_name, pkg->d_name);
            }

            closedir(subdir);
        } else if (stream) {
            fprintf(stream, "%s\n", entry->d_name);
        }
    }

    closedir(d);

    if (stream && fclose(stream) != 0)
        return 127;

    (void)ctx;
    return 0;
}

int pkgcompat_list_all(Pkgcompat *ctx,
                       char **stdout_output,
                       char **stderr_output)
{
    return ctx
        ? execute_template(ctx, ctx->backend->list_all, NULL, 0,
                           stdout_output, stderr_output)
        : 1;
}

int pkgcompat_list_installed(Pkgcompat *ctx,
                             char **stdout_output,
                             char **stderr_output)
{
    if (stdout_output) *stdout_output = NULL;
    if (stderr_output) *stderr_output = NULL;

    if (!ctx)
        return 1;

    if (!strcmp(ctx->backend->name, "emerge"))
        return list_directory(ctx, "/var/db/pkg", 1, stdout_output);

    if (!strcmp(ctx->backend->name, "slackpkg"))
        return list_directory(ctx, "/var/log/packages", 0, stdout_output);

    return execute_template(ctx, ctx->backend->list_installed, NULL, 0,
                            stdout_output, stderr_output);
}

int pkgcompat_is_installed(Pkgcompat *ctx,
                           const char *package,
                           char **stdout_output,
                           char **stderr_output)
{
    if (stdout_output) *stdout_output = NULL;
    if (stderr_output) *stderr_output = NULL;

    if (!ctx || !package || !*package)
        return 1;

    if (!ctx->backend->is_installed[0])
        return 1;

    const char *packages[] = { package };

    return execute_template(ctx, ctx->backend->is_installed,
                            packages, 1,
                            stdout_output, stderr_output);
}

int pkgcompat_list_upgradable(Pkgcompat *ctx,
                              char **stdout_output,
                              char **stderr_output)
{
    return ctx
        ? execute_template(ctx, ctx->backend->list_upgradable, NULL, 0,
                           stdout_output, stderr_output)
        : 1;
}

/* ---------- Cache operations ---------- */

int pkgcompat_clean(Pkgcompat *ctx,
                    char **stdout_output,
                    char **stderr_output)
{
    return ctx
        ? execute_template(ctx, ctx->backend->clean, NULL, 0,
                           stdout_output, stderr_output)
        : 1;
}

int pkgcompat_autoclean(Pkgcompat *ctx,
                        char **stdout_output,
                        char **stderr_output)
{
    if (!ctx)
        return 1;

    const char *const *tmpl =
        ctx->backend->autoclean[0]
            ? ctx->backend->autoclean
            : ctx->backend->clean;

    return execute_template(ctx, tmpl, NULL, 0,
                            stdout_output, stderr_output);
}

/* ---------- Generic execution ---------- */

int pkgcompat_execute(Pkgcompat *ctx,
                      const char *const argv[],
                      char **stdout_output,
                      char **stderr_output)
{
    if (stdout_output) *stdout_output = NULL;
    if (stderr_output) *stderr_output = NULL;

    if (!ctx || !argv || !argv[0])
        return 1;

    Argv a;
    av_init(&a);

    for (size_t i = 0; argv[i]; i++) {
        if (av_push(&a, argv[i]) < 0) {
            av_free(&a);
            return 127;
        }
    }

    int rc = run(a.v, stdout_output, stderr_output);

    av_free(&a);
    return rc;
}
