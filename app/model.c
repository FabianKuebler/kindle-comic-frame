/* Chats, users and messages as TDLib reports them, plus the saved selection. */
#define _POSIX_C_SOURCE 200809L
#include "app.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "cJSON.h"

enum { MAX_CHATS = 400, MAX_MESSAGES = 400, MAX_USERS = 6000, HISTORY_WANTED = 30,
       HISTORY_ROUNDS = 6, CHATS_WANTED = 150, PHOTO_TARGET = 1024 };

struct user { int64_t id; char name[64]; };
struct selection { int64_t id; int mode; long since; };    /* since: when it was ticked */

struct app app;

static struct chat chats[MAX_CHATS];
static int chat_count;
static struct message messages[MAX_MESSAGES];
static int message_count;
static struct user *users;
static int user_count, user_capacity;
/* Selection read from disk; applies to chats as they become known. */
static struct selection saved[MAX_CHATS];
static int saved_count;
/* Messages up to this time have been dismissed on the frame (file "seen"). */
static long seen_date;
static int64_t my_id;       /* the account's own user id, 0 until TDLib tells */

/* ---- JSON helpers ----------------------------------------------------- */

static const cJSON *child(const cJSON *object, const char *key)
{
    return cJSON_GetObjectItemCaseSensitive(object, key);
}

static const char *string_at(const cJSON *object, const char *key)
{
    const cJSON *item = child(object, key);
    return cJSON_IsString(item) ? item->valuestring : "";
}

/* TDLib sends int53 as numbers and int64 as strings. */
static int64_t int_at(const cJSON *object, const char *key)
{
    const cJSON *item = child(object, key);
    if (cJSON_IsString(item)) return strtoll(item->valuestring, NULL, 10);
    return cJSON_IsNumber(item) ? (int64_t)item->valuedouble : 0;
}

static int is_type(const cJSON *object, const char *type)
{
    return !strcmp(string_at(object, "@type"), type);
}

static void copy_line(char *target, size_t size, const char *source)
{
    size_t n = 0;
    for (; *source && n + 1 < size; source++)
        target[n++] = *source == '\n' || *source == '\r' || *source == '\t' ? ' ' : *source;
    /* Do not cut a UTF-8 sequence in half. */
    if (((unsigned char)*source & 0xC0) == 0x80) {
        while (n > 0 && ((unsigned char)target[n - 1] & 0xC0) == 0x80) n--;
        if (n > 0) n--;
    }
    target[n] = 0;
}

static void send_object(cJSON *request)
{
    char *text = cJSON_PrintUnformatted(request);
    td_request(text);
    free(text);
    cJSON_Delete(request);
}

/* ---- saved selection -------------------------------------------------- */

const char *state_path(const char *name, char *buffer, size_t size)
{
    const char *dir = getenv("KT_STATE_DIR");
    snprintf(buffer, size, "%s/%s", dir && *dir ? dir : "/var/local/kindle-telegram", name);
    return buffer;
}

static void save_seen(void)
{
    char path[512];
    FILE *file = fopen(state_path("seen", path, sizeof path), "w");
    if (!file) return;
    fprintf(file, "%ld\n", seen_date);
    fclose(file);
}

void model_load_config(void)
{
    char path[512], line[96];
    FILE *file = fopen(state_path("chats", path, sizeof path), "r");
    saved_count = 0;
    while (file && saved_count < MAX_CHATS && fgets(line, sizeof line, file)) {
        long long id;
        long since = 0;
        int mode;
        if (sscanf(line, "%lld %d %ld", &id, &mode, &since) < 2) continue;
        if (mode > MODE_OFF && mode < MODE_COUNT) {
            saved[saved_count].id = id;
            saved[saved_count].since = since;
            saved[saved_count++].mode = mode;
        }
    }
    if (file) fclose(file);
    if ((file = fopen(state_path("seen", path, sizeof path), "r"))) {
        if (fscanf(file, "%ld", &seen_date) != 1) seen_date = 0;
        fclose(file);
    } else {
        /* First start: what is in the chats already is not news. */
        seen_date = (long)time(NULL);
        save_seen();
    }
}

static void save_config(void)
{
    char path[512], temporary[520];
    FILE *file;
    state_path("chats", path, sizeof path);
    snprintf(temporary, sizeof temporary, "%s.tmp", path);
    if (!(file = fopen(temporary, "w"))) return;
    for (int i = 0; i < saved_count; i++)
        fprintf(file, "%lld %d %ld\n", (long long)saved[i].id, saved[i].mode, saved[i].since);
    if (fclose(file) == 0) rename(temporary, path);
}

