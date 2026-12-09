/* Discord's Rich Presence: the line under a player's name in Discord that
 * says what they play.
 *
 * The Discord client listens on a local socket, discord-ipc-0 to -9 in the
 * runtime directory (or in the folder of its Flatpak or Snap sandbox), on
 * Windows on the named pipe \\.\pipe\discord-ipc-0 to -9. A
 * program connects, names its Discord application (the client ID from the
 * developer portal) and sends its activity as JSON in small frames. The
 * Discord SDKs do the same over the same socket; talking to it directly
 * keeps a closed-source library out of a GPL program.
 *
 * The talk runs on a thread of its own, so a slow or missing Discord never
 * holds up the game: the game thread only stores what to show
 * (discord_show), and the thread sends it when it changed. While Discord is
 * not running it looks for the socket again every 20 seconds, quietly.
 *
 * Headless runs leave Discord alone unless S2R_DISCORD_DIR names a folder
 * to look for the socket in, which the tests use for a stand-in. Pipe
 * names cannot hold a backslash, so on Windows it is a prefix put before
 * "discord-ipc-N" instead, such as \\.\pipe\s2r-test-. */
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#endif

#include <SDL3/SDL.h>

#include "rt.h"

#define CLIENT_ID   "1578418827870347360"   /* the ReSettlered II application */
#define RETRY_MS    20000
#define TICK_MS     250
#define TEXT_SIZE   128                     /* Discord's limit for details and state */

enum { OP_HANDSHAKE, OP_FRAME, OP_CLOSE, OP_PING, OP_PONG };

typedef struct {
    bool on;
    char details[TEXT_SIZE], state[TEXT_SIZE], logo[TEXT_SIZE];
    int64_t start;
    unsigned version;
} Activity;

static SDL_Mutex *lock;
static Activity wanted;

void discord_show(const char *details, const char *state, int64_t start)
{
    if (!lock)
        return;
    SDL_LockMutex(lock);
    wanted.on = details != NULL;
    snprintf(wanted.details, TEXT_SIZE, "%s", details ? details : "");
    snprintf(wanted.state, TEXT_SIZE, "%s", state ? state : "");
    wanted.start = start;
    wanted.version++;
    SDL_UnlockMutex(lock);
}

void discord_logo_text(const char *text)
{
    if (!lock || !text)
        return;
    SDL_LockMutex(lock);
    if (strcmp(wanted.logo, text)) {
        snprintf(wanted.logo, TEXT_SIZE, "%s", text);
        wanted.version++;
    }
    SDL_UnlockMutex(lock);
}

#ifdef _WIN32
typedef HANDLE Conn;
#define NO_CONN INVALID_HANDLE_VALUE

static Conn conn_open(const char *path)
{
    return CreateFileA(path, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
}

static void conn_close(Conn c)
{
    CloseHandle(c);
}

static bool conn_write(Conn c, const void *p, size_t n)
{
    DWORD w;
    return WriteFile(c, p, (DWORD)n, &w, NULL) && w == n;
}

/* How many bytes wait once some do, 0 after timeout_ms without, -1 when
 * the pipe broke. Pipes opened without overlapped I/O cannot be waited on,
 * so this peeks. */
static int conn_wait(Conn c, int timeout_ms)
{
    uint64_t end = SDL_GetTicks() + (uint64_t)timeout_ms;
    for (;;) {
        DWORD avail;
        if (!PeekNamedPipe(c, NULL, 0, NULL, &avail, NULL))
            return -1;
        if (avail)
            return avail > INT_MAX ? INT_MAX : (int)avail;
        if (SDL_GetTicks() >= end)
            return 0;
        SDL_Delay(5);
    }
}

/* n bytes by SDL_GetTicks() == end. A pipe read blocks until it has what
 * it asked for, so it asks only for what waits. */
static bool conn_read(Conn c, void *p, size_t n, uint64_t end)
{
    uint8_t *b = p;
    while (n) {
        uint64_t now = SDL_GetTicks();
        int avail = now < end ? conn_wait(c, (int)(end - now)) : 0;
        if (avail <= 0)
            return false;
        DWORD r, want = (DWORD)(n < (size_t)avail ? n : (size_t)avail);
        if (!ReadFile(c, b, want, &r, NULL) || r == 0)
            return false;
        b += r;
        n -= r;
    }
    return true;
}

static int self_pid(void)
{
    return (int)GetCurrentProcessId();
}
#else
typedef int Conn;
#define NO_CONN (-1)

static Conn conn_open(const char *path)
{
    struct sockaddr_un a = {.sun_family = AF_UNIX};
    if (strlen(path) >= sizeof a.sun_path)
        return -1;
    strcpy(a.sun_path, path);
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0)
        return -1;
    if (connect(fd, (struct sockaddr *)&a, sizeof a) != 0) {
        close(fd);
        return -1;
    }
#ifdef SO_NOSIGPIPE
    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
#endif
    return fd;
}

