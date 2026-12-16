/* What Android needs apart from the other systems. The files the program
 * keeps next to itself elsewhere (tcc/, maps/) come inside the APK as
 * assets, which TinyCC and the recompiler cannot open with fopen, so they
 * are copied into the app's internal storage, and that folder stands in
 * for the program's own (platform_base_dir). tools/android.sh lists them
 * in the asset files.txt, whose first line changes with every build: a
 * new APK copies them again.
 *
 * The assets are read through Android's AssetManager: SDL_LoadFile with a
 * relative path looks into the internal storage first, so after the first
 * copy it read the old copy back instead of the new APK's file. */
#ifdef __ANDROID__
#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <android/asset_manager.h>
#include <android/asset_manager_jni.h>
#include <jni.h>
#include <SDL3/SDL.h>

#include "launcher.h"
#include "rt.h"

static AAssetManager *asset_manager(void)
{
    static AAssetManager *mgr;
    if (mgr)
        return mgr;
    JNIEnv *env = SDL_GetAndroidJNIEnv();
    jobject activity = (jobject)SDL_GetAndroidActivity();
    if (!env || !activity)
        return NULL;
    jclass cls = (*env)->GetObjectClass(env, activity);
    jmethodID get = (*env)->GetMethodID(env, cls, "getAssets", "()Landroid/content/res/AssetManager;");
    jobject am = (*env)->CallObjectMethod(env, activity, get);
    /* the manager lives as long as the Java object, so keep that */
    mgr = AAssetManager_fromJava(env, (*env)->NewGlobalRef(env, am));
    (*env)->DeleteLocalRef(env, am);
    (*env)->DeleteLocalRef(env, cls);
    (*env)->DeleteLocalRef(env, activity);
    return mgr;
}

/* a file of the APK's assets/, NUL-terminated; free() it */
static char *load_asset(const char *name, size_t *size)
{
    AAssetManager *mgr = asset_manager();
    AAsset *a = mgr ? AAssetManager_open(mgr, name, AASSET_MODE_BUFFER) : NULL;
    if (!a)
        return NULL;
    size_t n = (size_t)AAsset_getLength64(a);
    char *data = malloc(n + 1);
    if (data && AAsset_read(a, data, n) == (int)n) {
        data[n] = 0;
        *size = n;
    } else {
        free(data);
        data = NULL;
    }
    AAsset_close(a);
    return data;
}

static void copy_assets(const char *base)
{
    size_t size, old_size;
    char *list = load_asset("files.txt", &size);
    if (!list) {
        WARN("the APK has no files.txt");
        return;
    }
    char path[1200];
    snprintf(path, sizeof path, "%sfiles.txt", base);
    char *old = SDL_LoadFile(path, &old_size);
    bool same = old && old_size == size && !memcmp(old, list, size);
    SDL_free(old);
    if (same) {
        free(list);
        return;
    }
    int files = 0;
    char *save;
    strtok_r(list, "\n", &save);    /* the build's stamp */
    for (char *name = strtok_r(NULL, "\n", &save); name; name = strtok_r(NULL, "\n", &save)) {
        size_t n;
        char *data = load_asset(name, &n);
        if (!data) {
            WARN("cannot read %s from the APK", name);
            continue;
        }
        snprintf(path, sizeof path, "%s%s", base, name);
        char *slash = strrchr(path, '/');
        *slash = 0;
        SDL_CreateDirectory(path);
        *slash = '/';
        if (SDL_SaveFile(path, data, n))
            files++;
        else
            WARN("cannot write %s: %s", path, SDL_GetError());
        free(data);
    }
    free(list);
    /* the stamp last, so an interrupted copy runs again */
    list = load_asset("files.txt", &size);
    snprintf(path, sizeof path, "%sfiles.txt", base);
    if (list)
        SDL_SaveFile(path, list, size);
    free(list);
    INFO("copied %d files from the APK into %s", files, base);
}

/* SDL lets a resizable window turn with the phone, and a window that is
 * not fullscreen leaves the status and navigation bars over the picture */