static int saved_mode(int64_t id)
{
    for (int i = 0; i < saved_count; i++)
        if (saved[i].id == id) return saved[i].mode;
    return MODE_OFF;
}

/* ---- lookups ---------------------------------------------------------- */

static struct chat *find_chat(int64_t id, int create)
{
    for (int i = 0; i < chat_count; i++)
        if (chats[i].id == id) return &chats[i];
    if (!create || chat_count == MAX_CHATS) return NULL;
    memset(&chats[chat_count], 0, sizeof chats[0]);
    chats[chat_count].id = id;
    chats[chat_count].mode = saved_mode(id);
    return &chats[chat_count++];
}

const struct chat *model_chat(int64_t id) { return find_chat(id, 0); }

static const char *user_name(int64_t id)
{
    for (int i = 0; i < user_count; i++)
        if (users[i].id == id) return users[i].name;
    return "";
}

const char *model_sender_name(const struct message *message)
{
    const struct chat *chat;
    const char *name = user_name(message->sender_id);
    if (*name) return name;
    chat = model_chat(message->sender_id);
    if (!chat) chat = model_chat(message->chat_id);
    return chat ? chat->title : "";
}

static void set_user(const cJSON *data)
{
    int64_t id = int_at(data, "id");
    char name[160];
    struct user *user = NULL;
    for (int i = 0; i < user_count && !user; i++)
        if (users[i].id == id) user = &users[i];
    if (!user) {
        if (user_count == user_capacity) {
            int capacity = user_capacity ? user_capacity * 2 : 256;
            struct user *grown;
            if (capacity > MAX_USERS) capacity = MAX_USERS;
            if (capacity == user_capacity ||
                !(grown = realloc(users, (size_t)capacity * sizeof *users))) return;
            users = grown;
            user_capacity = capacity;
        }
        user = &users[user_count++];
        user->id = id;
    }
    snprintf(name, sizeof name, "%s%s%s", string_at(data, "first_name"),
             *string_at(data, "last_name") ? " " : "", string_at(data, "last_name"));
    copy_line(user->name, sizeof user->name, name);
}

int model_is_saved_messages(const struct chat *chat) { return my_id && chat->id == my_id; }

int model_sorted_chats(struct chat **out, int max)
{
    int count = 0;
    for (int i = 0; i < chat_count && count < max; i++)
        if (chats[i].order || chats[i].mode != MODE_OFF) out[count++] = &chats[i];
    /* Selected chats first, then as Telegram orders them. Insertion sort: small. */
    for (int i = 1; i < count; i++) {
        struct chat *item = out[i];
        int j = i;
        while (j > 0) {
            struct chat *other = out[j - 1];
            /* Saved Messages on top, then the chosen chats. */
            int item_selected = item->id == my_id ? 2 : item->mode != MODE_OFF;
            int other_selected = other->id == my_id ? 2 : other->mode != MODE_OFF;
            if (item_selected < other_selected ||
                (item_selected == other_selected && item->order <= other->order)) break;
            out[j] = other;
            j--;
        }
        out[j] = item;
    }
    return count;
}

int model_selected_count(void)
{
    /* The saved selection, not the chats loaded so far: after a start the
     * chats arrive from the server only once the connection is up. */
    return saved_count;
}

/* ---- messages --------------------------------------------------------- */

static void free_message(struct message *message)
{
    free(message->text);
    free(message->path);
}

static struct message *find_message(int64_t chat_id, int64_t id)
{
    for (int i = 0; i < message_count; i++)
        if (messages[i].chat_id == chat_id && messages[i].id == id) return &messages[i];
    return NULL;
}

static void remove_message_at(int index)
{
    free_message(&messages[index]);
    memmove(&messages[index], &messages[index + 1],
            (size_t)(message_count - index - 1) * sizeof messages[0]);
    message_count--;
}

/* Newest first; within a second the higher id is newer. */
static int newer(const struct message *a, const struct message *b)
{
    return a->date != b->date ? a->date > b->date : a->id > b->id;
}

static void format_size(long long bytes, char *out, size_t size)
{
    if (bytes >= 1024 * 1024) snprintf(out, size, "%.1f MB", (double)bytes / (1024.0 * 1024.0));
    else snprintf(out, size, "%lld kB", (bytes + 1023) / 1024);
}

