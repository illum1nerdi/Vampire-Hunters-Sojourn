#include "update.h"

#include "fetch.h"
#include "folder.h"
#include "release.h"

#define REPOSITORY "illum1nerdi/Vampire-Hunters-Sojourn"

#ifdef UPDATE_SOURCE /* a stand-in, for tests */
#define SOURCE UPDATE_SOURCE
#define FILES "http"
#else
#define SOURCE "https://api.github.com/repos/" REPOSITORY "/releases/latest"
#define FILES "https://github.com/" REPOSITORY "/releases/download/"
#endif

enum { LONGEST_ANSWER = 4 * 1024 * 1024, TRY_TIME = 30000 };

static SDL_AtomicInt state;
static SDL_AtomicInt busy; /* a thread is at work: only one at a time */
static Release release;    /* set before UPDATE_FOUND is */
static const char *problem;

static void set_state(UpdateState s) { SDL_SetAtomicInt(&state, (int)s); }

static void fail(const char *why) {
    SDL_Log("The update failed: %s", why);
    problem = why;
    set_state(UPDATE_FAILED);
}

static bool there(const char *path) { return SDL_GetPathInfo(path, NULL); }

/* To be freed. */
static char *join(const char *a, const char *b) {
    char *path = NULL;
    return a && SDL_asprintf(&path, "%s%s", a, b) >= 0 ? path : NULL;
}

/* ---- what each system does in its own way ----
 *
 * program_file: the file to replace, to be freed, or NULL if this copy may not be replaced.
 * tidy:         removes what an update left. False if it should be tried again.
 * load_place:   where to put the download, to be freed. NULL if nothing can be written there.
 * prepare:      makes it ready beside the old version, and tries it. Returns what is wrong, or NULL.
 * install:      puts it in the old one's place, or leaves everything as it was. */

#ifndef SDL_PLATFORM_ANDROID

/* A new version answers this with 0, if it can run at all: see main. */
static bool runs(const char *program) {
    const char *const args[] = { program, "--is-version", release.version, NULL };
    SDL_Process *process = SDL_CreateProcess(args, false);
    if (!process) return false;
    int code = -1;
    const Uint64 start = SDL_GetTicks();
    bool ended;
    while (!(ended = SDL_WaitProcess(process, false, &code)) && SDL_GetTicks() - start < TRY_TIME && !SDL_GetAtomicInt(&fetch_stop)) SDL_Delay(20);
    if (!ended) SDL_KillProcess(process, true);
    SDL_DestroyProcess(process);
    return ended && code == 0;
}

#endif

#if defined(SDL_PLATFORM_WINDOWS)

#include <windows.h>

#include "zip.h"

/* Beside the program: what is new, and then what it replaced, since a running program can be
 * moved but not removed. The next start removes it all. */
#define WORK "VampireHuntersSojourn-update"
#define PROGRAM "VampireHuntersSojourn.exe" /* as the zip has it; the player may have renamed his */
enum { MOST_FILES = 64, LONGEST_NAME = 100 };

static char names[MOST_FILES][LONGEST_NAME + 1]; /* the program comes last */
static int name_count;

static char *program_file(void) {
    wchar_t wide[2048];
    const DWORD n = GetModuleFileNameW(NULL, wide, SDL_arraysize(wide));
    return n && n < SDL_arraysize(wide) ? SDL_iconv_string("UTF-8", "UTF-16LE", (const char *)wide, ((size_t)n + 1) * sizeof *wide) : NULL;
}

/* The start of the paths of what lies beside it; to be freed. */
static char *beside(const char *more) {
    char *path = program_file(), *slash = path ? SDL_strrchr(path, '\\') : NULL;
    if (slash) slash[1] = 0;
    char *out = slash ? join(path, more) : NULL;
    SDL_free(path);
    return out;
}

static bool may_replace(void) {
    char *mark = beside("CMakeCache.txt"); /* a build folder */
    const bool ok = mark && !there(mark);
    SDL_free(mark);
    return ok;
}

