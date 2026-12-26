/*
 * Telegram message frame for the Kindle.
 *
 * Environment:
 *   TG_API_ID, TG_API_HASH   from my.telegram.org
 *   TG_DB_DIR                TDLib database (default ./tdlib-db)
 *   KT_STATE_DIR             selection and settings (default /var/local/kindle-telegram)
 *   KT_APP_DIR               scripts (default /mnt/us/kindle-telegram)
 *   KT_FONT_DIR              fonts (default assets/fonts)
 *   KT_COMICS_DIR            comic pages 0000.png … (default comics)
 *   KT_ALIVE                 file the app writes the time to every 15 s (watchdog)
 *   KT_CONTROL               FIFO taking "tap X Y", "quit" and "restart" lines
 *   KT_RECORD                append everything TDLib sends to this file (JSON lines)
 *   KT_REPLAY                read that file instead of talking to TDLib
 *   KT_LIGHT                 a file that stands in for the front light (tests)
 *   KT_ACTIONS               with KT_REPLAY: "tap X Y; wait SECONDS; pause MILLISECONDS; feed FILE; …" applied afterwards
 *   KT_DUMP                  with KT_REPLAY: print the state of the frame at the end (tests)
 *   KT_REQUESTS              without TDLib: append the requests to this file (tests)
 *   KT_CANVAS_PGM            write the screen as PGM instead of showing it
 *   KT_FILES_DIR             with KT_REPLAY: directory holding the photos
 *   KT_SIZE                  WIDTHxHEIGHT when no screen is available
 *
 * Built with -DKT_NO_TDLIB it only supports KT_REPLAY (host previews).
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "app.h"
#include "canvas.h"
#include "fbink.h"

#ifndef KT_NO_TDLIB
#include <td/telegram/td_json_client.h>
#endif

static int replaying;

static double time_offset;      /* replay only: "wait" moves the clock forward */

static double now(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9 + time_offset;
}

/* ---- replay (host previews) -------------------------------------------- */

/* After a sleep the old connections are dead: TDLib opens new ones at once. */
#define NETWORK_BACK "{\"@type\":\"setNetworkType\",\"type\":{\"@type\":\"networkTypeWiFi\"}}"

/* The power button was held: power.sh switches the Kindle off in a moment.
 * The light goes out, the comic page is saved and the picture stays. */
static int going_off;

static void power_off(void)
{
    going_off = 1;
    ui_sleep(1);
    ui_leave();
}

static void apply_actions(const char *actions)
{
    char *copy = strdup(actions), *save = NULL;
    for (char *item = strtok_r(copy, ";", &save); item; item = strtok_r(NULL, ";", &save)) {
        int x, y;
        double seconds;
        char name[512];
        if (sscanf(item, " tap %d %d", &x, &y) == 2) {
            ui_render();        /* taps hit what is on screen */
            ui_tap(x, y);
        } else if (sscanf(item, " wait %lf", &seconds) == 1) {
            ui_render();
            time_offset += seconds;
            ui_tick(now());
        } else if (sscanf(item, " feed %511s", name) == 1) {
            /* Updates that arrive while the frame runs: one TDLib object a line. */
            FILE *file = fopen(name, "r");
            char *line = NULL;
            size_t capacity = 0;
            ui_render();
            while (file && getline(&line, &capacity, file) > 0) model_handle(line);
            free(line);
            if (file) fclose(file);
            ui_tick(now());
        } else if (sscanf(item, " %511s", name) == 1 && (!strcmp(name, "sleep") || !strcmp(name, "wake"))) {
            ui_render();
            ui_sleep(name[0] == 's');
        } else if (sscanf(item, " %511s", name) == 1 && !strcmp(name, "hold")) {
            ui_render();
            power_off();
        } else if (sscanf(item, " %511s", name) == 1 && !strcmp(name, "online")) {
            td_request(NETWORK_BACK);
        } else if (sscanf(item, " pause %d", &x) == 1) {
            /* Real time, for a script the app started in the background. */
            ui_render();
            usleep((useconds_t)x * 1000);
            ui_tick(now());
        }
    }
    free(copy);
}

static int replay(const char *path)
{
    FILE *file = fopen(path, "r");
    char *line = NULL;
    size_t capacity = 0;
    const char *actions = getenv("KT_ACTIONS");
    if (!file) { perror(path); return 1; }
    if (!model_telegram_enabled()) app.auth = AUTH_OFF;
    while (app.auth != AUTH_OFF && getline(&line, &capacity, file) > 0)
        /* A recording ends with the client closing; previews show it running. */
        if (!strstr(line, "authorizationStateClos")) model_handle(line);
    free(line);
    fclose(file);
    ui_tick(now());
    if (actions && *actions) apply_actions(actions);
    ui_render();
    if (getenv("KT_DUMP")) ui_describe(stdout);
    return 0;
}