/* Fills kind, text and photo from TDLib's message content. Returns 0 for
 * content the frame does not show (service messages). */
static int read_content(struct message *message, const cJSON *content)
{
    const char *type = string_at(content, "@type");
    const char *caption = string_at(child(content, "caption"), "text");
    const char *label = NULL, *emoji = "";
    /* Telegram allows 4096 characters, which can be three times as many bytes. */
    static char text[16400];
    message->kind = KIND_TEXT;
    message->file_id = 0;
    if (!strcmp(type, "messageText")) {
        snprintf(text, sizeof text, "%s", string_at(child(content, "text"), "text"));
    } else if (!strcmp(type, "messagePhoto")) {
        const cJSON *size, *best = NULL;
        int best_edge = 0;
        cJSON_ArrayForEach(size, child(child(content, "photo"), "sizes")) {
            int w = (int)int_at(size, "width"), h = (int)int_at(size, "height");
            int edge = w > h ? w : h;
            /* The smallest size that fills the screen, else the largest. */
            if (!best || (best_edge < PHOTO_TARGET ? edge > best_edge
                                                   : edge >= PHOTO_TARGET && edge < best_edge)) {
                best = size;
                best_edge = edge;
            }
        }
        if (!best) return 0;
        message->kind = KIND_PHOTO;
        message->file_id = (int)int_at(child(best, "photo"), "id");
        message->photo_w = (int)int_at(best, "width");
        message->photo_h = (int)int_at(best, "height");
        if (cJSON_IsTrue(child(child(child(best, "photo"), "local"), "is_downloading_completed"))) {
            free(message->path);
            message->path = strdup(string_at(child(child(best, "photo"), "local"), "path"));
        }
        snprintf(text, sizeof text, "%s", caption);
    } else if (!strcmp(type, "messageDocument")) {
        const cJSON *document = child(content, "document");
        char size[32];
        format_size((long long)int_at(child(document, "document"), "size"), size, sizeof size);
        snprintf(text, sizeof text, "\xF0\x9F\x93\x8E %s (%s)%s%s", string_at(document, "file_name"),
                 size, *caption ? "\n\n" : "", caption);
    } else if (!strcmp(type, "messageVideo")) { emoji = "\xF0\x9F\x8E\xAC"; label = T("Video"); }
    else if (!strcmp(type, "messageAnimation")) { emoji = "\xF0\x9F\x8E\xAC"; label = "GIF"; }
    else if (!strcmp(type, "messageVoiceNote")) { emoji = "\xF0\x9F\x8E\xA4"; label = T("Sprachnachricht"); }
    else if (!strcmp(type, "messageVideoNote")) { emoji = "\xF0\x9F\x8E\xAC"; label = T("Videonachricht"); }
    else if (!strcmp(type, "messageAudio")) { emoji = "\xF0\x9F\x8E\xB5"; label = T("Audio"); }
    else if (!strcmp(type, "messageLocation")) { emoji = "\xF0\x9F\x93\x8D"; label = T("Standort"); }
    else if (!strcmp(type, "messagePoll")) {
        snprintf(text, sizeof text, "\xF0\x9F\x93\x8A %s",
                 string_at(child(child(content, "poll"), "question"), "text"));
    } else if (!strcmp(type, "messageAnimatedEmoji") || !strcmp(type, "messageDice")) {
        /* A message that is one emoji only comes as an animated emoji. */
        snprintf(text, sizeof text, "%s", string_at(content, "emoji"));
    } else if (!strcmp(type, "messageSticker")) {
        snprintf(text, sizeof text, "%s", string_at(child(content, "sticker"), "emoji"));
    } else return 0;
    if (label) snprintf(text, sizeof text, "%s %s%s%s", emoji, label, *caption ? "\n\n" : "", caption);
    {
        /* A text cut by the buffer must not end inside a character. */
        size_t length = strlen(text);
        if (length == sizeof text - 1) {
            while (length && ((unsigned char)text[length - 1] & 0xC0) == 0x80) length--;
            if (length && (unsigned char)text[length - 1] >= 0xC0) length--;
            text[length] = 0;
        }
    }
    free(message->text);
    message->text = strdup(text);
    return message->text != NULL;
}

/* Messages of a chat are news when they are later than this: dismissed ones
 * and those from before the chat was ticked stay away. */