static bool tidy(void) {
    char *work = beside(WORK);
    if (!work || !there(work)) {
        SDL_free(work);
        return true;
    }
    for (int pass = 0; pass < 2; pass++) { /* the files, then their folders */
        int count = 0;
        char **found = SDL_GlobDirectory(work, NULL, 0, &count);
        for (int i = 0; found && i < count; i++) {
            char *path = NULL;
            if (SDL_asprintf(&path, "%s/%s", work, found[i]) >= 0) SDL_RemovePath(path);
            SDL_free(path);
        }
        SDL_free(found);
    }
    SDL_RemovePath(work);
    const bool gone = !there(work);
    SDL_free(work);
    return gone;
}

static char *load_place(void) {
    tidy();
    char *fresh = beside(WORK "\\new"), *old = beside(WORK "\\old");
    const bool ok = fresh && old && SDL_CreateDirectory(fresh) && SDL_CreateDirectory(old);
    SDL_free(fresh);
    SDL_free(old);
    return ok ? beside(WORK "\\download") : NULL;
}

/* Only plain names: nothing in the zip may land in another folder. */
static bool take_name(const ZipFile *file) {
    if (name_count == MOST_FILES || !file->name_length || file->name_length > LONGEST_NAME) return false;
    char *name = names[name_count];
    SDL_memcpy(name, file->name, file->name_length);
    name[file->name_length] = 0;
    if (SDL_strlen(name) != file->name_length || name[0] == '.' || SDL_strpbrk(name, "/\\:*?\"<>|") || SDL_strcasecmp(name, WORK) == 0) return false;
    for (int i = 0; i < name_count; i++)
        if (SDL_strcasecmp(name, names[i]) == 0) return false;
    name_count++;
    return true;
}

static bool write_file(const char *path, const void *data, size_t size) {
    SDL_IOStream *file = SDL_IOFromFile(path, "wb");
    const bool ok = file && SDL_WriteIO(file, data, size) == size && SDL_FlushIO(file);
    return file && SDL_CloseIO(file) && ok;
}

static const char *unpack(const void *data, size_t size) {
    Zip zip;
    ZipFile file;
    name_count = 0;
    int program = -1;
    if (!zip_open(&zip, data, size)) return "The download is damaged.";
    while (zip_next(&zip, &file)) {
        if (!take_name(&file) || file.size > LONGEST_ANSWER * 50u) return "The download holds unknown files.";
        char *name = names[name_count - 1], *start = beside(WORK "\\new\\"), *path = join(start, name);
        uint8_t *out = SDL_malloc(file.size + 1);
        const bool whole = out && zip_unpack(&zip, &file, out) == ZIP_OK, written = whole && path && write_file(path, out, file.size);
        SDL_free(out);
        SDL_free(path);
        SDL_free(start);
        if (!whole) return "The download is damaged.";
        if (!written) return "Can't write the files. Is the drive full?";
        if (SDL_strcasecmp(name, PROGRAM) == 0) program = name_count - 1;
    }
    if (zip.left || program < 0) return "The download is damaged.";
    char last[LONGEST_NAME + 1];
    SDL_memcpy(last, names[program], sizeof last);
    SDL_memmove(names[program], names[program + 1], sizeof names[0] * (size_t)(name_count - 1 - program));
    SDL_memcpy(names[name_count - 1], last, sizeof last);
    return NULL;
}

static const char *prepare(const char *download) {
    size_t size = 0;
    void *data = SDL_LoadFile(download, &size);
    const char *wrong = data ? unpack(data, size) : "The download can't be read.";
    SDL_free(data);
    SDL_RemovePath(download);
    if (wrong) return wrong;
    char *fresh = beside(WORK "\\new\\" PROGRAM);
    /* If it can't even start, Windows would tell the player in a window of its own. */
    const UINT mode = SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    const bool ok = fresh && runs(fresh);
    SetErrorMode(mode);
    SDL_free(fresh);
    return ok ? NULL : "The new version doesn't run here.";
}

