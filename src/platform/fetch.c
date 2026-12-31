#include "fetch.h"

SDL_AtomicInt fetch_got, fetch_stop;

/* GitHub wants a name. It says nothing about the player. */
#define AGENT "VampireHuntersSojourn"

#if defined(SDL_PLATFORM_WINDOWS)

#include <windows.h>
#include <winhttp.h>

static bool copy(HINTERNET request, const char *path, int most) {
    static char part[65536]; /* there is only ever one of these at a time */
    DWORD status = 0, size = sizeof status;
    if (!WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &status, &size, NULL) || status != 200) return false;
    SDL_IOStream *file = SDL_IOFromFile(path, "wb");
    if (!file) return false;
    bool ok = false;
    for (int got = 0;;) {
        DWORD n = 0;
        if (SDL_GetAtomicInt(&fetch_stop) || !WinHttpReadData(request, part, sizeof part, &n)) break;
        if (!n) {
            ok = SDL_FlushIO(file);
            break;
        }
        if ((int)n > most - got || SDL_WriteIO(file, part, n) != n) break;
        SDL_SetAtomicInt(&fetch_got, got += (int)n);
    }
    return SDL_CloseIO(file) && ok;
}

bool fetch(const char *url, const char *path, int most) {
    wchar_t address[1024], host[256];
    SDL_SetAtomicInt(&fetch_got, 0);
    if (!MultiByteToWideChar(CP_UTF8, 0, url, -1, address, SDL_arraysize(address))) return false;
    URL_COMPONENTS parts = { .dwStructSize = sizeof parts, .lpszHostName = host, .dwHostNameLength = SDL_arraysize(host), .dwUrlPathLength = (DWORD)-1 };
    if (!WinHttpCrackUrl(address, 0, 0, &parts)) return false;
    const DWORD safe = parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0; /* and then it follows to no other kind */
    HINTERNET session = WinHttpOpen(L"" AGENT, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (session) WinHttpSetTimeouts(session, 10000, 10000, 15000, 15000);
    HINTERNET server = session ? WinHttpConnect(session, host, parts.nPort, 0) : NULL;
    HINTERNET request = server ? WinHttpOpenRequest(server, L"GET", parts.lpszUrlPath, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, safe) : NULL;
    const bool ok = request && WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0)
        && WinHttpReceiveResponse(request, NULL) && copy(request, path, most);
    if (request) WinHttpCloseHandle(request);
    if (server) WinHttpCloseHandle(server);
    if (session) WinHttpCloseHandle(session);
    return ok;
}

#elif defined(SDL_PLATFORM_ANDROID)

#include <jni.h>

/* GameActivity.fetch asks after each part whether to go on. */
JNIEXPORT jboolean JNICALL Java_io_github_illum1nerdi_vampirehunterssojourn_GameActivity_fetched(JNIEnv *env, jclass self, jint got) {
    (void)env, (void)self;
    SDL_SetAtomicInt(&fetch_got, got);
    return !SDL_GetAtomicInt(&fetch_stop);
}

bool fetch(const char *url, const char *path, int most) {
    SDL_SetAtomicInt(&fetch_got, 0);
    JNIEnv *env = SDL_GetAndroidJNIEnv();
    jobject activity = env ? SDL_GetAndroidActivity() : NULL;
    if (!activity || (*env)->PushLocalFrame(env, 8) < 0) return false;
    jclass self = (*env)->GetObjectClass(env, activity);
    jmethodID method = (*env)->GetStaticMethodID(env, self, "fetch", "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;I)Z");
    const bool ok = method && (*env)->CallStaticBooleanMethod(env, self, method, (*env)->NewStringUTF(env, url),
                                                              (*env)->NewStringUTF(env, path), (*env)->NewStringUTF(env, AGENT), (jint)most);
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    (*env)->PopLocalFrame(env, NULL);
    (*env)->DeleteLocalRef(env, activity);
    return ok;
}

#else

#ifdef UPDATE_SOURCE
#define KINDS "=http,https"
#else
#define KINDS "=https"
#endif

/* True if it could be started, whatever came of it. */
static bool run(const char *const *args, const char *path, int most, bool *ok) {
    /* Steam and others put their own libraries in the way of the system's programs. */
    SDL_Environment *env = SDL_CreateEnvironment(true);
    SDL_UnsetEnvironmentVariable(env, "LD_LIBRARY_PATH");
    SDL_UnsetEnvironmentVariable(env, "LD_PRELOAD");
    const SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)args);
    SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ENVIRONMENT_POINTER, env);
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDIN_NUMBER, SDL_PROCESS_STDIO_NULL);
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_NULL);
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDERR_NUMBER, SDL_PROCESS_STDIO_NULL);
    SDL_Process *process = SDL_CreateProcessWithProperties(props);
    SDL_DestroyProperties(props);
    SDL_DestroyEnvironment(env);
    if (!process) return false;
    int code = -1;
    bool stopped = false;
    while (!SDL_WaitProcess(process, false, &code)) {
        SDL_PathInfo file;
        const Uint64 size = SDL_GetPathInfo(path, &file) ? file.size : 0;
        SDL_SetAtomicInt(&fetch_got, (int)SDL_min(size, (Uint64)most));
        if (!stopped && (size > (Uint64)most || SDL_GetAtomicInt(&fetch_stop))) {
            SDL_KillProcess(process, true);
            stopped = true;
        }
        SDL_Delay(20);
    }
    SDL_DestroyProcess(process);
    SDL_PathInfo file;
    *ok = !stopped && code == 0 && SDL_GetPathInfo(path, &file) && file.size <= (Uint64)most;
    return true;
}

bool fetch(const char *url, const char *path, int most) {
    const char *const curl[] = { "curl", "-q", "-fsSL", "--proto", KINDS, "--connect-timeout", "10", "--speed-limit", "1", "--speed-time", "15",
                                 "--max-redirs", "5", "-A", AGENT, "-o", path, url, NULL };
    const char *const wget[] = { "wget", "-q", "-T", "15", "-t", "1", "-U", AGENT, "-O", path, url, NULL };
    bool ok = false;
    SDL_SetAtomicInt(&fetch_got, 0);
    SDL_RemovePath(path);
    if (!run(curl, path, most, &ok)) run(wget, path, most, &ok);
    return ok;
}

#endif