static long news_since(int64_t chat_id)
{
    long since = seen_date;
    for (int i = 0; i < saved_count; i++)
        if (saved[i].id == chat_id && saved[i].since > since) since = saved[i].since;
    return since;
}

/* Adds or updates a message of a selected chat. Returns 1 when it is new. */
static int store_message(const cJSON *data)
{
    int64_t chat_id = int_at(data, "chat_id"), id = int_at(data, "id");
    const cJSON *sender = child(data, "sender_id");
    const struct chat *chat = model_chat(chat_id);
    struct message fresh = {0}, *existing = find_message(chat_id, id);
    int index;
    if (!chat || chat->mode == MODE_OFF || !id) return 0;
    if ((long)int_at(data, "date") <= news_since(chat_id)) return 0;
    /* What the owner writes elsewhere is not for the frame; a note to
     * oneself (Saved Messages) is. */
    if (cJSON_IsTrue(child(data, "is_outgoing")) && chat_id != my_id) return 0;
    if (existing) {
        read_content(existing, child(data, "content"));
        return 0;
    }
    fresh.chat_id = chat_id;
    fresh.id = id;
    fresh.date = (long)int_at(data, "date");
    fresh.sender_id = is_type(sender, "messageSenderUser") ? int_at(sender, "user_id")
                                                             : int_at(sender, "chat_id");
    if (!read_content(&fresh, child(data, "content")) ||
        (chat->mode == MODE_PHOTOS && fresh.kind != KIND_PHOTO)) {
        free_message(&fresh);
        return 0;
    }
    if (message_count == MAX_MESSAGES) {
        /* Full: the oldest one goes, unless the new one is older still. */
        if (!newer(&fresh, &messages[message_count - 1])) { free_message(&fresh); return 0; }
        remove_message_at(message_count - 1);
    }
    for (index = 0; index < message_count && newer(&messages[index], &fresh); index++) {}
    memmove(&messages[index + 1], &messages[index],
            (size_t)(message_count - index) * sizeof messages[0]);
    messages[index] = fresh;
    message_count++;
    return 1;
}

int model_visible(struct message **out, int max)
{
    int count = 0;
    for (int i = message_count - 1; i >= 0 && count < max; i--) {
        const struct chat *chat = model_chat(messages[i].chat_id);
        if (!chat || chat->mode == MODE_OFF) continue;
        if (chat->mode == MODE_PHOTOS && messages[i].kind != KIND_PHOTO) continue;
        out[count++] = &messages[i];
    }
    return count;
}

void model_dismiss(void)
{
    /* Up to the newest message shown, by Telegram's clock: the Kindle's own
     * may be off, and messages of that gap would be lost. */
    if (message_count) seen_date = messages[0].date;
    else return;
    save_seen();
    for (int i = 0; i < message_count; i++) free_message(&messages[i]);
    message_count = 0;
    app.dirty = 1;
}

static void request_history(int64_t chat_id, int64_t from_message_id, int round)
{
    cJSON *request = cJSON_CreateObject();
    char extra[64];
    snprintf(extra, sizeof extra, "history:%lld:%d", (long long)chat_id, round);
    cJSON_AddStringToObject(request, "@type", "getChatHistory");
    cJSON_AddNumberToObject(request, "chat_id", (double)chat_id);
    cJSON_AddNumberToObject(request, "from_message_id", (double)from_message_id);
    cJSON_AddNumberToObject(request, "offset", 0);
    cJSON_AddNumberToObject(request, "limit", 50);
    cJSON_AddBoolToObject(request, "only_local", 0);
    cJSON_AddStringToObject(request, "@extra", extra);
    send_object(request);
}

void model_set_mode(struct chat *chat, int mode)
{
    /* Chats unticked since the start, with the time they were ticked at: a
     * tap too many on a name must not cost the messages that wait there. */
    static struct selection unticked[32];
    static int unticked_count;
    int was = chat->mode, index = -1;
    chat->mode = mode;
    for (int i = 0; i < saved_count; i++)
        if (saved[i].id == chat->id) index = i;
    if (mode == MODE_OFF) {
        if (index >= 0) {
            unticked[unticked_count++ % 32] = saved[index];
            saved[index] = saved[--saved_count];
        }
        for (int i = message_count - 1; i >= 0; i--)
            if (messages[i].chat_id == chat->id) remove_message_at(i);
    } else {
        if (index < 0 && saved_count < MAX_CHATS) { index = saved_count++; saved[index].id = 0; }
        if (index >= 0) {
            if (saved[index].id != chat->id) {
                saved[index].since = (long)time(NULL);
                for (int i = 0; i < unticked_count && i < 32; i++)
                    if (unticked[i].id == chat->id) saved[index].since = unticked[i].since;
            }
            saved[index].id = chat->id;
            saved[index].mode = mode;
        }
        /* More of the chat is wanted than before: fetch what is missing. */
        if (was == MODE_OFF || (was == MODE_PHOTOS && mode == MODE_ALL)) request_history(chat->id, 0, 0);
    }
    save_config();
    app.dirty = 1;
}