/* Moves one file of the new version in, or back out. Each step is a rename on one drive. */
static bool swap_file(int i, bool in) {
    char *fresh_start = beside(WORK "\\new\\"), *old_start = beside(WORK "\\old\\");
    char *fresh = join(fresh_start, names[i]), *old = join(old_start, names[i]);
    char *target = i == name_count - 1 ? program_file() : beside(names[i]);
    bool ok = fresh && old && target;
    if (ok && in) {
        const bool had = there(target);
        ok = !had || SDL_RenamePath(target, old);
        if (ok && !SDL_RenamePath(fresh, target)) {
            if (had) SDL_RenamePath(old, target);
            ok = false;
        }
    } else if (ok) {
        SDL_RenamePath(target, fresh);
        if (there(old)) ok = SDL_RenamePath(old, target);
    }
    SDL_free(fresh_start);
    SDL_free(old_start);
    SDL_free(fresh);
    SDL_free(old);
    SDL_free(target);
    return ok;
}

static void swap_back(int count) {
    while (count--) swap_file(count, false);
}

static void install(void) {
    for (int i = 0; i < name_count; i++) {
        if (swap_file(i, true)) continue;
        swap_back(i);
        tidy();
        fail("The files are in use. Is it open twice?");
        return;
    }
    set_state(UPDATE_INSTALLED);
}

void update_restart(int argc, char **argv) {
    if (update_now() != UPDATE_INSTALLED) return;
    char *program = program_file();
    const char **args = SDL_calloc((size_t)argc + 2, sizeof *args);
    SDL_Process *process = NULL;
    if (program && args) {
        args[0] = program;
        for (int i = 1; i < argc; i++) args[i] = argv[i];
        const SDL_PropertiesID props = SDL_CreateProperties();
        SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)args);
        SDL_SetBooleanProperty(props, SDL_PROP_PROCESS_CREATE_BACKGROUND_BOOLEAN, true);
        process = SDL_CreateProcessWithProperties(props);
        SDL_DestroyProperties(props);
    }
    if (!process) {
        swap_back(name_count);
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Vampire Hunter's Sojourn", "The new version could not be started, so the one from before is back. Please start the game again.", NULL);
    }
    SDL_DestroyProcess(process); /* only forgets it */
    SDL_free(args);
    SDL_free(program);
}

#elif defined(SDL_PLATFORM_ANDROID)

#include <jni.h>

/* Calls a method of GameActivity that takes a text and says yes or no. */
static bool ask_activity(const char *name, const char *text) {
    JNIEnv *env = SDL_GetAndroidJNIEnv();
    jobject activity = env ? SDL_GetAndroidActivity() : NULL;
    if (!activity || (*env)->PushLocalFrame(env, 8) < 0) return false;
    jmethodID method = (*env)->GetMethodID(env, (*env)->GetObjectClass(env, activity), name, "(Ljava/lang/String;)Z");
    const bool yes = method && (*env)->CallBooleanMethod(env, activity, method, (*env)->NewStringUTF(env, text));
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    (*env)->PopLocalFrame(env, NULL);
    (*env)->DeleteLocalRef(env, activity);
    return yes;
}

/* Android's answer, if it is no. After a yes this program is gone. */
JNIEXPORT void JNICALL Java_io_github_illum1nerdi_vampirehunterssojourn_GameActivity_notInstalled(JNIEnv *env, jclass self, jboolean his_choice) {
    (void)env, (void)self;
    if (update_now() != UPDATE_CONFIRM) return;
    if (his_choice) set_state(UPDATE_NOTHING);
    else fail("Android did not install it.");
}

static char *load_place(void) { return join(SDL_GetAndroidCachePath(), "/update.apk"); }

static bool may_replace(void) { return ask_activity("mayUpdate", ""); }

static bool tidy(void) {
    char *path = load_place();
    if (path) SDL_RemovePath(path);
    SDL_free(path);
    return true;
}

/* Android checks that it is signed with the same key as this one, and that it is newer. */
static const char *prepare(const char *download) {
    (void)download;
    return NULL;
}