#ifdef KT_NO_TDLIB

/* Without TDLib requests go nowhere; tests read them from KT_REQUESTS. */
void td_request(const char *json)
{
    const char *path = getenv("KT_REQUESTS");
    FILE *file = path && *path ? fopen(path, "a") : NULL;
    if (!file) return;
    fprintf(file, "%s\n", json);
    fclose(file);
}

static int run(void)
{
    fprintf(stderr, "built without TDLib: set KT_REPLAY\n");
    return 2;
}

#else

/* ---- TDLib thread ------------------------------------------------------ */

struct node { struct node *next; char *json; };

static pthread_mutex_t queue_lock = PTHREAD_MUTEX_INITIALIZER;
static struct node *queue_head, *queue_tail;
static int wake_pipe[2];
static int client_id;
static volatile int receiver_stop;
static volatile sig_atomic_t signalled;

void td_request(const char *json)
{
    if (!replaying) td_send(client_id, json);
}

static void *receiver(void *unused)
{
    (void)unused;
    while (!receiver_stop) {
        const char *json = td_receive(1.0);
        struct node *node;
        if (!json || !(node = malloc(sizeof *node))) continue;
        node->next = NULL;
        node->json = strdup(json);
        pthread_mutex_lock(&queue_lock);
        if (queue_tail) queue_tail->next = node; else queue_head = node;
        queue_tail = node;
        pthread_mutex_unlock(&queue_lock);
        if (write(wake_pipe[1], "x", 1) < 0 && errno != EAGAIN) break;
    }
    return NULL;
}

static char *next_update(void)
{
    struct node *node;
    char *json;
    pthread_mutex_lock(&queue_lock);
    node = queue_head;
    if (node) { queue_head = node->next; if (!queue_head) queue_tail = NULL; }
    pthread_mutex_unlock(&queue_lock);
    if (!node) return NULL;
    json = node->json;
    free(node);
    return json;
}

static void start_client(void)
{
    client_id = td_create_client_id();
    td_send(client_id, "{\"@type\":\"getOption\",\"name\":\"version\"}");
}

/* ---- touch ------------------------------------------------------------- */

static struct {
    int fd, width, height, min_x, max_x, min_y, max_y;
    int swap_axes, mirror_x, mirror_y;
    int raw_x, raw_y, down, released;
} touch = {.fd = -1};

static void touch_open(int width, int height)
{
    FBInkConfig config = {0};
    config.is_quiet = true;
    touch.width = width; touch.height = height;
    if (fbink_init(FBFD_AUTO, &config) >= 0) {
        FBInkState state = {0};
        fbink_get_state(&config, &state);
        touch.swap_axes = state.touch_swap_axes;
        touch.mirror_x = state.touch_mirror_x;
        touch.mirror_y = state.touch_mirror_y;
    }
    for (int i = 0; i < 16; i++) {
        char path[32], name[128] = {0};
        struct input_absinfo x = {0}, y = {0};
        int fd;
        snprintf(path, sizeof path, "/dev/input/event%d", i);
        if ((fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC)) < 0) continue;
        if (ioctl(fd, EVIOCGNAME(sizeof name), name) < 0 ||
            (!strstr(name, "cyttsp") && !strstr(name, "zforce") && !strstr(name, "zForce") &&
             !strstr(name, "touch") && !strstr(name, "Touch")) ||
            ioctl(fd, EVIOCGABS(ABS_MT_POSITION_X), &x) < 0 ||
            ioctl(fd, EVIOCGABS(ABS_MT_POSITION_Y), &y) < 0) {
            close(fd);
            continue;
        }
        touch.fd = fd;
        touch.min_x = x.minimum; touch.max_x = x.maximum;
        touch.min_y = y.minimum; touch.max_y = y.maximum;
        return;
    }
    fprintf(stderr, "no touch screen found\n");
}

static int scale(int value, int minimum, int maximum, int size)
{
    long scaled;
    if (maximum <= minimum || size <= 1) return 0;
    scaled = ((long)value - minimum) * (size - 1) / (maximum - minimum);
    return scaled < 0 ? 0 : scaled >= size ? size - 1 : (int)scaled;
}

static double now(void);
static double taps_stale_until;     /* taps read before this were aimed at the page before */