void android_window_flags(uint64_t *flags)
{
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
    /* back is Escape in the game and the launcher, not the end of the app */
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    *flags |= SDL_WINDOW_FULLSCREEN;
}

const char *android_lib_dir(void)
{
    static char dir[1024];
    if (dir[0])
        return dir;
    JNIEnv *env = SDL_GetAndroidJNIEnv();
    jobject activity = (jobject)SDL_GetAndroidActivity();
    if (env && activity) {
        jclass cls = (*env)->GetObjectClass(env, activity);
        jmethodID get_info = (*env)->GetMethodID(env, cls, "getApplicationInfo",
                                                 "()Landroid/content/pm/ApplicationInfo;");
        jobject info = (*env)->CallObjectMethod(env, activity, get_info);
        jclass icls = (*env)->GetObjectClass(env, info);
        jfieldID fid = (*env)->GetFieldID(env, icls, "nativeLibraryDir", "Ljava/lang/String;");
        jstring jdir = (jstring)(*env)->GetObjectField(env, info, fid);
        const char *s = jdir ? (*env)->GetStringUTFChars(env, jdir, NULL) : NULL;
        if (s && s[0]) {
            snprintf(dir, sizeof dir, "%s/", s);
            (*env)->ReleaseStringUTFChars(env, jdir, s);
        }
        if (jdir)
            (*env)->DeleteLocalRef(env, jdir);
        (*env)->DeleteLocalRef(env, icls);
        (*env)->DeleteLocalRef(env, info);
        (*env)->DeleteLocalRef(env, cls);
        (*env)->DeleteLocalRef(env, activity);
    }
    if (!dir[0]) {
        Dl_info info;
        if (dladdr((const void *)android_lib_dir, &info) && info.dli_fname) {
            const char *slash = strrchr(info.dli_fname, '/');
            if (slash && (size_t)(slash - info.dli_fname + 1) < sizeof dir)
                snprintf(dir, sizeof dir, "%.*s/", (int)(slash - info.dli_fname), info.dli_fname);
        }
    }
    return dir;
}

const char *android_base_dir(void)
{
    static char base[1024];
    if (base[0])
        return base;
    const char *internal = SDL_GetAndroidInternalStoragePath();
    if (!internal)
        fatal("Android gave no internal storage: %s", SDL_GetError());
    snprintf(base, sizeof base, "%s/", internal);
    copy_assets(base);
    android_lib_dir();
    return base;
}

/* The game folder through ResettleredActivity.pickGameFolder; the answer
 * comes as for SDL's dialogs, on another thread. */
static android_pick_cb pick_answer;
static void *pick_data;

void android_pick_folder(android_pick_cb answer, void *data)
{
    pick_answer = answer;
    pick_data = data;
    JNIEnv *env = SDL_GetAndroidJNIEnv();
    jobject activity = (jobject)SDL_GetAndroidActivity();
    /* FindClass would search the system's classes from this thread, the
     * activity's own class is at hand */
    jclass cls = (*env)->GetObjectClass(env, activity);
    jmethodID pick = (*env)->GetStaticMethodID(env, cls, "pickGameFolder", "()V");
    (*env)->CallStaticVoidMethod(env, cls, pick);
    (*env)->DeleteLocalRef(env, cls);
    (*env)->DeleteLocalRef(env, activity);
}

const char *android_fetch(const char *url, const char *path, const char *accept)
{
    static char err[600];
    JNIEnv *env = SDL_GetAndroidJNIEnv();
    jobject activity = (jobject)SDL_GetAndroidActivity();
    if (!env || !activity)
        return "no Java";
    jclass cls = (*env)->GetObjectClass(env, activity);
    jmethodID fetch = (*env)->GetStaticMethodID(
        env, cls, "fetch", "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)Ljava/lang/String;");
    jstring u = (*env)->NewStringUTF(env, url), p = (*env)->NewStringUTF(env, path),
            a = (*env)->NewStringUTF(env, accept);
    jstring r = (jstring)(*env)->CallStaticObjectMethod(env, cls, fetch, u, p, a);
    const char *result = NULL;
    if (r) {
        const char *s = (*env)->GetStringUTFChars(env, r, NULL);
        snprintf(err, sizeof err, "%s", s ? s : "?");
        if (s)
            (*env)->ReleaseStringUTFChars(env, r, s);
        (*env)->DeleteLocalRef(env, r);
        result = err;
    }
    (*env)->DeleteLocalRef(env, u);
    (*env)->DeleteLocalRef(env, p);
    (*env)->DeleteLocalRef(env, a);
    (*env)->DeleteLocalRef(env, cls);
    (*env)->DeleteLocalRef(env, activity);
    return result;
}