static void install(void) {
    char *path = load_place();
    set_state(UPDATE_CONFIRM); /* before the answer can come */
    if (!path || !ask_activity("install", path)) fail("Android did not take it.");
    SDL_free(path);
}

void update_restart(int argc, char **argv) { (void)argc, (void)argv; }

#else

#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

/* The AppImage this runs from. The variable alone could be another AppImage's that started this. */
static char *program_file(void) {
    const char *image = SDL_getenv("APPIMAGE"), *mounted = SDL_getenv("APPDIR"), *base = SDL_GetBasePath();
    const size_t n = mounted ? SDL_strlen(mounted) : 0;
    if (!image || image[0] != '/' || !n || !base || SDL_strncmp(base, mounted, n) != 0 || base[n] != '/') return NULL;
    char *real = realpath(image, NULL), *path = real ? SDL_strdup(real) : NULL; /* behind any link to it */
    free(real);
    return path;
}

static bool may_replace(void) {
    char *program = program_file();
    SDL_free(program);
    return program != NULL;
}

static char *load_place(void) {
    char *program = program_file(), *path = join(program, ".new");
    SDL_free(program);
    if (!path) return NULL;
    const int file = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (file >= 0) close(file);
    else SDL_free(path);
    return file >= 0 ? path : NULL;
}

static bool tidy(void) {
    char *program = program_file(), *path = join(program, ".new");
    if (path && there(path)) SDL_RemovePath(path);
    SDL_free(program);
    SDL_free(path);
    return true;
}

static const char *prepare(const char *download) {
    char *program = program_file();
    struct stat old;
    const bool allowed = program && stat(program, &old) == 0 && chmod(download, (old.st_mode & 0777) | S_IRUSR | S_IWUSR | S_IXUSR) == 0;
    SDL_free(program);
    const int file = open(download, O_RDONLY);
    const bool kept = file >= 0 && fsync(file) == 0;
    if (file >= 0) close(file);
    if (!allowed || !kept) return "The new file can't be written.";
    /* SDL's threads block the signals, and a program started from one would too. An AppImage
     * ends the part of it that holds its files with one. */
    sigset_t none;
    sigemptyset(&none);
    pthread_sigmask(SIG_SETMASK, &none, NULL);
    return runs(download) ? NULL : "The new version doesn't run here.";
}

static void install(void) {
    char *program = program_file(), *fresh = join(program, ".new");
    const bool ok = fresh && rename(fresh, program) == 0; /* at once, or not at all */
    SDL_free(fresh);
    SDL_free(program);
    if (ok) set_state(UPDATE_INSTALLED);
    else fail("The old file can't be replaced.");
}

void update_restart(int argc, char **argv) {
    if (update_now() != UPDATE_INSTALLED) return;
    char **args = calloc((size_t)argc + 1, sizeof *args);
    char *program = program_file();
    if (!args || !program) return;
    for (int i = 1; i < argc; i++) args[i] = argv[i];
    args[0] = program;
    execv(program, args);
    SDL_Log("The new version is installed but could not be started.");
}

#endif

/* ---- the same everywhere ---- */

bool update_possible(void) {
    static int known = -1;
    if (known < 0) known = !SDL_getenv("RECOMPLAUNCHER") && may_replace();
    return known;
}

static bool start_thread(SDL_ThreadFunction function, const char *name, void *data) {
    SDL_Thread *thread = SDL_CreateThread(function, name, data);
    SDL_DetachThread(thread);
    return thread != NULL;
}

static void begin_work(void) {
    while (!SDL_CompareAndSwapAtomicInt(&busy, 0, 1)) SDL_Delay(10);
}

static void look(void) {
    char *folder = data_folder(), *path = join(folder, "update.json");
    char *answer = path && fetch(SOURCE, path, LONGEST_ANSWER) ? SDL_LoadFile(path, NULL) : NULL;
    if (path && there(path)) SDL_RemovePath(path);
    SDL_free(path);
    SDL_free(folder);
#if defined(SDL_PLATFORM_WINDOWS)
    static const char name_end[] = "-Windows-x64.zip";
#elif defined(SDL_PLATFORM_ANDROID)
    static const char name_end[] = "-Android.apk";
#else
    static const char name_end[] = "-Linux-x64.AppImage";
#endif
    Release found;
    int order = 0;
    const bool known = answer && release_read(answer, name_end, FILES, &found) && version_compare(found.version, GAME_VERSION, &order);
    SDL_free(answer);
    if (known) release = found;
    set_state(!known ? UPDATE_OFFLINE : order > 0 ? UPDATE_FOUND : UPDATE_NEWEST);
}