void model_request_photo(struct message *message)
{
    cJSON *request;
    if (message->requested || message->path || !message->file_id) return;
    if (message->failed && message->retries >= 3) return;      /* it stays "cannot be shown" */
    message->failed = 0;
    message->requested = 1;
    request = cJSON_CreateObject();
    cJSON_AddStringToObject(request, "@type", "downloadFile");
    cJSON_AddNumberToObject(request, "file_id", message->file_id);
    cJSON_AddNumberToObject(request, "priority", 16);
    send_object(request);
}

void model_check_password(const char *password)
{
    cJSON *request = cJSON_CreateObject();
    cJSON_AddStringToObject(request, "@type", "checkAuthenticationPassword");
    cJSON_AddStringToObject(request, "password", password);
    send_object(request);
}

void model_log_out(void)
{
    char path[512];
    td_request("{\"@type\":\"logOut\"}");
    /* Another account has other chats: forget the selection. */
    saved_count = 0;
    remove(state_path("chats", path, sizeof path));
    app.auth = AUTH_LOGGING_OUT;
    app.dirty = 1;
}

int model_telegram_enabled(void)
{
    char path[512];
    FILE *file = fopen(state_path("telegram", path, sizeof path), "r");
    int value = '1';
    if (file) { value = fgetc(file); fclose(file); }
    return value != '0';
}

void model_set_telegram(int enabled)
{
    char path[512];
    FILE *file = fopen(state_path("telegram", path, sizeof path), "w");
    if (!file) return;
    fprintf(file, "%d\n", enabled ? 1 : 0);
    fclose(file);
}

void model_reset(void)
{
    for (int i = 0; i < message_count; i++) free_message(&messages[i]);
    message_count = chat_count = user_count = 0;
    app.login_link[0] = app.connection[0] = app.password_hint[0] = 0;
    app.auth = AUTH_STARTING;
    app.dirty = 1;
}

/* ---- TDLib updates ---------------------------------------------------- */

static void set_positions(struct chat *chat, const cJSON *positions)
{
    const cJSON *position;
    cJSON_ArrayForEach(position, positions)
        if (is_type(child(position, "list"), "chatListMain"))
            chat->order = int_at(position, "order");
}

static void send_parameters(void)
{
    cJSON *request = cJSON_CreateObject();
    const char *api_id = getenv("TG_API_ID"), *api_hash = getenv("TG_API_HASH");
    const char *db_dir = getenv("TG_DB_DIR");
    cJSON_AddStringToObject(request, "@type", "setTdlibParameters");
    cJSON_AddStringToObject(request, "database_directory", db_dir && *db_dir ? db_dir : "tdlib-db");
    /* Downloaded photos go to RAM (TG_FILES_DIR), not to the small flash. */
    if (getenv("TG_FILES_DIR") && *getenv("TG_FILES_DIR"))
        cJSON_AddStringToObject(request, "files_directory", getenv("TG_FILES_DIR"));
    /* No SQLite databases: they hold every message of the account and grew
     * by 5 MB a day on /var/local (62 MB). Only the session (td.binlog) is
     * kept; chats and messages are loaded from the server after each start. */
    cJSON_AddBoolToObject(request, "use_file_database", 0);
    cJSON_AddBoolToObject(request, "use_chat_info_database", 0);
    cJSON_AddBoolToObject(request, "use_message_database", 0);
    cJSON_AddNumberToObject(request, "api_id", api_id ? atoi(api_id) : 0);
    cJSON_AddStringToObject(request, "api_hash", api_hash ? api_hash : "");
    cJSON_AddStringToObject(request, "system_language_code", "de");
    cJSON_AddStringToObject(request, "device_model", "Kindle Paperwhite 2");
    cJSON_AddStringToObject(request, "system_version", "Linux");
    cJSON_AddStringToObject(request, "application_version", "0.1");
    send_object(request);
}