static void touch_read(void)
{
    struct input_event event;
    while (read(touch.fd, &event, sizeof event) == sizeof event) {
        if (event.type == EV_ABS) {
            if (event.code == ABS_MT_POSITION_X) touch.raw_x = event.value;
            else if (event.code == ABS_MT_POSITION_Y) touch.raw_y = event.value;
            else if (event.code == ABS_MT_TRACKING_ID) {
                /* Protocol B: -1 lifts the finger. */
                if (event.value >= 0) touch.down = 1;
                else if (touch.down) { touch.down = 0; touch.released = 1; }
            }
        } else if (event.type == EV_KEY && event.code == BTN_TOUCH) {
            if (event.value) touch.down = 1;
            else if (touch.down) { touch.down = 0; touch.released = 1; }
        } else if (event.type == EV_SYN && event.code == SYN_REPORT && touch.released) {
            int x = scale(touch.raw_x, touch.min_x, touch.max_x, touch.swap_axes ? touch.height : touch.width);
            int y = scale(touch.raw_y, touch.min_y, touch.max_y, touch.swap_axes ? touch.width : touch.height);
            int canvas_x, canvas_y;
            touch.released = 0;
            if (touch.swap_axes) { int swap = x; x = y; y = swap; }
            if (touch.mirror_x) x = touch.width - 1 - x;
            if (touch.mirror_y) y = touch.height - 1 - y;
            canvas_from_screen(x, y, &canvas_x, &canvas_y);
            /* A tap made while another page was still being drawn was aimed
             * at the old page: the menu corner is also "back". */
            if (now() < taps_stale_until) continue;
            ui_tap(canvas_x, canvas_y);
        }
    }
}

/* ---- control FIFO (tests) ---------------------------------------------- */

static int restart_wanted;      /* "restart" on the control FIFO: end with status 75 */

/* The power button puts the Kindle to sleep and wakes it; powerd does the
 * real work (suspend to RAM). The frame follows: the light goes out and the
 * picture stays as it is; on waking the page is drawn again. Amazon's screen
 * saver pictures are unloaded by start.sh. */

static void power_asleep(int asleep)
{
    if (going_off || asleep == ui_asleep()) return;
    ui_sleep(asleep);
    if (!asleep) canvas_forget();
}

static void control_read(int fd)
{
    static char buffer[256];
    static size_t used;
    ssize_t count;
    while ((count = read(fd, buffer + used, sizeof buffer - 1 - used)) > 0) {
        char *newline;
        used += (size_t)count;
        buffer[used] = 0;
        while ((newline = strchr(buffer, '\n'))) {
            int x, y;
            *newline = 0;
            if (sscanf(buffer, "tap %d %d", &x, &y) == 2) ui_tap(x, y);
            else if (!strcmp(buffer, "quit")) app.quit = 1;
            else if (!strcmp(buffer, "restart")) app.quit = restart_wanted = 1;
            /* power.sh reports the power button: see below. */
            else if (!strcmp(buffer, "sleep")) power_asleep(1);
            else if (!strcmp(buffer, "wake")) power_asleep(0);
            else if (!strcmp(buffer, "online")) td_request(NETWORK_BACK);
            else if (!strcmp(buffer, "off")) power_off();
            used -= (size_t)(newline + 1 - buffer);
            memmove(buffer, newline + 1, used + 1);
        }
        if (used == sizeof buffer - 1) used = 0;
    }
}

static void on_signal(int number) { (void)number; signalled = 1; }

