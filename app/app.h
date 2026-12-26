#ifndef KT_APP_H
#define KT_APP_H
/* Shared state of the Telegram message frame. */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

enum { MODE_OFF, MODE_ALL, MODE_PHOTOS, MODE_COUNT };
enum { KIND_TEXT, KIND_PHOTO };
/* AUTH_OFF: Telegram is switched off in the settings, no client runs. */
enum { AUTH_STARTING, AUTH_QR, AUTH_PASSWORD, AUTH_READY, AUTH_LOGGING_OUT, AUTH_CLOSED, AUTH_OFF };

struct chat {
    int64_t id;
    int64_t order;      /* position in the main chat list, 0 = not in it */
    char title[128];
    int mode;           /* MODE_*: whether and how the frame shows this chat */
};

struct message {
    int64_t chat_id, id, sender_id;
    long date;
    int kind;
    char *text;         /* message text or photo caption, never NULL */
    int file_id;        /* photo file, 0 = none */
    int photo_w, photo_h;
    char *path;         /* downloaded photo, NULL until complete */
    int requested;      /* download already asked for */
    int failed;         /* the download ended without the file */
    int retries;        /* how often that happened */
};

struct app {
    int auth;
    char login_link[512];
    char password_hint[128];
    char connection[64];    /* empty when connected */
    int dirty;              /* something visible changed */
    int new_message;        /* a message for the frame arrived */
    int quit;
    int restart;            /* with quit: start again at once (exit status 75) */
};

extern struct app app;

/* main.c: sends a request to TDLib (no-op in replay mode). */
void td_request(const char *json);

/* model.c */
void model_load_config(void);
void model_reset(void);
void model_handle(const char *json);
int model_sorted_chats(struct chat **out, int max);
int model_is_saved_messages(const struct chat *chat);
void model_set_mode(struct chat *chat, int mode);
int model_selected_count(void);
/* Messages not dismissed yet, oldest first. */
int model_visible(struct message **out, int max);
/* Forgets all of them, for good (file "seen"). */
void model_dismiss(void);
const char *model_sender_name(const struct message *message);
const struct chat *model_chat(int64_t id);
void model_request_photo(struct message *message);
void model_check_password(const char *password);
void model_log_out(void);
/* Whether the frame uses Telegram at all (file "telegram", default yes). */
int model_telegram_enabled(void);
void model_set_telegram(int enabled);
const char *state_path(const char *name, char *buffer, size_t size);

/* i18n.c: the texts of the frame; German is the key and the fallback. */
enum { LANGUAGE_COUNT = 5, LANGUAGE_FIRST_START = 2 };  /* a new frame greets in French */
const char *T(const char *german);
int language_current(void);
void language_set(int value);
const char *language_name(int value);

/* image.c: grayscale pixels of an image file, cached for the last file. */
const unsigned char *image_load(const char *path, int *width, int *height);

/* screens.c */
void ui_render(void);
void ui_tap(int x, int y);
void ui_tick(double now);
int ui_urgent(void);
void ui_init(void);
void ui_leave(void);
void ui_repaint(void);
/* The power button was pressed: the picture stays, light off, no taps; 0 wakes. */
void ui_sleep(int asleep);
int ui_asleep(void);
int ui_page_id(void);
/* One line about what the frame shows, for the tests (KT_DUMP). */
void ui_describe(FILE *out);

#endif