static void conn_close(Conn c)
{
    close(c);
}

static bool conn_write(Conn fd, const void *p, size_t n)
{
    const uint8_t *b = p;
    while (n) {
#ifdef MSG_NOSIGNAL
        ssize_t w = send(fd, b, n, MSG_NOSIGNAL);
#else
        ssize_t w = send(fd, b, n, 0);
#endif
        if (w < 0 && errno == EINTR)
            continue;
        if (w <= 0)
            return false;
        b += w;
        n -= (size_t)w;
    }
    return true;
}

static int conn_wait(Conn fd, int timeout_ms)
{
    struct pollfd p = {fd, POLLIN, 0};
    int r;
    /* a signal is no lost connection */
    while ((r = poll(&p, 1, timeout_ms)) < 0 && errno == EINTR)
        ;
    return r < 0 ? -1 : r > 0;
}

/* n bytes by SDL_GetTicks() == end; after poll a read does not block */
static bool conn_read(Conn fd, void *p, size_t n, uint64_t end)
{
    uint8_t *b = p;
    while (n) {
        uint64_t now = SDL_GetTicks();
        if (now >= end || conn_wait(fd, (int)(end - now)) <= 0)
            return false;
        ssize_t r = read(fd, b, n);
        if (r < 0 && errno == EINTR)
            continue;
        if (r <= 0)
            return false;
        b += r;
        n -= (size_t)r;
    }
    return true;
}

static int self_pid(void)
{
    return (int)getpid();
}
#endif

static bool send_frame(Conn fd, uint32_t op, const char *json, size_t len)
{
    uint8_t buf[2048];
    if (len + 8 > sizeof buf)
        return false;
    memcpy(buf, &op, 4);            /* little endian, as Discord wants it */
    uint32_t n = (uint32_t)len;
    memcpy(buf + 4, &n, 4);
    memcpy(buf + 8, json, len);
    /* in one write: a message-mode pipe keeps it one message */
    return conn_write(fd, buf, len + 8);
}

/* Discord's frames are a few KB; a length beyond this comes from
 * something else on the socket and is not read through */
#define FRAME_MAX 65536
/* Once a frame begins, the rest of it has this long: a peer that stops
 * halfway would otherwise hold the thread, and the presence, for good. */
#define FRAME_MS  3000

/* One frame within timeout_ms: 1 read, 0 nothing came, -1 connection gone.
 * Payloads longer than the buffer are cut. */
static int read_frame(Conn fd, int timeout_ms, uint32_t *op, char *json, size_t size)
{
    int r = conn_wait(fd, timeout_ms);
    if (r == 0)
        return 0;
    uint64_t end = SDL_GetTicks() + FRAME_MS;
    uint32_t head[2];
    if (r < 0 || !conn_read(fd, head, sizeof head, end))
        return -1;
    *op = head[0];
    if (head[1] > FRAME_MAX)
        return -1;
    size_t len = head[1], keep = len < size - 1 ? len : size - 1;
    if (!conn_read(fd, json, keep, end))
        return -1;
    json[keep] = 0;
    for (char skip[256]; len > keep;) {
        size_t n = len - keep < sizeof skip ? len - keep : sizeof skip;
        if (!conn_read(fd, skip, n, end))
            return -1;
        keep += n;
    }
    return 1;
}

/* Discord's socket, wherever this system's Discord keeps it */
static Conn find_discord(void)
{
    const char *test = getenv("S2R_DISCORD_DIR");
#ifdef _WIN32
    for (int i = 0; i < 10; i++) {
        char path[512];
        snprintf(path, sizeof path, "%sdiscord-ipc-%d", test ? test : "\\\\.\\pipe\\", i);
        Conn c = conn_open(path);
        if (c != NO_CONN)
            return c;
    }
    return NO_CONN;
#else
    const char *bases[] = {test, test ? NULL : getenv("XDG_RUNTIME_DIR"),
                           test ? NULL : getenv("TMPDIR"), test ? NULL : "/tmp"};
    static const char *const sandboxes[] = {
        "", "app/com.discordapp.Discord/", "snap.discord/", "snap.discord-canary/",
        ".flatpak/dev.vencord.Vesktop/xdg-run/",
    };
    for (size_t b = 0; b < sizeof bases / sizeof bases[0]; b++) {
        if (!bases[b])
            continue;
        for (size_t s = 0; s < sizeof sandboxes / sizeof sandboxes[0]; s++)
            for (int i = 0; i < 10; i++) {
                char path[512];
                snprintf(path, sizeof path, "%s/%sdiscord-ipc-%d", bases[b], sandboxes[s], i);
                Conn c = conn_open(path);
                if (c != NO_CONN)
                    return c;
            }
    }
    return NO_CONN;
#endif
}