static void load_more_chats(void)
{
    td_request("{\"@type\":\"loadChats\",\"chat_list\":{\"@type\":\"chatListMain\"},"
               "\"limit\":50,\"@extra\":\"loadChats\"}");
}

static void handle_authorization(const cJSON *state)
{
    const char *type = string_at(state, "@type");
    if (!strcmp(type, "authorizationStateWaitTdlibParameters")) {
        send_parameters();
    } else if (!strcmp(type, "authorizationStateWaitPhoneNumber")) {
        td_request("{\"@type\":\"requestQrCodeAuthentication\",\"other_user_ids\":[]}");
    } else if (!strcmp(type, "authorizationStateWaitOtherDeviceConfirmation")) {
        snprintf(app.login_link, sizeof app.login_link, "%s", string_at(state, "link"));
        app.auth = AUTH_QR;
    } else if (!strcmp(type, "authorizationStateWaitPassword")) {
        copy_line(app.password_hint, sizeof app.password_hint, string_at(state, "password_hint"));
        app.auth = AUTH_PASSWORD;
    } else if (!strcmp(type, "authorizationStateReady")) {
        app.auth = AUTH_READY;
        /* Selected chats may sit far down the list: ask for them by id. */
        for (int i = 0; i < saved_count; i++) {
            cJSON *request = cJSON_CreateObject();
            cJSON_AddStringToObject(request, "@type", "getChat");
            cJSON_AddNumberToObject(request, "chat_id", (double)saved[i].id);
            send_object(request);
            if (find_chat(saved[i].id, 0)) request_history(saved[i].id, 0, 0);
        }
        load_more_chats();
    } else if (!strcmp(type, "authorizationStateLoggingOut")) {
        app.auth = AUTH_LOGGING_OUT;
    } else if (!strcmp(type, "authorizationStateClosed")) {
        app.auth = AUTH_CLOSED;
    }
    app.dirty = 1;
}

static void handle_history(const cJSON *response, const char *extra)
{
    long long chat_id = 0;
    int round = 0, received = 0;
    long earliest = 0;
    int64_t oldest = 0;
    const cJSON *item;
    if (sscanf(extra, "history:%lld:%d", &chat_id, &round) != 2) return;
    cJSON_ArrayForEach(item, child(response, "messages")) {
        int64_t id = int_at(item, "id");
        long date = (long)int_at(item, "date");
        store_message(item);
        if (!oldest || id < oldest) oldest = id;
        if (!earliest || date < earliest) earliest = date;
        received++;
    }
    /* Go on while the batch reaches back only into news. */
    if (received > 0 && earliest > news_since(chat_id) && round + 1 < HISTORY_ROUNDS)
        request_history(chat_id, oldest, round + 1);
    app.dirty = 1;
}