static int run(void)
{
    const char *record_path = getenv("KT_RECORD"), *control_path = getenv("KT_CONTROL");
    FILE *record = record_path && *record_path ? fopen(record_path, "a") : NULL;
    struct pollfd fds[3];
    pthread_t thread;
    int control = -1, closing = 0, first = 1;
    double last_present = 0, dirty_since = 0, last_power_check = 0, closing_since = 0;
    int page_shown = -1;
    const char *alive_path = getenv("KT_ALIVE");
    /* Without Telegram no client runs: the frame shows comics only. */
    int telegram = model_telegram_enabled();

    if (telegram && (!getenv("TG_API_ID") || !getenv("TG_API_HASH"))) {
        fprintf(stderr, "TG_API_ID and TG_API_HASH must be set\n");
        return 2;
    }
    if (pipe2(wake_pipe, O_NONBLOCK | O_CLOEXEC) != 0) return 1;
    if (control_path && *control_path) {
        mkfifo(control_path, 0600);
        control = open(control_path, O_RDWR | O_NONBLOCK | O_CLOEXEC);
    }
    signal(SIGTERM, on_signal);
    signal(SIGINT, on_signal);
    signal(SIGPIPE, SIG_IGN);
    td_execute("{\"@type\":\"setLogVerbosityLevel\",\"new_verbosity_level\":1}");
    if (telegram) {
        start_client();
        pthread_create(&thread, NULL, receiver, NULL);
    } else app.auth = AUTH_OFF;

    for (;;) {
        char drain[64], *json;
        double time_now;
        fds[0] = (struct pollfd){wake_pipe[0], POLLIN, 0};
        fds[1] = (struct pollfd){touch.fd, POLLIN, 0};
        fds[2] = (struct pollfd){control, POLLIN, 0};
        poll(fds, 3, app.dirty || ui_urgent() ? 200 : 1000);
        while (read(wake_pipe[0], drain, sizeof drain) > 0) {}
        while ((json = next_update())) {
            if (record) { fputs(json, record); fputc('\n', record); }
            model_handle(json);
            free(json);
        }
        if (record) fflush(record);
        if (touch.fd >= 0 && (fds[1].revents & POLLIN)) touch_read();
        if (control >= 0 && (fds[2].revents & POLLIN)) control_read(control);
        time_now = now();
        ui_tick(time_now);
        /* Every 15 s: the sign of life, and powerd's state in case power.sh
         * missed a press of the button. Awake, powerd's ten minutes until it
         * would fall asleep by itself begin anew: preventScreenSaver would do
         * that too, but then powerd ignores the power button. */
        if (time_now - last_power_check >= 15.0) {
            last_power_check = time_now;
            /* Sign of life for watchdog.sh, which kills a hanging app. */
            if (alive_path && *alive_path) {
                FILE *alive = fopen(alive_path, "w");
                if (alive) {
                    fprintf(alive, "%ld\n", (long)time(NULL));
                    fclose(alive);
                }
            }
            {
                /* Status 0: awake. Status 3: not awake. Anything else: powerd did not answer. */
                int status = system("state=$(lipc-get-prop com.lab126.powerd state 2>/dev/null); "
                                    "[ \"$state\" = active ] && { lipc-set-prop -i com.lab126.powerd "
                                    "touchScreenSaverTimeout 1 >/dev/null 2>&1; exit 0; }; "
                                    "[ -n \"$state\" ] && exit 3; exit 4");
                if (status != -1 && WIFEXITED(status)) {
                    if (WEXITSTATUS(status) == 0) power_asleep(0);
                    else if (WEXITSTATUS(status) == 3) power_asleep(1);
                }
            }
        }
        if ((app.quit || signalled) && !closing) {
            closing = 1;
            closing_since = time_now;
            if (!telegram) break;
            td_send(client_id, "{\"@type\":\"close\"}");
        }
        /* A client that never reports "closed" must not hold the app. */
        if (closing && time_now - closing_since > 20) break;
        if (app.auth == AUTH_CLOSED) {
            if (closing) break;
            /* Logged out: a fresh client asks for a new login. */
            model_reset();
            start_client();
        }
        /* Taps are drawn at once; Telegram updates wait until they settle. */
        if (app.dirty && !dirty_since) dirty_since = time_now;
        if (ui_urgent() || first ||
            (app.dirty && time_now - dirty_since >= 0.6 && time_now - last_present >= 2.0)) {
            ui_render();
            if (ui_page_id() != page_shown) {
                /* By this program's clock, not the events' own: the Kindle
                 * sets its time when it gets online. The e-ink picture
                 * takes a moment to appear after the call returns. */
                page_shown = ui_page_id();
                taps_stale_until = now() + 0.4;
            }
            first = 0;
            dirty_since = 0;
            last_present = now();
        }
    }
    if (telegram) {
        receiver_stop = 1;
        pthread_join(thread, NULL);     /* td_receive waits one second at most */
    }
    if (record) fclose(record);
    ui_leave();
    return restart_wanted || app.restart ? 75 : 0;     /* 75: start.sh runs the app again */
}

#endif

int main(void)
{
    int width = 758, height = 1024, result;
    const char *size = getenv("KT_SIZE"), *replay_path = getenv("KT_REPLAY");

    if (!(size && sscanf(size, "%dx%d", &width, &height) == 2))
        canvas_screen_size(&width, &height);
    if (canvas_begin(width, height) != 0) return 1;
    model_load_config();
    ui_init();
    if (replay_path && *replay_path) {
        replaying = 1;
        result = replay(replay_path);
    } else {
#ifndef KT_NO_TDLIB
        touch_open(width, height);
#endif
        result = run();
    }
    canvas_end();
    return result;
}