JNIEXPORT void JNICALL Java_io_github_fthomys_resettlered_ResettleredActivity_folderChosen(
    JNIEnv *env, jclass cls, jstring path)
{
    (void)cls;
    const char *p = path ? (*env)->GetStringUTFChars(env, path, NULL) : NULL;
    const char *files[2] = {p, NULL};
    if (pick_answer)
        pick_answer(pick_data, files, -1);       /* files[0] NULL: cancelled */
    if (p)
        (*env)->ReleaseStringUTFChars(env, path, p);
}

/* ---- the data folder (docs/android.md, Data folder) ----
 * Saves, settings and the log go into a folder in shared storage that the
 * player chooses, named in data-folder.txt in the app's storage. The copy
 * of the game, its translation and what the APK brought stay in the app's
 * storage: shared storage cannot run code, and any app with access to all
 * files could change it there. */

/* a static method of ResettleredActivity; *cls is the caller's to delete */
static jmethodID activity_method(JNIEnv *env, jclass *cls, const char *name, const char *sig)
{
    jobject activity = (jobject)SDL_GetAndroidActivity();
    *cls = (*env)->GetObjectClass(env, activity);
    (*env)->DeleteLocalRef(env, activity);
    return (*env)->GetStaticMethodID(env, *cls, name, sig);
}

static void call_static(const char *name)
{
    JNIEnv *env = SDL_GetAndroidJNIEnv();
    jclass cls;
    jmethodID m = activity_method(env, &cls, name, "()V");
    (*env)->CallStaticVoidMethod(env, cls, m);
    (*env)->DeleteLocalRef(env, cls);
}

bool android_data_access(void)
{
    JNIEnv *env = SDL_GetAndroidJNIEnv();
    jclass cls;
    jmethodID m = activity_method(env, &cls, "hasAccess", "()Z");
    bool granted = (*env)->CallStaticBooleanMethod(env, cls, m);
    (*env)->DeleteLocalRef(env, cls);
    return granted;
}

bool android_upright(void)
{
    /* asked every frame of the game: a call into Java now and then does */
    static bool upright;
    static uint64_t asked;
    uint64_t now = SDL_GetTicks();
    if (!asked || now - asked >= 200) {
        asked = now;
        JNIEnv *env = SDL_GetAndroidJNIEnv();
        jclass cls;
        jmethodID m = activity_method(env, &cls, "isUpright", "()Z");
        upright = (*env)->CallStaticBooleanMethod(env, cls, m);
        (*env)->DeleteLocalRef(env, cls);
    }
    return upright;
}

void android_ask_access(void)
{
    call_static("askAccess");
}

void android_pick_data(void)
{
    call_static("pickDataFolder");
}

void android_default_data_folder(char *out, size_t n)
{
    JNIEnv *env = SDL_GetAndroidJNIEnv();
    jclass cls;
    jmethodID m = activity_method(env, &cls, "defaultDataFolder", "()Ljava/lang/String;");
    jstring dir = (jstring)(*env)->CallStaticObjectMethod(env, cls, m);
    const char *s = dir ? (*env)->GetStringUTFChars(env, dir, NULL) : NULL;
    snprintf(out, n, "%s", s ? s : "");
    if (s)
        (*env)->ReleaseStringUTFChars(env, dir, s);
    if (dir)
        (*env)->DeleteLocalRef(env, dir);
    (*env)->DeleteLocalRef(env, cls);
}

