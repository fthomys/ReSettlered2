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
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <android/asset_manager.h>
#include <android/asset_manager_jni.h>
#include <jni.h>
#include <SDL3/SDL.h>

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
#endif