void model_handle(const char *json)
{
    cJSON *update = cJSON_Parse(json);
    const char *type = string_at(update, "@type"), *extra = string_at(update, "@extra");
    struct chat *chat;
    if (!update) return;
    if (!strcmp(type, "updateAuthorizationState")) {
        handle_authorization(child(update, "authorization_state"));
    } else if (!strcmp(type, "updateNewChat")) {
        const cJSON *data = child(update, "chat");
        if ((chat = find_chat(int_at(data, "id"), 1))) {
            copy_line(chat->title, sizeof chat->title, string_at(data, "title"));
            set_positions(chat, child(data, "positions"));
            if (chat->mode != MODE_OFF && app.auth == AUTH_READY) request_history(chat->id, 0, 0);
            app.dirty = 1;
        }
    } else if (!strcmp(type, "updateChatTitle")) {
        if ((chat = find_chat(int_at(update, "chat_id"), 0))) {
            copy_line(chat->title, sizeof chat->title, string_at(update, "title"));
            app.dirty = 1;
        }
    } else if (!strcmp(type, "updateChatLastMessage")) {
        if ((chat = find_chat(int_at(update, "chat_id"), 0)))
            set_positions(chat, child(update, "positions"));
    } else if (!strcmp(type, "updateChatPosition")) {
        const cJSON *position = child(update, "position");
        if ((chat = find_chat(int_at(update, "chat_id"), 0)) &&
            is_type(child(position, "list"), "chatListMain"))
            chat->order = int_at(position, "order");
    } else if (!strcmp(type, "updateOption")) {
        if (!strcmp(string_at(update, "name"), "my_id")) my_id = int_at(child(update, "value"), "value");
    } else if (!strcmp(type, "updateUser")) {
        set_user(child(update, "user"));
    } else if (!strcmp(type, "updateNewMessage")) {
        if (store_message(child(update, "message"))) app.new_message = app.dirty = 1;
    } else if (!strcmp(type, "updateMessageContent")) {
        struct message *message = find_message(int_at(update, "chat_id"), int_at(update, "message_id"));
        if (message && read_content(message, child(update, "new_content"))) app.dirty = 1;
    } else if (!strcmp(type, "updateDeleteMessages")) {
        const cJSON *id;
        if (cJSON_IsTrue(child(update, "is_permanent")))
            cJSON_ArrayForEach(id, child(update, "message_ids"))
                for (int i = message_count - 1; i >= 0; i--)
                    if (messages[i].chat_id == int_at(update, "chat_id") &&
                        messages[i].id == (int64_t)id->valuedouble) {
                        remove_message_at(i);
                        app.dirty = 1;
                    }
    } else if (!strcmp(type, "updateFile")) {
        const cJSON *file = child(update, "file"), *local = child(file, "local");
        int id = (int)int_at(file, "id");
        static int downloads;
        if (cJSON_IsTrue(child(local, "is_downloading_completed"))) {
            for (int i = 0; i < message_count; i++)
                if (messages[i].file_id == id && !messages[i].path) {
                    messages[i].path = strdup(string_at(local, "path"));
                    app.dirty = 1;
                }
            /* Keep the photo cache small: it lives in RAM. */
            if (++downloads % 20 == 0)
                td_request("{\"@type\":\"optimizeStorage\",\"size\":12000000,\"ttl\":604800,"
                           "\"count\":200,\"immunity_delay\":60,\"return_deleted_file_statistics\":false}");
        } else if (!cJSON_IsTrue(child(local, "is_downloading_active"))) {
            for (int i = 0; i < message_count; i++) {
                if (messages[i].file_id != id) continue;
                if (messages[i].path && !*string_at(local, "path")) {
                    /* The cache dropped a file: load it again when it is shown. */
                    free(messages[i].path);
                    messages[i].path = NULL;
                    messages[i].requested = 0;
                } else if (!messages[i].path && messages[i].requested) {
                    /* The download ended without the file: say so. */
                    messages[i].failed = 1;
                    messages[i].retries++;
                    messages[i].requested = 0;      /* asked for again when it is shown, three times at most */
                    app.dirty = 1;
                }
            }
        }
    } else if (!strcmp(type, "updateConnectionState")) {
        const char *state = string_at(child(update, "state"), "@type");
        int ready = !strcmp(state, "connectionStateReady");
        /* Back after an outage: updates of the gap may never come. */
        if (ready && *app.connection && app.auth == AUTH_READY)
            for (int i = 0; i < saved_count; i++)
                if (find_chat(saved[i].id, 0)) request_history(saved[i].id, 0, 0);
        snprintf(app.connection, sizeof app.connection, "%s", ready ? "" :
                 !strcmp(state, "connectionStateUpdating") ? T("Aktualisiere …") :
                 !strcmp(state, "connectionStateWaitingForNetwork") ? T("Kein Netz") : T("Verbinde …"));
        app.dirty = 1;
    } else if (!strcmp(type, "messages") && !strncmp(extra, "history:", 8)) {
        handle_history(update, extra);
    } else if (!strcmp(type, "ok") && !strcmp(extra, "loadChats")) {
        /* More chats may follow; an error 404 ends the list. */
        int missing = 0;
        for (int i = 0; i < saved_count; i++)
            if (!find_chat(saved[i].id, 0)) missing = 1;
        /* A ticked chat that no longer exists must not load the list for ever. */
        if (chat_count < CHATS_WANTED || (missing && chat_count < 400)) load_more_chats();
    } else if (!strcmp(type, "error")) {
        if (strcmp(extra, "loadChats") != 0)
            fprintf(stderr, "TDLib error %d: %s\n", (int)int_at(update, "code"),
                    string_at(update, "message"));
        if (app.auth == AUTH_PASSWORD) {
            snprintf(app.password_hint, sizeof app.password_hint, "Passwort war falsch");
            app.dirty = 1;
        }
    }
    cJSON_Delete(update);
}