JNIEXPORT void JNICALL Java_io_github_fthomys_resettlered_ResettleredActivity_dataPicked(
    JNIEnv *env, jclass cls, jstring path, jstring error)
{
    (void)cls;
    const char *p = path ? (*env)->GetStringUTFChars(env, path, NULL) : NULL;
    const char *e = error ? (*env)->GetStringUTFChars(env, error, NULL) : NULL;
    android_data_picked(p, e);
    if (p)
        (*env)->ReleaseStringUTFChars(env, path, p);
    if (e)
        (*env)->ReleaseStringUTFChars(env, error, e);
}

JNIEXPORT void JNICALL Java_io_github_fthomys_resettlered_ResettleredActivity_accessDone(
    JNIEnv *env, jclass cls, jboolean granted)
{
    (void)env;
    (void)cls;
    android_access_done(granted);
}

static void pointer_file(char *out, size_t n)
{
    snprintf(out, n, "%sdata-folder.txt", android_base_dir());
}

bool android_data_folder(char *dir, size_t n)
{
    char file[1100];
    pointer_file(file, sizeof file);
    dir[0] = 0;
    FILE *f = fopen(file, "r");
    if (!f)
        return false;
    if (!fgets(dir, (int)n, f))
        dir[0] = 0;
    fclose(f);
    dir[strcspn(dir, "\r\n")] = 0;
    /* kept in the app's storage, which needs no access */
    if (!strcmp(dir, SDL_GetAndroidInternalStoragePath()))
        return true;
    return dir[0] && android_data_access() && SDL_CreateDirectory(dir) && !access(dir, W_OK);
}

bool android_keep_data_folder(const char *dir)
{
    char file[1100], tmp[1200];
    pointer_file(file, sizeof file);
    snprintf(tmp, sizeof tmp, "%s.new", file);
    FILE *f = fopen(tmp, "w");
    bool ok = f && fprintf(f, "%s\n", dir) > 0;
    if (f && fclose(f))
        ok = false;
    return ok && !rename(tmp, file);
}

/* What stays in the app's storage when the data moves: the copy of the
 * game and its translation, what the APK brought, downloads on their way,
 * the pointer itself, and the log, which main.c moves while it writes it */
static const char *const app_only[] = {
    "game", "game.new", "game.old", "gen", "tcc", "maps", "files.txt", "import", "update",
    "data-folder.txt", "data-folder.txt.new", "resettlered.log", "resettlered-previous.log",
};

static bool app_only_name(const char *name)
{
    for (size_t i = 0; i < sizeof app_only / sizeof *app_only; i++)
        if (!strcmp(name, app_only[i]))
            return true;
    return false;
}

static bool dot_name(const char *name)
{
    return !strcmp(name, ".") || !strcmp(name, "..");
}

static int count_files(const char *path)
{
    struct stat st;
    if (lstat(path, &st))
        return 0;
    if (!S_ISDIR(st.st_mode))
        return 1;
    int n = 0;
    DIR *d = opendir(path);
    if (!d)
        return 0;
    for (struct dirent *e; (e = readdir(d));) {
        if (dot_name(e->d_name))
            continue;
        char sub[2048];
        snprintf(sub, sizeof sub, "%s/%s", path, e->d_name);
        n += count_files(sub);
    }
    closedir(d);
    return n;
}

/* Across file systems a rename fails and the file is copied. It keeps its
 * time, which the game's load list shows. */
static bool copy_file(const char *from, const char *to, const struct stat *st)
{
    char tmp[2100];
    snprintf(tmp, sizeof tmp, "%s.new", to);
    if (!SDL_CopyFile(from, tmp)) {
        remove(tmp);
        return false;
    }
    struct timespec times[2] = {st->st_atim, st->st_mtim};
    utimensat(AT_FDCWD, tmp, times, 0);
    if (rename(tmp, to)) {
        remove(tmp);
        return false;
    }
    return true;
}

/* A file the new folder holds already stays, and so does its namesake in
 * the old one: nothing the player saved is written over. */