/* Connect and introduce ourselves; -1 when Discord is not there or refuses */
static Conn open_discord(void)
{
    Conn fd = find_discord();
    if (fd == NO_CONN)
        return NO_CONN;
    const char *hello = "{\"v\":1,\"client_id\":\"" CLIENT_ID "\"}";
    char reply[1024];
    uint32_t op;
    if (!send_frame(fd, OP_HANDSHAKE, hello, strlen(hello))
        || read_frame(fd, 3000, &op, reply, sizeof reply) != 1
        || op != OP_FRAME || !strstr(reply, "\"READY\"")) {
        INFO("discord: no handshake");
        conn_close(fd);
        return NO_CONN;
    }
    INFO("discord: connected");
    return fd;
}

/* s as a JSON string, quotes included */
static size_t json_string(char *out, size_t size, const char *s)
{
    size_t n = 0;
    if (n + 1 < size)
        out[n++] = '"';
    for (; *s && n + 8 < size; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') {
            out[n++] = '\\';
            out[n++] = (char)c;
        } else if (c < 0x20) {
            n += (size_t)snprintf(out + n, size - n, "\\u%04x", c);
        } else {
            out[n++] = (char)c;
        }
    }
    if (n + 1 < size)
        out[n++] = '"';
    out[n] = 0;
    return n;
}

static bool send_activity(Conn fd, const Activity *a)
{
    static unsigned nonce;
    char json[1536], details[2 * TEXT_SIZE + 8], state[2 * TEXT_SIZE + 8], logo[2 * TEXT_SIZE + 8];
    char times[64] = "";
    json_string(details, sizeof details, a->details);
    json_string(state, sizeof state, a->state);
    json_string(logo, sizeof logo, a->logo[0] ? a->logo : "ReSettlered II");
    if (a->start)
        snprintf(times, sizeof times, ",\"timestamps\":{\"start\":%lld}", (long long)a->start);
    /* Discord refuses a state shorter than two characters */
    bool has_state = strlen(a->state) >= 2;
    int n = snprintf(json, sizeof json,
                     "{\"cmd\":\"SET_ACTIVITY\",\"args\":{\"pid\":%d,\"activity\":{"
                     "\"details\":%s%s%s%s,"
                     "\"assets\":{\"large_image\":\"logo\",\"large_text\":%s}}},"
                     "\"nonce\":\"%u\"}",
                     self_pid(), details, has_state ? ",\"state\":" : "",
                     has_state ? state : "", times, logo, ++nonce);
    return n > 0 && (size_t)n < sizeof json && send_frame(fd, OP_FRAME, json, (size_t)n);
}

/* Answers and pings that came in; false when Discord closed the connection */
static bool read_replies(Conn fd)
{
    char json[2048];
    uint32_t op;
    int r;
    while ((r = read_frame(fd, 0, &op, json, sizeof json)) == 1) {
        if (op == OP_PING && !send_frame(fd, OP_PONG, json, strlen(json)))
            return false;
        if (op == OP_CLOSE)
            return false;
        if (op == OP_FRAME && strstr(json, "\"evt\":\"ERROR\""))
            WARN("discord: %s", json);
    }
    return r == 0;
}

static int run(void *unused)
{
    (void)unused;
    Conn fd = NO_CONN;
    unsigned sent = 0;
    uint64_t next_try = 0;
    for (;;) {
        SDL_Delay(TICK_MS);
        Activity a;
        SDL_LockMutex(lock);
        a = wanted;
        SDL_UnlockMutex(lock);
        if (!a.on) {
            /* closing the connection is what clears it in Discord */
            if (fd != NO_CONN) {
                conn_close(fd);
                fd = NO_CONN;
                INFO("discord: disconnected");
            }
            next_try = 0;           /* switched on again, connect at once */
            continue;
        }
        if (fd == NO_CONN) {
            if (SDL_GetTicks() < next_try)
                continue;
            next_try = SDL_GetTicks() + RETRY_MS;
            fd = open_discord();
            if (fd == NO_CONN)
                continue;
            sent = a.version - 1;
        }
        bool ok = read_replies(fd);
        if (ok && sent != a.version) {
            ok = send_activity(fd, &a);
            sent = a.version;
        }
        if (!ok) {
            conn_close(fd);
            fd = NO_CONN;
            INFO("discord: connection lost");
        }
    }
    return 0;
}

void discord_init(void)
{
    if (opt_headless && !getenv("S2R_DISCORD_DIR"))
        return;
    lock = SDL_CreateMutex();
    SDL_Thread *t = lock ? SDL_CreateThread(run, "discord", NULL) : NULL;
    if (!t) {
        WARN("discord: no thread: %s", SDL_GetError());
        SDL_DestroyMutex(lock);
        lock = NULL;
        return;
    }
    SDL_DetachThread(t);
}