static int SDLCALL look_thread(void *tidies) {
    begin_work();
    look();
    /* The old one may still be ending. Nothing new is loaded before this is done. */
    for (int i = 0; tidies && i < 50 && !tidy() && !SDL_GetAtomicInt(&fetch_stop); i++) SDL_Delay(100);
    SDL_SetAtomicInt(&busy, 0);
    return 0;
}

static void look_for(bool tidies) {
    SDL_SetAtomicInt(&fetch_stop, 0);
    set_state(UPDATE_LOOKS);
    if (!start_thread(look_thread, "update", tidies ? &release : NULL)) set_state(UPDATE_OFFLINE);
}

void update_look(void) {
    if (update_now() != UPDATE_LOOKS && update_now() != UPDATE_LOADING) look_for(false);
}

void update_begin(void) {
    if (update_possible()) look_for(true);
}

/* Says what is wrong, or NULL. */
static const char *check_file(const char *path) {
    static const char damaged[] = "The download is damaged.";
    static uint8_t part[65536];
    uint8_t sum[SHA256_SIZE];
    SDL_IOStream *file = SDL_IOFromFile(path, "rb");
    if (!file) return "The download can't be read.";
    Sha256 s;
    sha256_begin(&s);
    for (size_t n; (n = SDL_ReadIO(file, part, sizeof part)) > 0;) sha256_add(&s, part, n);
    SDL_CloseIO(file);
    const bool whole = s.size == release.size;
    sha256_end(&s, sum);
    return whole && SDL_memcmp(sum, release.sha256, sizeof sum) == 0 ? NULL : damaged;
}

static int SDLCALL load_thread(void *unused) {
    (void)unused;
    begin_work();
    char *path = load_place();
    const char *wrong = path ? NULL : "The game can't write in its own folder.";
    if (!wrong && !fetch(release.url, path, (int)release.size)) wrong = "The download broke off. Try again later.";
    if (!wrong) wrong = check_file(path);
    if (!wrong) wrong = prepare(path);
    SDL_free(path);
    const bool stopped = SDL_GetAtomicInt(&fetch_stop);
    if (wrong || stopped) tidy();
    if (stopped) set_state(UPDATE_NOTHING);
    else if (wrong) fail(wrong);
    else set_state(UPDATE_READY);
    SDL_SetAtomicInt(&busy, 0);
    return 0;
}

UpdateState update_now(void) { return (UpdateState)SDL_GetAtomicInt(&state); }
const char *update_version(void) { return release.version; }
const char *update_problem(void) { return problem; }

int update_percent(void) { return release.size ? (int)((Uint64)SDL_GetAtomicInt(&fetch_got) * 100 / release.size) : 0; }

void update_load(void) {
    if (update_now() != UPDATE_FOUND) return;
    SDL_SetAtomicInt(&fetch_got, 0);
    SDL_SetAtomicInt(&fetch_stop, 0);
    set_state(UPDATE_LOADING);
    if (!start_thread(load_thread, "update", NULL)) fail("The download can't be started.");
}

void update_cancel(void) {
    if (update_now() == UPDATE_LOADING) SDL_SetAtomicInt(&fetch_stop, 1); /* its thread does the rest */
    else if (update_now() != UPDATE_LOOKS) set_state(UPDATE_NOTHING);
}

void update_install(void) {
    if (update_now() == UPDATE_READY) install();
}

void update_end(void) {
    SDL_SetAtomicInt(&fetch_stop, 1);
    for (int i = 0; i < 50 && SDL_GetAtomicInt(&busy); i++) SDL_Delay(20);
}