static bool move_entry(const char *from, const char *to, Progress *progress, char *err, size_t errsz)
{
    struct stat st, there;
    if (lstat(from, &st)) {
        snprintf(err, errsz, "%s: %s", from, strerror(errno));
        return false;
    }
    bool exists = !lstat(to, &there);
    if (!S_ISDIR(st.st_mode)) {
        if (exists)
            INFO("data folder: %s is there already, %s stays", to, from);
        else if (rename(from, to) && !(copy_file(from, to, &st) && !unlink(from))) {
            snprintf(err, errsz, "%s: %s", to, strerror(errno));
            return false;
        }
        SDL_AddAtomicInt(&progress->done, 1);
        return true;
    }
    if (!exists && !rename(from, to)) {
        SDL_AddAtomicInt(&progress->done, count_files(to));
        return true;
    }
    if (exists && !S_ISDIR(there.st_mode)) {
        INFO("data folder: %s is a file, %s stays", to, from);
        SDL_AddAtomicInt(&progress->done, count_files(from));
        return true;
    }
    if (!exists && mkdir(to, 0777) && errno != EEXIST) {
        snprintf(err, errsz, "%s: %s", to, strerror(errno));
        return false;
    }
    DIR *d = opendir(from);
    if (!d) {
        snprintf(err, errsz, "%s: %s", from, strerror(errno));
        return false;
    }
    bool ok = true;
    for (struct dirent *e; ok && (e = readdir(d));) {
        if (dot_name(e->d_name))
            continue;
        char a[2048], b[2048];
        snprintf(a, sizeof a, "%s/%s", from, e->d_name);
        snprintf(b, sizeof b, "%s/%s", to, e->d_name);
        ok = move_entry(a, b, progress, err, errsz);
    }
    closedir(d);
    rmdir(from);        /* fails while something stayed behind */
    return ok;
}

bool android_holds_data(const char *dir)
{
    DIR *d = opendir(dir);
    bool found = false;
    for (struct dirent *e; d && !found && (e = readdir(d));)
        found = !dot_name(e->d_name) && !app_only_name(e->d_name);
    if (d)
        closedir(d);
    return found;
}

/* Empty, or a data folder of ours from before: never mix the player's
 * other files into it */
bool android_folder_free(const char *dir)
{
    DIR *d = opendir(dir);
    if (!d)
        return false;
    bool ours = false, other = false;
    for (struct dirent *e; (e = readdir(d));) {
        if (dot_name(e->d_name))
            continue;
        if (!strcmp(e->d_name, "resettlered.log") || !strcmp(e->d_name, "settings.ini"))
            ours = true;
        else
            other = true;
    }
    closedir(d);
    return ours || !other;
}

bool android_move_data(const char *from, const char *to, Progress *progress, char *err, size_t errsz)
{
    if (!SDL_CreateDirectory(to)) {
        snprintf(err, errsz, "%s: %s", to, SDL_GetError());
        return false;
    }
    char names[256][256];
    int count = 0, files = 0;
    DIR *d = opendir(from);
    if (!d) {
        snprintf(err, errsz, "%s: %s", from, strerror(errno));
        return false;
    }
    for (struct dirent *e; count < 256 && (e = readdir(d));) {
        if (dot_name(e->d_name) || app_only_name(e->d_name))
            continue;
        snprintf(names[count], sizeof names[count], "%s", e->d_name);
        char sub[2048];
        snprintf(sub, sizeof sub, "%s/%s", from, names[count++]);
        files += count_files(sub);
    }
    closedir(d);
    /* settings.ini first: a move that stopped halfway leaves a folder that
     * android_folder_free takes again */
    for (int i = 1; i < count; i++)
        if (!strcmp(names[i], "settings.ini")) {
            char first[256];
            memcpy(first, names[0], sizeof first);
            memcpy(names[0], names[i], sizeof first);
            memcpy(names[i], first, sizeof first);
        }
    SDL_SetAtomicInt(&progress->total, files);
    INFO("data folder: moving %d files from %s to %s", files, from, to);
    for (int i = 0; i < count; i++) {
        char a[2048], b[2048];
        snprintf(a, sizeof a, "%s/%s", from, names[i]);
        snprintf(b, sizeof b, "%s/%s", to, names[i]);
        if (!move_entry(a, b, progress, err, errsz))
            return false;
    }
    return true;
}
#endif
