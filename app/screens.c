/* Screens of the message frame: drawing and what a tap does. */
#define _DEFAULT_SOURCE
#include "app.h"
#include "canvas.h"

#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "qrcodegen.h"

enum screen { SCR_MAIN, SCR_MENU, SCR_CHATS, SCR_WIFI, SCR_EDIT, SCR_CONFIRM_LOGOUT, SCR_LIGHT,
              SCR_TELEGRAM, SCR_CONFIRM_RESET, SCR_WELCOME, SCR_GUIDE, SCR_LANGUAGE, SCR_LOGIN, SCR_SPLASH,
              SCR_CONFIRM_REMOTE };
/* Steps of the first-start assistant; WIZARD_NONE once it is done. */
enum wizard { WIZARD_NONE, WIZARD_SPLASH, WIZARD_LANGUAGE, WIZARD_WELCOME, WIZARD_WIFI, WIZARD_TELEGRAM, WIZARD_CHATS, WIZARD_GUIDE };
enum edit { EDIT_PASSWORD, EDIT_WIFI_SSID, EDIT_WIFI_PASSWORD, EDIT_SEARCH };
enum action {
    ACT_NONE, ACT_MENU, ACT_BACK, ACT_OPEN_CHATS, ACT_OPEN_WIFI, ACT_ORIENTATION,
    ACT_LOGOUT_ASK, ACT_LOGOUT_YES, ACT_QUIT, ACT_CHAT, ACT_PAGE_PREVIOUS, ACT_PAGE_NEXT,
    ACT_BACKWARD, ACT_FORWARD, ACT_DISMISS, ACT_EDIT_SSID, ACT_EDIT_WIFI_PASSWORD, ACT_WIFI_CONNECT,
    ACT_KEY, ACT_SHIFT, ACT_SYMBOLS, ACT_BACKSPACE, ACT_SPACE, ACT_OK, ACT_CANCEL,
    ACT_LIGHT, ACT_OPEN_LIGHT, ACT_LIGHT_SET, ACT_LIGHT_STEP, ACT_LIGHT_SIGNAL, ACT_LIGHT_AUTO_OFF,
    ACT_OPEN_TELEGRAM, ACT_TELEGRAM_SET, ACT_RESET_ASK, ACT_RESET_YES, ACT_WIZARD_NEXT,
    ACT_OPEN_LANGUAGE, ACT_LANGUAGE_SET, ACT_WIFI_PICK, ACT_WIFI_SCAN, ACT_SHOW_LOGIN, ACT_WIZARD_BACK, ACT_SEARCH, ACT_SEARCH_CLEAR, ACT_TEXT_SIZE, ACT_MESSAGE_ORDER, ACT_SLEEP_CHECK, ACT_CHAT_MODE,
    ACT_ORIENTATION_SET, ACT_NOTICE_CLOSE, ACT_REMOTE, ACT_REMOTE_SET, ACT_REMOTE_YES
};
enum { MARGIN = 28, HEADER = 88, ROW = 96, FOOTER = 104, MAX_ZONES = 96, MAX_LINES = 400,
       IDLE_SETTINGS = 180 };

struct zone { int x, y, w, h, action, argument; };
struct line { const char *start; int length; };

static struct {
    enum screen screen;
    int urgent;                 /* draw at once (after a tap) */
    int flash;                  /* next draw is a full flashing refresh */
    double last_touch;
    /* frame */
    int message;                /* index in the pile of messages, in the chosen order */
    int page, pages;            /* pages of a long text */
    int had_messages;           /* the pile was not empty at the last draw */
    /* chat picker */
    int list_page, list_pages;
    /* editor */
    enum edit edit;
    char input[256];
    char search[64];    /* what the chat list is narrowed to */
    int shift, symbols;
    /* Wi-Fi */
    char wifi_ssid[64];
    int login_lost;             /* Telegram logged the frame out: tell it on the main page */
    int wifi_scan_unstamped;
    int wifi_with_password;     /* the running attempt used a typed password */
    int wifi_failed;            /* the password page is open again after a failure */
    double wifi_scan_started;   /* 0 = no scan asked for on this page yet */
    double wifi_apply_started;  /* 0 = no connection attempt under way */
    /* comics */
    int comic, comics;          /* shown page and their number, -1 = not counted yet */
    double comic_changed;       /* when the page was last turned, 0 = saved */
    /* front light */
    int signal_light;           /* the light is on because of new messages */
    int settings_light;         /* in the settings; the light is on for them */
    int light_before;           /* level when the settings opened */
    double light_off_at;        /* when a light switched on by hand goes out, 0 = never */
    /* asleep (power button) */
    int asleep;                 /* power button: picture frozen, taps do nothing */
    int sleep_light;            /* the level the light gets back on waking */
    int sleep_redraw;           /* draw the page once more although asleep */
    /* first start and reset */
    enum wizard wizard;
    int resetting;              /* the reset is under way: logging out, then wiping */
    int reset_logout_sent;
    double reset_started;       /* 0 = not timed yet */
} ui;

static struct zone zones[MAX_ZONES];
static int zone_count;
static double current_time;

int ui_urgent(void) { return ui.urgent; }

static void zone(int x, int y, int w, int h, int action, int argument)
{
    if (zone_count < MAX_ZONES)
        zones[zone_count++] = (struct zone){x, y, w, h, action, argument};
}

/* ---- small drawing helpers ------------------------------------------- */

static size_t utf8_back(const char *text, size_t length)
{
    if (!length) return 0;
    do length--; while (length > 0 && ((unsigned char)text[length] & 0xC0) == 0x80);
    return length;
}

/* One line, cut with an ellipsis when it is too wide. */
static void text_fit(const char *value, int x, int y, int w, int h, int size, int font, int align)
{
    char buffer[520];
    size_t length = strlen(value);
    if (length > 500) length = utf8_back(value, 500);
    memcpy(buffer, value, length);
    buffer[length] = 0;
    while (length > 0 && canvas_text_width(buffer, size, font) > w) {
        length = utf8_back(buffer, length);
        strcpy(buffer + length, "…");
    }
    canvas_text(buffer, x, y, w, h, size, font, align, 0);
}

static int line_width(const char *start, int length, int size, int font)
{
    char buffer[1024];
    if (length > (int)sizeof buffer - 1) length = (int)sizeof buffer - 1;
    memcpy(buffer, start, (size_t)length);
    buffer[length] = 0;
    return canvas_text_width(buffer, size, font);
}

/* Breaks text into lines of at most `width` pixels. Returns the line count. */
static int wrap(const char *text, int size, int font, int width, struct line *lines, int max)
{
    int count = 0;
    const char *cursor = text;
    while (*cursor && count < max) {
        const char *start = cursor, *end = cursor, *fit = cursor, *next;
        while (*end && *end != '\n') {
            /* Try to extend the line by one word. */
            const char *word_end = end;
            while (*word_end == ' ') word_end++;
            while (*word_end && *word_end != ' ' && *word_end != '\n') word_end++;
            if (line_width(start, (int)(word_end - start), size, font) > width) break;
            end = fit = word_end;
        }
        if (fit == start && *start && *start != '\n') {
            /* A single word wider than the line: cut it by characters. */
            const char *cut = start;
            while (*cut && *cut != '\n' && *cut != ' ') {
                const char *step = cut + 1;
                while (((unsigned char)*step & 0xC0) == 0x80) step++;
                if (step - start > 1 && line_width(start, (int)(step - start), size, font) > width)
                    break;
                cut = step;
            }
            fit = cut > start ? cut : start + 1;
        }
        lines[count].start = start;
        lines[count].length = (int)(fit - start);
        count++;
        next = fit;
        while (*next == ' ') next++;
        if (*next == '\n') next++;
        cursor = next;
    }
    return count;
}

static void draw_line(const struct line *line, int x, int y, int w, int h, int size, int font, int align)
{
    char buffer[1024];
    int length = line->length < (int)sizeof buffer - 1 ? line->length : (int)sizeof buffer - 1;
    memcpy(buffer, line->start, (size_t)length);
    buffer[length] = 0;
    canvas_text(buffer, x, y, w, h, size, font, align, 0);
}

static void button(const char *label, int x, int y, int w, int h, int dark, int action, int argument)
{
    if (dark) canvas_round_box(x, y, w, h, 12, 0, 1);
    else canvas_round_box(x, y, w, h, 12, 60, 0);
    {
        /* A label of another language may be longer: smaller letters, never cut ones. */
        int size = 32;
        while (size > 18 && canvas_text_width(label, size, FONT_SERIF) > w - 16) size -= 2;
        canvas_text(label, x + 8, y, w - 16, h, size, FONT_SERIF, ALIGN_CENTER, dark);
    }
    zone(x, y, w, h, action, argument);
}

/* Output of a shell command, first line, without the line break. */
static void command_line(const char *command, char *out, size_t size)
{
    FILE *pipe = popen(command, "r");
    out[0] = 0;
    if (!pipe) return;
    if (fgets(out, (int)size, pipe)) out[strcspn(out, "\r\n")] = 0;
    pclose(pipe);
}

/* Battery and Wi-Fi as the Kindle reports them; asked for at most every 30 s. */
static struct { double read_at; int battery; char network[80]; } device = {.read_at = -1000, .battery = -1};

static void device_read(int force)
{
    char battery[16];
    if (!force && current_time - device.read_at <= 30) return;
    command_line("lipc-get-prop com.lab126.powerd battLevel 2>/dev/null", battery, sizeof battery);
    command_line("[ \"$(lipc-get-prop com.lab126.wifid cmState 2>/dev/null)\" = CONNECTED ] && "
                 "wpa_cli -i wlan0 status 2>/dev/null | sed -n 's/^ssid=//p'", device.network,
                 sizeof device.network);
    device.battery = *battery ? atoi(battery) : -1;
    device.read_at = current_time;
}

/* Four rising bars; `level` of them are filled. */
static void signal_bars(int x, int bottom, int level)
{
    for (int i = 0; i < 4; i++) {
        int height = 8 + i * 6;
        canvas_fill(x + i * 9, bottom - height, 6, height, 0);
        if (i >= level) canvas_fill(x + i * 9 + 2, bottom - height + 2, 2, height - 4, 255);
    }
}

/* Battery and Wi-Fi at the right end of the title bar. */
static void status_icons(void)
{
    int w = canvas_width(), x = w - MARGIN - 33, middle = HEADER / 2;
    char percent[16];
    device_read(0);
    signal_bars(x, middle + 13, *device.network ? 4 : 0);
    if (device.battery < 0) return;
    snprintf(percent, sizeof percent, "%d %%", device.battery);
    x -= 24 + canvas_text_width(percent, 22, FONT_SANS);
    canvas_text(percent, x, 0, 200, HEADER, 22, FONT_SANS, ALIGN_LEFT, 0);
    x -= 52;
    canvas_round_box(x, middle - 11, 40, 22, 4, 0, 0);
    canvas_fill(x + 40, middle - 5, 4, 10, 0);
    canvas_fill(x + 4, middle - 7, 32 * (device.battery > 100 ? 100 : device.battery) / 100, 14, 0);
}

/* Title bar. With `back` it has a "back" key at the left, the title in the
 * middle and the status at the right; without, the title stands alone. */
static void header(const char *title, int back)
{
    int w = canvas_width();
    if (back) {
        const char *label = T("Zurück");
        int side = MARGIN + 34 + canvas_text_width(label, 28, FONT_SANS) + 30;
        if (side < 230) side = 230;
        text_fit(title, side, 0, w - 2 * side, HEADER, 38, FONT_SERIF, ALIGN_CENTER);
        if (ui.screen != SCR_EDIT) status_icons();
        canvas_segment(MARGIN + 18, HEADER / 2 - 14, MARGIN + 4, HEADER / 2, 4, 0);
        canvas_segment(MARGIN + 4, HEADER / 2, MARGIN + 18, HEADER / 2 + 14, 4, 0);
        canvas_text(label, MARGIN + 34, 0, side, HEADER, 28, FONT_SANS, ALIGN_LEFT, 0);
        zone(0, 0, side, HEADER, ui.wizard ? ACT_WIZARD_BACK : ACT_BACK, 0);
    } else {
        text_fit(title, MARGIN, 0, w - 2 * MARGIN, HEADER, 42, FONT_SERIF, ALIGN_LEFT);
        if (*app.connection)
            canvas_text(app.connection, MARGIN, 0, w - 2 * MARGIN, HEADER, 26, FONT_SANS, ALIGN_RIGHT, 0);
    }
    canvas_fill(0, HEADER - 1, w, 1, 0);
}

/* "Back" for the pages of the assistant that have no title bar. */
static void wizard_back(void)
{
    const char *label = T("Zurück");
    canvas_segment(MARGIN + 18, HEADER / 2 - 14, MARGIN + 4, HEADER / 2, 4, 0);
    canvas_segment(MARGIN + 4, HEADER / 2, MARGIN + 18, HEADER / 2 + 14, 4, 0);
    canvas_text(label, MARGIN + 34, 0, 300, HEADER, 28, FONT_SANS, ALIGN_LEFT, 0);
    zone(0, 0, MARGIN + 34 + canvas_text_width(label, 28, FONT_SANS) + 40, HEADER, ACT_WIZARD_BACK, 0);
}

/* A heading in the largest size up to `size` at which it fits the width. */
static void heading_fit(const char *text, int x, int y, int w, int h, int size, int align)
{
    while (size > 30 && canvas_text_width(text, size, FONT_SERIF) > w) size -= 4;
    text_fit(text, x, y, w, h, size, FONT_SERIF, align);
}

/* The key that leads on, at the same place on every page of the assistant. */
static void wizard_forward(const char *label, int dark)
{
    button(label, canvas_width() - MARGIN - 300, canvas_height() - 104, 300, 80, dark, ACT_WIZARD_NEXT, 0);
}

/* Wrapped text; returns the height it took. */
static int paragraph(const char *text, int x, int y, int w, int size, int font, int align)
{
    static struct line lines[12];
    int count = wrap(text, size, font, w, lines, 12), line_height = size * 15 / 10;
    for (int i = 0; i < count; i++)
        draw_line(&lines[i], x, y + i * line_height, w, line_height, size, font, align);
    return count * line_height;
}

static void format_date(long date, char *out, size_t size)
{
    time_t stamp = (time_t)date, current = time(NULL);
    struct tm when, today, midnight;
    char clock[16];
    long days;
    localtime_r(&stamp, &when);
    localtime_r(&current, &today);
    midnight = today;
    midnight.tm_hour = midnight.tm_min = midnight.tm_sec = 0;
    days = stamp >= mktime(&midnight) ? 0 : (long)((mktime(&midnight) - stamp) / 86400) + 1;
    strftime(clock, sizeof clock, "%H:%M", &when);
    if (days == 0) snprintf(out, size, T("Heute %s"), clock);
    else if (days == 1) snprintf(out, size, T("Gestern %s"), clock);
    else {
        char day[24];
        strftime(day, sizeof day, when.tm_year == today.tm_year ? "%d.%m." : "%d.%m.%Y", &when);
        snprintf(out, size, "%s %s", day, clock);
    }
}

/* ---- frame: one message per page -------------------------------------- */

static struct message *shown[512];
static int shown_count;

static void draw_frame_footer(const struct message *message, int index)
{
    int w = canvas_width(), top = canvas_height() - FOOTER;
    const struct chat *chat = model_chat(message->chat_id);
    const char *sender = model_sender_name(message);
    char date[48], second[256], position[80];
    format_date(message->date, date, sizeof date);
    if (chat && strcmp(chat->title, sender) != 0)
        snprintf(second, sizeof second, "%s  ·  %s", chat->title, date);
    else snprintf(second, sizeof second, "%s", date);
    if (ui.pages > 1 && shown_count > 1) {
        char page[32];
        snprintf(page, sizeof page, T("Seite %d/%d"), ui.page + 1, ui.pages);
        snprintf(position, sizeof position, "%d/%d  ·  %s", index + 1, shown_count, page);
    } else if (ui.pages > 1) snprintf(position, sizeof position, T("Seite %d/%d"), ui.page + 1, ui.pages);
    else if (shown_count > 1) snprintf(position, sizeof position, "%d/%d", index + 1, shown_count);
    else position[0] = 0;
    canvas_fill(0, top, w, 1, 110);
    text_fit(sender, MARGIN, top + 12, w - 2 * MARGIN - 330, 44, 30, FONT_SERIF_BOLD, ALIGN_LEFT);
    text_fit(second, MARGIN, top + 54, w - 2 * MARGIN - 110, 36, 23, FONT_SANS, ALIGN_LEFT);
    canvas_text(position, w - MARGIN - 300, top + 12, 300, 44, 21, FONT_SANS, ALIGN_RIGHT, 0);
}

static void tab(const char *text, int right, int font)
{
    int w = canvas_width(), h = canvas_height(), text_w = canvas_text_width(text, 22, font);
    int x = right ? w - text_w - 36 : 0;
    canvas_fill(x, h - 44, text_w + 36, 44, 255);
    canvas_text(text, x + 18, h - 44, text_w + 4, 44, 22, font, ALIGN_LEFT, 0);
}

static void draw_photo_tabs(const struct message *message, int index)
{
    const struct chat *chat = model_chat(message->chat_id);
    const char *sender = model_sender_name(message);
    char date[48], label[320], position[32];
    format_date(message->date, date, sizeof date);
    if (chat && strcmp(chat->title, sender) != 0)
        snprintf(label, sizeof label, "%s  ·  %s  ·  %s", sender, chat->title, date);
    else snprintf(label, sizeof label, "%s  ·  %s", sender, date);
    tab(label, 0, FONT_SANS);
    if (shown_count > 1) {
        snprintf(position, sizeof position, "%d/%d", index + 1, shown_count);
        tab(position, 1, FONT_SANS);
    }
}

static int setting(const char *name, int fallback);

static void draw_text_page(const struct message *message, int top, int bottom)
{
    /* Never smaller than the chosen size (settings, file text-size): a long
     * text gets more pages, not smaller letters. */
    static const int sizes[] = {84, 72, 64, 54, 46};
    static const int smallest[] = {46, 54, 64};
    int chosen = setting("text-size", 1), least = smallest[chosen < 0 || chosen > 2 ? 1 : chosen];
    static struct line lines[MAX_LINES];
    /* The cross sits in the top right corner: text starts below it. */
    enum { ABOVE = 84, BELOW = 40 };
    int w = canvas_width(), side = 64, width = w - 2 * side, height = bottom - top - ABOVE - BELOW;
    int size = 36, count = 0, line_height = 0, per_page;
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
        size = sizes[i];
        line_height = size * 13 / 10;
        count = wrap(message->text, size, FONT_SERIF, width, lines, MAX_LINES);
        if (count * line_height <= height || size <= least) break;
    }
    {
        /* A message of emoji only, up to three of them, is shown huge. */
        const unsigned char *byte = (const unsigned char *)message->text;
        size_t length = strlen(message->text);
        int plain = 0;
        for (size_t i = 0; i < length && !plain;) {
            /* Pictographs and their joiners; letters of any script are text. */
            unsigned code = byte[i];
            int more = code >= 0xF0 ? 3 : code >= 0xE0 ? 2 : code >= 0xC0 ? 1 : 0;
            code &= more == 3 ? 0x07 : more == 2 ? 0x0F : more == 1 ? 0x1F : 0x7F;
            for (i++; more > 0 && i < length; more--, i++) code = code << 6 | (byte[i] & 0x3F);
            plain = !((code >= 0x1F000 && code <= 0x1FAFF) || (code >= 0x2300 && code <= 0x23FF) || (code >= 0x2600 && code <= 0x27BF) ||
                      (code >= 0x2B00 && code <= 0x2BFF) || code == 0xFE0F || code == 0x200D);
        }
        static struct line probe[4];    /* its own lines: the layout above stays intact */
        if (length && length <= 16 && !plain && wrap(message->text, 240, FONT_SERIF, width, probe, 4) == 1) {
            size = 240;
            line_height = size * 13 / 10;
            count = wrap(message->text, size, FONT_SERIF, width, lines, MAX_LINES);
        }
    }
    per_page = height / line_height;
    if (per_page < 1) per_page = 1;
    ui.pages = (count + per_page - 1) / per_page;
    if (ui.pages < 1) ui.pages = 1;
    if (ui.page >= ui.pages) ui.page = ui.pages - 1;
    {
        int first = ui.page * per_page, on_page = count - first < per_page ? count - first : per_page;
        /* A page of its own is centred; continuation pages start at the top. */
        int block = on_page * line_height, y = top + ABOVE;
        /* Centred on the whole page where that keeps clear of the cross. */
        if (ui.pages == 1) {
            y = top + (bottom - top - block) / 2;
            if (y < top + ABOVE) y = top + ABOVE;
        }
        int align = ui.pages == 1 && count <= 3 ? ALIGN_CENTER : ALIGN_LEFT;
        for (int i = 0; i < on_page; i++, y += line_height)
            draw_line(&lines[first + i], side, y, width, line_height, size, FONT_SERIF, align);
    }
}

static const char *local_file(const char *path, char *buffer, size_t size)
{
    /* Host previews read the photos from a directory of their own. */
    const char *directory = getenv("KT_FILES_DIR"), *name = strrchr(path, '/');
    if (!directory || !*directory) return path;
    snprintf(buffer, size, "%s/%s", directory, name ? name + 1 : path);
    return buffer;
}

static void draw_photo_page(struct message *message, int top, int bottom)
{
    static struct line lines[8];
    int w = canvas_width(), caption_size = 34, caption_line = 44, caption_lines = 0, caption_h = 0;
    int image_w = 0, image_h = 0, box_h, image_bottom = 0, caption_cut = 0;
    const unsigned char *pixels = NULL;
    char buffer[600];
    ui.pages = 1;
    ui.page = 0;
    if (*message->text) {
        caption_lines = wrap(message->text, caption_size, FONT_SERIF, w - 2 * 48, lines, 5);
        if (caption_lines > 4) { caption_lines = 4; caption_cut = 1; }
        caption_h = caption_lines * caption_line + 28;
    }
    box_h = bottom - top - caption_h;
    if (message->path) pixels = image_load(local_file(message->path, buffer, sizeof buffer), &image_w, &image_h);
    if (pixels) {
        static int last_file;
        int draw_w = w, draw_h = (int)((long)image_h * w / image_w);
        int crop_x = 0, crop_y = 0, crop_w = image_w, crop_h = image_h;
        if (draw_h > box_h) { draw_h = box_h; draw_w = (int)((long)image_w * box_h / image_h); }
        /* A photo of nearly the box's shape fills it; up to an eighth is cut off. */
        if (draw_w < w && draw_w >= w - w / 8) {
            crop_h = (int)((long)image_w * box_h / w);
            crop_y = (image_h - crop_h) / 2;
            draw_w = w;
        } else if (draw_h < box_h && draw_h >= box_h - box_h / 8) {
            crop_w = (int)((long)image_h * w / box_h);
            crop_x = (image_w - crop_w) / 2;
            draw_h = box_h;
        }
        /* With a caption the photo sits at the top and the text follows it. */
        image_bottom = top + (caption_lines ? 0 : (box_h - draw_h) / 2) + draw_h;
        canvas_image_part(pixels + (size_t)crop_y * image_w + crop_x, image_w, crop_w, crop_h,
                          (w - draw_w) / 2, image_bottom - draw_h, draw_w, draw_h, 1);
        if (last_file != message->file_id) { last_file = message->file_id; ui.flash = 1; }
    } else {
        model_request_photo(message);
        canvas_text(message->path || message->failed ? T("Foto kann nicht angezeigt werden") : T("Foto wird geladen …"),
                    0, top, w, box_h, 30, FONT_SANS, ALIGN_CENTER, 0);
    }
    for (int i = 0; i < caption_lines; i++)
        draw_line(&lines[i], 48, (image_bottom ? image_bottom : bottom - caption_h) + 22 + i * caption_line,
                  w - 2 * 48, caption_line, caption_size, FONT_SERIF, ALIGN_LEFT);
    if (caption_cut)
        canvas_text("…", w - 48, (image_bottom ? image_bottom : bottom - caption_h) + 22 + 3 * caption_line, 40,
                    caption_line, caption_size, FONT_SERIF, ALIGN_LEFT, 0);
}

/* ---- comics ----------------------------------------------------------- */

/* Comics are numbered files 0000.png, 0001.png, … made by tools/extract-comics. */
static const char *comic_path(int index, char *buffer, size_t size)
{
    const char *directory = getenv("KT_COMICS_DIR");
    snprintf(buffer, size, "%s/%04d.png", directory && *directory ? directory : "comics", index);
    return buffer;
}

static int comic_count(void)
{
    char buffer[600];
    int low = 0, high = 1;
    /* The files are numbered without gaps: find the first missing one. */
    if (access(comic_path(0, buffer, sizeof buffer), R_OK) != 0) return 0;
    while (high < 100000 && access(comic_path(high, buffer, sizeof buffer), R_OK) == 0) { low = high; high *= 2; }
    while (high - low > 1) {
        int middle = (low + high) / 2;
        if (access(comic_path(middle, buffer, sizeof buffer), R_OK) == 0) low = middle;
        else high = middle;
    }
    return low + 1;
}

static void read_first_line(const char *name, char *out, size_t size);
static void save_line(const char *name, const char *value);
static int light_now(void);
static void light_set(int level);
static int light_chosen(void);

static void draw_comic(void)
{
    int w = canvas_width(), h = canvas_height(), image_w = 0, image_h = 0;
    char buffer[600];
    const unsigned char *pixels = NULL;
    if (ui.comics < 0) {
        char value[16];
        ui.comics = comic_count();
        read_first_line("comic", value, sizeof value);
        ui.comic = atoi(value);
        if (ui.comic < 0 || ui.comic >= ui.comics) ui.comic = 0;
    }
    if (ui.comics) pixels = image_load(comic_path(ui.comic, buffer, sizeof buffer), &image_w, &image_h);
    if (pixels) {
        int draw_w = image_w, draw_h = image_h;
        if (draw_w > w) { draw_h = (int)((long)draw_h * w / draw_w); draw_w = w; }
        if (draw_h > h) { draw_w = (int)((long)draw_w * h / draw_h); draw_h = h; }
        canvas_image(pixels, image_w, image_h, (w - draw_w) / 2, (h - draw_h) / 2, draw_w, draw_h);
    } else if (!model_selected_count()) {
        header("Telegram", 0);
        canvas_text(T("Noch keine Chats ausgewählt"), 0, h / 2 - 120, w, 60, 36, FONT_SERIF, ALIGN_CENTER, 0);
        button(T("Chats auswählen"), w / 2 - 190, h / 2 - 20, 380, 84, 1, ACT_OPEN_CHATS, 0);
    } else {
        canvas_text(T("Noch keine Nachrichten"), 0, 0, w, h, 36, FONT_SERIF, ALIGN_CENTER, 0);
    }
}

/* ---- main screen: the pile of messages, else the comics ---------------- */

/* The light tells across the room that there is news. */
static const char *signal_path(void)
{
    const char *path = getenv("KT_SIGNAL");
    return path && *path ? path : "/var/run/kindle-telegram-signal";
}

/* The mark lies in RAM: after a restart of the app the cross still knows
 * that the light is on for the messages and not by hand. */
static void signal_mark(int on)
{
    FILE *file;
    ui.signal_light = on;
    if (!on) remove(signal_path());
    else if ((file = fopen(signal_path(), "w"))) fclose(file);
}

static void signal_light(void)
{
    if (!setting("light-signal", 1)) return;
    if (light_now() != 0) {
        /* Lit already: it must not go out by itself while messages wait. */
        if (ui.settings_light && ui.light_before == 0) ui.light_before = -1, signal_mark(1);
        else if (ui.light_off_at) ui.light_off_at = 0, signal_mark(1);
        return;
    }
    light_set(light_chosen());
    signal_mark(1);
    ui.light_off_at = 0;
}

/* The pile in the chosen order (file message-order: 0 = newest first, the
 * default, 1 = oldest first). Newest first, a message that arrives while an
 * older one is read goes on top without moving the reader; at the top it is
 * shown at once. */
static void pile_load(void)
{
    int before = shown_count;
    shown_count = model_visible(shown, (int)(sizeof shown / sizeof shown[0]));
    if (setting("message-order", 0) == 1) return;
    for (int i = 0, j = shown_count - 1; i < j; i++, j--) {
        struct message *swap = shown[i];
        shown[i] = shown[j];
        shown[j] = swap;
    }
    if (before > 0 && shown_count > before) {
        if (ui.message > 0) ui.message += shown_count - before;
        else ui.page = 0;
    }
}

static void draw_main(void)
{
    int w = canvas_width(), h = canvas_height(), top = h / 6;
    pile_load();
    /* The lower part turns pages, the top band holds the hidden controls. */
    zone(0, top, w / 2, h - top, ACT_BACKWARD, 0);
    zone(w / 2, top, w - w / 2, h - top, ACT_FORWARD, 0);
    zone(0, 0, w / 3, top, ACT_MENU, 0);
    zone(w / 3, 0, w / 3, top, ACT_LIGHT, 0);
    if (shown_count && !ui.had_messages) {
        /* News: start at the top of the pile. */
        ui.message = ui.page = 0;
        ui.flash = 1;
        signal_light();
    }
    if (!shown_count && ui.had_messages && ui.signal_light) {
        /* The pile emptied without the cross (chat unticked, message
         * deleted by its sender, logged out): the signal has nothing to say. */
        light_set(0);
        signal_mark(0);
    }
    ui.had_messages = shown_count > 0;
    if (!shown_count && ui.login_lost) {
        /* Telegram ended the session (from the phone, or after months
         * offline): without this page the frame would only fall silent. */
        zone_count = 0;
        zone(0, 0, w / 3, top, ACT_MENU, 0);
        heading_fit(T("Telegram ist abgemeldet"), MARGIN, h / 2 - 190, w - 2 * MARGIN, 80, 52, ALIGN_CENTER);
        paragraph(T("Der Rahmen zeigt keine Nachrichten mehr, bis du ihn wieder anmeldest."), w / 2 - 330,
                  h / 2 - 90, 660, 30, FONT_SANS, ALIGN_CENTER);
        button(T("Anmelden"), w / 2 - 150, h / 2 + 40, 300, 80, 1, ACT_SHOW_LOGIN, 0);
        canvas_segment(w - 62, 34, w - 34, 62, 4, 0);
        canvas_segment(w - 62, 62, w - 34, 34, 4, 0);
        zone(w - w / 3, 0, w / 3, top, ACT_NOTICE_CLOSE, 0);
        return;
    }
    if (!shown_count) {
        if (app.auth == AUTH_READY || ui.comics != 0) draw_comic();
        return;
    }
    if (ui.message >= shown_count) ui.message = shown_count - 1;
    for (int i = ui.message + 1; i <= ui.message + 2 && i < shown_count; i++)
        if (shown[i]->kind == KIND_PHOTO) model_request_photo(shown[i]);
    if (shown[ui.message]->kind == KIND_PHOTO) {
        /* A photo gets the whole screen; who and when sit on it as small tabs. */
        int captioned = *shown[ui.message]->text != 0;
        draw_photo_page(shown[ui.message], 0, captioned ? h - 52 : h);
        draw_photo_tabs(shown[ui.message], ui.message);
    } else {
        draw_text_page(shown[ui.message], 0, h - FOOTER);
        draw_frame_footer(shown[ui.message], ui.message);
    }
    if (ui.page >= ui.pages) ui.page = ui.pages - 1;
    /* The cross clears the pile. */
    canvas_fill(w - 76, 20, 56, 56, 255);
    canvas_segment(w - 62, 34, w - 34, 62, 4, 0);
    canvas_segment(w - 62, 62, w - 34, 34, 4, 0);
    zone(w - w / 3, 0, w / 3, top, ACT_DISMISS, 0);
}

static void dismiss(void)
{
    model_dismiss();
    shown_count = 0;
    ui.message = ui.page = 0;
    ui.flash = 1;
    if (ui.signal_light) light_set(0);
    signal_mark(0);
}

/* ---- login ------------------------------------------------------------ */

/* The frame works without Telegram: every page that waits for it offers that. */
/* The assistant can go on without Telegram. In the settings the login page
 * has "back" instead. */
static void without_telegram_button(void)
{
    if (ui.wizard)
        button(T("Ohne Telegram weiter"), canvas_width() - MARGIN - 380, canvas_height() - 104, 380, 80, 0,
               ACT_TELEGRAM_SET, 0);
}

static void draw_qr(void)
{
    static const char *const steps[] = {"Telegram am Handy öffnen", "Einstellungen  ›  Geräte",
                                        "„Desktopgerät verbinden“", "Diesen Code scannen"};
    uint8_t qr[qrcodegen_BUFFER_LEN_MAX], temporary[qrcodegen_BUFFER_LEN_MAX];
    int w = canvas_width(), h = canvas_height(), wide = w > h;
    int room = wide ? h - HEADER - 190 : w - 240, steps_x = wide ? MARGIN + room + 110 : MARGIN + 40;
    int steps_y = wide ? HEADER + 70 : HEADER + 40, qr_left = wide ? MARGIN + 40 : (w - room) / 2;
    int qr_top = wide ? HEADER + 50 : HEADER + 40 + 4 * 64 + 30;
    if (!wide && qr_top + room > h - 150) {    /* upright: keep clear of the key below */
        room = h - 150 - qr_top;
        qr_left = (w - room) / 2;
    }
    header(T("Mit Telegram verbinden"), 1);
    for (int i = 0; i < 4; i++) {
        char number[4];
        int y = steps_y + i * 64;
        snprintf(number, sizeof number, "%d", i + 1);
        canvas_round_box(steps_x, y + 6, 44, 44, 22, 0, 0);
        canvas_text(number, steps_x, y + 6, 44, 44, 24, FONT_SANS_BOLD, ALIGN_CENTER, 0);
        canvas_text(T(steps[i]), steps_x + 64, y, w - steps_x - 64 - MARGIN, 56, 30, FONT_SANS, ALIGN_LEFT, 0);
    }
    if (qrcodegen_encodeText(app.login_link, temporary, qr, qrcodegen_Ecc_MEDIUM, qrcodegen_VERSION_MIN,
                             qrcodegen_VERSION_MAX, qrcodegen_Mask_AUTO, true)) {
        int modules = qrcodegen_getSize(qr), scale = room / modules;
        for (int y = 0; y < modules; y++)
            for (int x = 0; x < modules; x++)
                if (qrcodegen_getModule(qr, x, y))
                    canvas_fill(qr_left + x * scale, qr_top + y * scale, scale, scale, 0);
    }
    if (wide)
        paragraph(T("Der Rahmen zeigt nur an. Er sendet nichts und markiert nichts als gelesen."), steps_x,
                  steps_y + 4 * 64 + 20, w - steps_x - MARGIN, 24, FONT_SANS, ALIGN_LEFT);
    without_telegram_button();
}

static void draw_status(const char *text)
{
    int w = canvas_width(), h = canvas_height();
    if (ui.resetting || app.quit) {
        canvas_text(text, 0, 0, w, h, 34, FONT_SERIF, ALIGN_CENTER, 0);
        return;
    }
    header("Telegram", 1);
    paragraph(text, MARGIN + 60, HEADER + (h - HEADER - FOOTER) / 2 - 50, w - 2 * MARGIN - 120, 32, FONT_SERIF,
              ALIGN_CENTER);
    without_telegram_button();
}

/* ---- keyboard --------------------------------------------------------- */

static const char *const keys_lower[3][11] = {
    {"q", "w", "e", "r", "t", "z", "u", "i", "o", "p", "ü"},
    {"a", "s", "d", "f", "g", "h", "j", "k", "l", "ö", "ä"},
    {"y", "x", "c", "v", "b", "n", "m", "ß", NULL}};
static const char *const keys_upper[3][11] = {
    {"Q", "W", "E", "R", "T", "Z", "U", "I", "O", "P", "Ü"},
    {"A", "S", "D", "F", "G", "H", "J", "K", "L", "Ö", "Ä"},
    {"Y", "X", "C", "V", "B", "N", "M", "ß", NULL}};
static const char *const keys_symbols[3][11] = {
    {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "-"},
    {"!", "@", "#", "$", "%", "&", "*", "(", ")", "_", "+"},
    {".", ",", "?", "/", ":", ";", "'", "\"", NULL}};
static const char *const keys_more[3][11] = {
    {"[", "]", "{", "}", "<", ">", "^", "~", "|", "\\", "="},
    {"€", "£", "§", "°", "`", "´", "«", "»", "…", "·", "¿"},
    {".", ",", "?", "/", ":", ";", "'", "\"", NULL}};

static const char *const (*key_rows(void))[11]
{
    return ui.symbols ? (ui.shift ? keys_more : keys_symbols) : (ui.shift ? keys_upper : keys_lower);
}

static void key(const char *label, int x, int y, int w, int h, int dark, int size, int action, int argument)
{
    canvas_round_box(x + 3, y + 3, w - 6, h - 6, 10, dark ? 0 : 60, dark);
    canvas_text(label, x, y, w, h, size, FONT_SANS, ALIGN_CENTER, dark);
    zone(x, y, w, h, action, argument);
}

static int keyboard_height(void)
{
    int key_h = canvas_height() / 10;
    if (key_h > 96) key_h = 96;
    return 4 * key_h + 12;
}

/* Whether OK would take the input as it stands: the key is dark only then. */
static int input_acceptable(void)
{
    size_t length = strlen(ui.input);
    if (ui.edit == EDIT_SEARCH) return 1;
    if (ui.edit == EDIT_WIFI_PASSWORD) return length >= 8 && length <= 63;
    if (ui.edit == EDIT_WIFI_SSID) return length > 0 && !strpbrk(ui.input, "\"\\");
    return length > 0;
}

static void draw_keyboard(void)
{
    int w = canvas_width(), h = canvas_height(), key_h = (keyboard_height() - 12) / 4;
    int key_w = (w - 12) / 11, left = (w - 11 * key_w) / 2, top = h - keyboard_height() + 6;
    const char *const (*rows)[11] = key_rows();
    for (int row = 0; row < 2; row++)
        for (int column = 0; column < 11; column++)
            key(rows[row][column], left + column * key_w, top + row * key_h, key_w, key_h, 0, 36,
                ACT_KEY, row * 16 + column);
    key(ui.symbols ? (ui.shift ? "1/2" : "2/2") : "⇧", left, top + 2 * key_h, key_w * 3 / 2, key_h,
        ui.shift && !ui.symbols, 32, ACT_SHIFT, 0);
    for (int column = 0; column < 8; column++)
        key(rows[2][column], left + key_w * 3 / 2 + column * key_w, top + 2 * key_h, key_w, key_h, 0, 36,
            ACT_KEY, 2 * 16 + column);
    key("⌫", left + key_w * 3 / 2 + 8 * key_w, top + 2 * key_h, 11 * key_w - key_w * 3 / 2 - 8 * key_w,
        key_h, 0, 36, ACT_BACKSPACE, 0);
    key(ui.symbols ? "abc" : "123", left, top + 3 * key_h, 2 * key_w, key_h, 0, 30, ACT_SYMBOLS, 0);
    key(T("Leerzeichen"), left + 2 * key_w, top + 3 * key_h, 6 * key_w, key_h, 0, 24, ACT_SPACE, 0);
    key("OK", left + 8 * key_w, top + 3 * key_h, 3 * key_w, key_h, input_acceptable(), 32, ACT_OK, 0);
}

static void draw_editor(void)
{
    static const char *const titles[] = {"Telegram-Passwort", "WLAN-Name", "WLAN-Passwort", "Chat suchen"};
    int w = canvas_width(), top = HEADER + 40, room = canvas_height() - keyboard_height() - HEADER;
    char shown_text[300];
    const char *hint = "";
    char title[160];
    if (ui.edit == EDIT_WIFI_PASSWORD) snprintf(title, sizeof title, T("Passwort für %s"), ui.wifi_ssid);
    else snprintf(title, sizeof title, "%s", T(titles[ui.edit]));
    /* "Back" always leads out: whoever does not know a password is not stuck. */
    header(title, 1);
    if (ui.edit != EDIT_PASSWORD) zones[zone_count - 1].action = ACT_CANCEL;
    else if (!ui.wizard) zones[zone_count - 1].action = ACT_OPEN_TELEGRAM;
    if (ui.edit == EDIT_PASSWORD) {
        hint = *app.password_hint ? app.password_hint : T("Passwort der zweistufigen Bestätigung");
        if (!strcmp(hint, "Passwort war falsch")) hint = T("Passwort war falsch, bitte noch einmal");
    } else if (ui.edit == EDIT_WIFI_PASSWORD)
        hint = ui.wifi_failed ? T("Keine Verbindung. Stimmt das Passwort?") : T("Mindestens 8 Zeichen");
    else if (ui.edit == EDIT_SEARCH) hint = T("Name oder ein Teil davon");
    if (room < 260) top = HEADER + 12;
    if (ui.edit == EDIT_PASSWORD && ui.wizard)
        button(T("Ohne Telegram weiter"), w - MARGIN - 360, top - 10, 360, 52, 0, ACT_TELEGRAM_SET, 0);
    canvas_text(T(hint), MARGIN, top, w - 2 * MARGIN, 40, 26, FONT_SANS, ALIGN_LEFT, 0);
    canvas_round_box(MARGIN, top + 48, w - 2 * MARGIN, 84, 12, 40, 0);
    snprintf(shown_text, sizeof shown_text, "%s", ui.input);
    /* Long input: keep the end visible. */
    {
        const char *start = shown_text;
        while (*start && canvas_text_width(start, 36, FONT_SANS) > w - 2 * MARGIN - 40) {
            start++;
            while (((unsigned char)*start & 0xC0) == 0x80) start++;
        }
        canvas_text(start, MARGIN + 20, top + 48, w - 2 * MARGIN - 40, 84, 36, FONT_SANS, ALIGN_LEFT, 0);
        canvas_fill(MARGIN + 24 + canvas_text_width(start, 36, FONT_SANS), top + 48 + 20, 3, 44, 0);
    }
    draw_keyboard();
}

/* ---- settings --------------------------------------------------------- */

/* ---- front light ------------------------------------------------------ */

static void read_first_line(const char *name, char *out, size_t size);
static void save_line(const char *name, const char *value);

enum { LIGHT_MAX = 24 };    /* powerd's levels are 0–24 */

static int light_now(void)
{
    char value[16] = "";
    int level = -1;
    const char *stand_in = getenv("KT_LIGHT");      /* tests: a file plays the lamp */
    FILE *pipe;
    /* Asleep the lamp is dark; the rest of the program sees the level it will have again. */
    if (ui.asleep) return ui.sleep_light;
    if (stand_in && *stand_in) {
        FILE *file = fopen(stand_in, "r");
        level = 0;
        if (file) {
            if (fgets(value, sizeof value, file)) level = atoi(value);
            fclose(file);
        }
        return level;
    }
    pipe = popen("lipc-get-prop com.lab126.powerd flIntensity 2>/dev/null", "r");
    if (pipe) {
        if (fgets(value, sizeof value, pipe)) level = atoi(value);
        pclose(pipe);
    }
    return level;
}

static void light_set(int level)
{
    char command[96];
    const char *stand_in = getenv("KT_LIGHT");
    if (ui.asleep) { ui.sleep_light = level; return; }
    if (stand_in && *stand_in) {
        FILE *file = fopen(stand_in, "w");
        if (file) { fprintf(file, "%d\n", level); fclose(file); }
        return;
    }
    snprintf(command, sizeof command, "lipc-set-prop -i com.lab126.powerd flIntensity %d", level);
    if (system(command) != 0) {}
}

/* The brightness chosen in the settings (1–24), kept in the file "light". */
static int light_level = -1;

static int light_chosen(void)
{
    if (light_level < 0) {
        char value[16];
        read_first_line("light", value, sizeof value);
        light_level = atoi(value);
        if (light_level < 1 || light_level > LIGHT_MAX) light_level = 10;
    }
    return light_level;
}

static void light_change(int step)
{
    char value[16];
    int level = light_chosen() + step;
    light_level = level < 1 ? 1 : level > LIGHT_MAX ? LIGHT_MAX : level;
    snprintf(value, sizeof value, "%d", light_level);
    save_line("light", value);
    light_set(light_level);
}

static void light_toggle(void)
{
    int level = light_now(), seconds;
    if (level < 0) return;
    signal_mark(0);
    ui.light_off_at = 0;
    if (level > 0) { light_set(0); return; }
    light_set(light_chosen());
    seconds = setting("light-off", 0);
    if (seconds > 0) ui.light_off_at = current_time + seconds;
}

/* A whole-number setting kept in a file of its own. */
static int setting(const char *name, int fallback)
{
    char value[16];
    read_first_line(name, value, sizeof value);
    return *value ? atoi(value) : fallback;
}

static void set_setting(const char *name, int value)
{
    char text[16];
    snprintf(text, sizeof text, "%d", value);
    save_line(name, text);
}

/* A row of keys of which one is chosen (drawn dark). */
static void choice(const char *const *labels, const int *values, int count, int chosen, int x, int y,
                   int w, int h, int action)
{
    int key_w = w / count;
    for (int i = 0; i < count; i++) {
        int dark = values[i] == chosen;
        if (dark) canvas_fill(x + i * key_w, y, key_w, h, 0);
        canvas_text(T(labels[i]), x + i * key_w, y, key_w, h, 28, FONT_SANS, ALIGN_CENTER, dark);
        if (i) canvas_fill(x + i * key_w, y, 2, h, 0);
        zone(x + i * key_w, y, key_w, h, action, values[i]);
    }
    canvas_fill(x, y, key_w * count, 2, 0);
    canvas_fill(x, y + h - 2, key_w * count, 2, 0);
    canvas_fill(x, y, 2, h, 0);
    canvas_fill(x + key_w * count - 2, y, 2, h, 0);
}

static void draw_light(void)
{
    static const char *const on_off[] = {"Aus", "An"};
    static const int on_off_values[] = {0, 1};
    static const char *const times[] = {"Nie", "30 s", "1 min", "5 min"};
    static const int time_values[] = {0, 30, 60, 300};
    enum { KEY = 110, CELL_H = 56, LINE = 96 };
    int w = canvas_width(), h = canvas_height(), level = light_chosen();
    int inner = w - 2 * MARGIN, cell = inner / LIGHT_MAX, x0 = (w - cell * LIGHT_MAX) / 2;
    int gap = (h - HEADER - (KEY + 24 + CELL_H + 2 * LINE)) / 3;
    int y;
    char value[16];
    if (gap > 48) gap = 48;
    if (gap < 8) gap = 8;
    y = HEADER + gap;
    header(T("Beleuchtung"), 1);
    /* Minus, the level, plus. The signs are drawn: the fonts' are too thin. */
    snprintf(value, sizeof value, "%d", level);
    canvas_text(value, 0, y, w, KEY, 92, FONT_SERIF, ALIGN_CENTER, 0);
    button("", MARGIN, y, KEY, KEY, 0, ACT_LIGHT_STEP, -1);
    button("", w - MARGIN - KEY, y, KEY, KEY, 0, ACT_LIGHT_STEP, 1);
    canvas_fill(MARGIN + KEY / 2 - 22, y + KEY / 2 - 3, 44, 6, 0);
    canvas_fill(w - MARGIN - KEY / 2 - 22, y + KEY / 2 - 3, 44, 6, 0);
    canvas_fill(w - MARGIN - KEY / 2 - 3, y + KEY / 2 - 22, 6, 44, 0);
    y += KEY + 24;
    /* One cell per level; a tap on a cell chooses that level. */
    for (int i = 0; i < LIGHT_MAX; i++) {
        canvas_fill(x0 + i * cell + 3, y, cell - 6, CELL_H, 0);
        if (i >= level) canvas_fill(x0 + i * cell + 5, y + 2, cell - 10, CELL_H - 4, 255);
        zone(x0 + i * cell, y - 12, cell, CELL_H + 24, ACT_LIGHT_SET, i + 1);
    }
    y += CELL_H + gap;
    canvas_fill(0, y - 1, w, 1, 110);
    text_fit(T("Bei neuer Nachricht einschalten"), MARGIN, y, inner - 320, LINE, 32, FONT_SERIF, ALIGN_LEFT);
    choice(on_off, on_off_values, 2, setting("light-signal", 1) != 0, w - MARGIN - 300, y + (LINE - 64) / 2, 300,
           64, ACT_LIGHT_SIGNAL);
    canvas_fill(0, y + LINE - 1, w, 1, 110);
    y += LINE;
    text_fit(T("Von selbst ausschalten"), MARGIN, y, inner - 540, LINE, 32, FONT_SERIF, ALIGN_LEFT);
    choice(times, time_values, 4, setting("light-off", 0), w - MARGIN - 520, y + (LINE - 64) / 2, 520, 64,
           ACT_LIGHT_AUTO_OFF);
    canvas_fill(0, y + LINE - 1, w, 1, 110);
}

/* A row of a settings page: name, current value, and an arrow. */
static void setting_row(int y, int row, const char *label, const char *value, int action)
{
    int w = canvas_width();
    canvas_text(label, MARGIN, y, w - 2 * MARGIN, row, 36, FONT_SERIF, ALIGN_LEFT, 0);
    if (value && *value) {
        int label_w = canvas_text_width(label, 36, FONT_SERIF);
        text_fit(value, MARGIN + label_w + 30, y, w - 2 * MARGIN - label_w - 70, row, 26, FONT_SANS,
                 ALIGN_RIGHT);
    }
    canvas_segment(w - MARGIN - 14, y + row / 2 - 12, w - MARGIN - 2, y + row / 2, 3, 0);
    canvas_segment(w - MARGIN - 2, y + row / 2, w - MARGIN - 14, y + row / 2 + 12, 3, 0);
    canvas_fill(0, y + row - 1, w, 1, 110);
    zone(0, y, w, row, action, 0);
}

/* The rows of the settings share the page's height. */
static int menu_row_height(void)
{
    int row = (canvas_height() - HEADER) / 6;
    return row > 110 ? 110 : row;
}

/* Remote maintenance has a row only on a frame that was given a server
 * to call (file remote-server, written when the frame is prepared). */
static int remote_configured(void)
{
    char path[512];
    return access(state_path("remote-server", path, sizeof path), R_OK) == 0;
}

/* The settings page itself has a row more with remote maintenance. */
static int main_row_height(void)
{
    return remote_configured() ? (canvas_height() - HEADER) / 7 : menu_row_height();
}

static void menu_row(int index, const char *label, const char *value, int action)
{
    int row = main_row_height();
    setting_row(HEADER + index * row, row, label, value, action);
}

/* What the frame shows from Telegram, in a few words. */
static const char *telegram_summary(char *out, size_t size)
{
    int count = model_selected_count();
    if (app.auth == AUTH_OFF) snprintf(out, size, "%s", T("aus"));
    else if (app.auth != AUTH_READY) snprintf(out, size, "%s", T("nicht angemeldet"));
    else if (count == 1) snprintf(out, size, "%s", T("1 Chat"));
    else if (count) snprintf(out, size, T("%d Chats"), count);
    else snprintf(out, size, "%s", T("Noch keine Chats ausgewählt"));
    return out;
}

static void draw_menu(void)
{
    /* The frame lies across; it can be turned upside down, nothing else. */
    char telegram[80], light[24];
    header(T("Einstellungen"), 1);
    device_read(0);
    menu_row(0, "Telegram", telegram_summary(telegram, sizeof telegram), ACT_OPEN_TELEGRAM);
    menu_row(1, T("WLAN"), *device.network ? device.network : T("nicht verbunden"), ACT_OPEN_WIFI);
    snprintf(light, sizeof light, T("Stufe %d"), light_chosen());
    menu_row(2, T("Beleuchtung"), light, ACT_OPEN_LIGHT);
    {
        static const char *const turns[] = {"normal", "gedreht"};
        static const int turn_values[] = {ORIENT_LANDSCAPE_FLIPPED, ORIENT_LANDSCAPE};
        int row = main_row_height(), y = HEADER + 3 * row, w = canvas_width();
        canvas_text(T("Ausrichtung"), MARGIN, y, w - 2 * MARGIN, row, 36, FONT_SERIF, ALIGN_LEFT, 0);
        canvas_fill(0, y + row - 1, w, 1, 110);
        zone(0, y, w, row, ACT_ORIENTATION, 0);
        choice(turns, turn_values, 2, canvas_orientation(), w - MARGIN - 300,
               y + (row - 64) / 2, 300, 64, ACT_ORIENTATION_SET);
    }
    menu_row(4, T("Sprache"), language_name(language_current()), ACT_OPEN_LANGUAGE);
    if (remote_configured()) {
        static const char *const on_off[] = {"Aus", "An"};
        static const int on_off_values[] = {0, 1};
        int row = main_row_height(), y = HEADER + 5 * row, w = canvas_width();
        text_fit(T("Fernwartung"), MARGIN, y, w - 2 * MARGIN - 320, row, 36, FONT_SERIF, ALIGN_LEFT);
        canvas_fill(0, y + row - 1, w, 1, 110);
        zone(0, y, w, row, ACT_REMOTE, 0);
        choice(on_off, on_off_values, 2, setting("remote", 0) != 0, w - MARGIN - 300, y + (row - 64) / 2, 300,
               64, ACT_REMOTE_SET);
        menu_row(6, T("Zurücksetzen"), "", ACT_RESET_ASK);
    } else menu_row(5, T("Zurücksetzen"), "", ACT_RESET_ASK);
}

/* Everything about Telegram on one page: the switch, and below it what
 * fits the state: the chats to show and logging out, or the way to log in. */
static void draw_telegram(void)
{
    static const char *const on_off[] = {"Aus", "An"};
    static const int on_off_values[] = {0, 1};
    int w = canvas_width(), inner = w - 2 * MARGIN, row = menu_row_height(), y = HEADER;
    int switch_w = w > 700 ? 300 : 220;
    header("Telegram", 1);
    text_fit(T("Nachrichten anzeigen"), MARGIN, y, inner - switch_w - 20, row, 36, FONT_SERIF, ALIGN_LEFT);
    choice(on_off, on_off_values, 2, app.auth != AUTH_OFF, w - MARGIN - switch_w, y + (row - 64) / 2, switch_w,
           64, ACT_TELEGRAM_SET);
    canvas_fill(0, y + row - 1, w, 1, 110);
    y += row;
    if (app.auth == AUTH_READY) {
        char selected[48];
        int count = model_selected_count();
        if (count) snprintf(selected, sizeof selected, T("%d ausgewählt"), count);
        else snprintf(selected, sizeof selected, "%s", T("keine"));
        setting_row(y, row, T("Chats"), selected, ACT_OPEN_CHATS);
        {
            static const char *const names[] = {"Klein", "Mittel", "Groß"};
            static const int values[] = {0, 1, 2};
            int size_w = w > 700 ? 450 : 330, size = setting("text-size", 1);
            y += row;
            text_fit(T("Textgröße"), MARGIN, y, inner - size_w - 20, row, 36, FONT_SERIF, ALIGN_LEFT);
            choice(names, values, 3, size < 0 || size > 2 ? 1 : size, w - MARGIN - size_w, y + (row - 64) / 2,
                   size_w, 64, ACT_TEXT_SIZE);
            canvas_fill(0, y + row - 1, w, 1, 110);
        }
        {
            static const char *const names[] = {"Neueste zuerst", "Älteste zuerst"};
            static const int values[] = {0, 1};
            int order_w = w > 700 ? 520 : 400;
            y += row;
            text_fit(T("Reihenfolge"), MARGIN, y, inner - order_w - 20, row, 36, FONT_SERIF, ALIGN_LEFT);
            choice(names, values, 2, setting("message-order", 0) == 1, w - MARGIN - order_w, y + (row - 64) / 2,
                   order_w, 64, ACT_MESSAGE_ORDER);
            canvas_fill(0, y + row - 1, w, 1, 110);
        }
        {
            /* Asleep (power button) the Kindle wakes this often to fetch messages; file sleep-check, minutes. */
            static const char *const names[] = {"Nie", "1 h", "2 h", "6 h"};
            static const int values[] = {0, 60, 120, 360};
            int check_w = w > 700 ? 450 : 330, minutes = setting("sleep-check", 60);
            y += row;
            text_fit(T("Im Schlaf abrufen"), MARGIN, y, inner - check_w - 20, row, 36, FONT_SERIF, ALIGN_LEFT);
            choice(names, values, 4, minutes, w - MARGIN - check_w, y + (row - 64) / 2, check_w, 64, ACT_SLEEP_CHECK);
            canvas_fill(0, y + row - 1, w, 1, 110);
        }
        setting_row(y + row, row, T("Abmelden"), "", ACT_LOGOUT_ASK);
    } else if (app.auth == AUTH_OFF) {
        paragraph(T("Der Rahmen zeigt nur Comics. Die Anmeldung bleibt erhalten."), MARGIN, y + 30, inner, 28,
                  FONT_SANS, ALIGN_LEFT);
    } else {
        setting_row(y, row, T("Anmelden"), T("QR-Code anzeigen"), ACT_SHOW_LOGIN);
    }
}

/* A frame that is new or was reset shows the picture of the boot screen and
 * nothing else, in the same place: this is how it lies in its wrapping. A
 * tap anywhere starts the assistant. */
static void draw_splash(void)
{
    const char *directory = getenv("KT_APP_DIR");
    int w = canvas_width(), h = canvas_height(), image_w = 0, image_h = 0;
    char path[600];
    const unsigned char *pixels;
    snprintf(path, sizeof path, "%s/splash.png", directory && *directory ? directory : "assets");
    if ((pixels = image_load(path, &image_w, &image_h)) && image_w == w && image_h == h)
        canvas_image(pixels, image_w, image_h, 0, 0, w, h);
    else {
        /* Without the full picture: the drawing alone, centred. */
        snprintf(path, sizeof path, "%s/logo.png", directory && *directory ? directory : "assets");
        if ((pixels = image_load(path, &image_w, &image_h))) {
            int size = h * 6 / 10;
            canvas_image(pixels, image_w, image_h, (w - size * image_w / image_h) / 2, (h - size) / 2,
                         size * image_w / image_h, size);
        }
    }
    zone(0, 0, w, h, ACT_WIZARD_NEXT, 0);
}

/* In the settings: a list. On first start: the welcome page, which greets
 * in the language chosen below it and changes with every tap. */
static void draw_language(void)
{
    /* French comes first on the page, by the user's wish. */
    static const int order[LANGUAGE_COUNT] = {2, 0, 1, 3, 4};
    int w = canvas_width(), h = canvas_height();
    if (!ui.wizard) {
        int top = HEADER + 24, row = (h - top - 30) / LANGUAGE_COUNT, key_w = w > 700 ? 560 : w - 2 * MARGIN;
        if (row > 104) row = 104;
        header(T("Sprache"), 1);
        for (int i = 0; i < LANGUAGE_COUNT; i++)
            button(language_name(order[i]), (w - key_w) / 2, top + i * row, key_w, row - 16,
                   order[i] == language_current(), ACT_LANGUAGE_SET, order[i]);
        return;
    }
    {
        /* The greeting on top, the languages below it, one under the other. */
        int key_w = 420, key_h = 66, step = 78, title_y = 36, keys_y = 215;
        heading_fit(T("Willkommen"), MARGIN, title_y, w - 2 * MARGIN, 104, 84, ALIGN_CENTER);
        canvas_text(T("Wähle deine Sprache"), MARGIN, title_y + 116, w - 2 * MARGIN, 44, 28, FONT_SANS,
                    ALIGN_CENTER, 0);
        for (int i = 0; i < LANGUAGE_COUNT; i++)
            button(language_name(order[i]), (w - key_w) / 2, keys_y + i * step, key_w, key_h,
                   order[i] == language_current(), ACT_LANGUAGE_SET, order[i]);
        wizard_forward(T("Weiter"), 1);
    }
}

/* A question on a page of its own, with two keys. */
static void dialog(const char *title, const char *text, const char *confirm, int action)
{
    int w = canvas_width(), h = canvas_height(), box_w = w - 2 * 60 > 680 ? 680 : w - 2 * 60;
    int box_h = 400, x = (w - box_w) / 2, y = (h - box_h) / 2;
    text_fit(title, x + 20, y + 30, box_w - 40, 56, 40, FONT_SERIF, ALIGN_CENTER);
    paragraph(text, x + 40, y + 106, box_w - 80, 27, FONT_SANS, ALIGN_CENTER);
    button(T("Abbrechen"), x + 30, y + box_h - 114, (box_w - 90) / 2, 84, 0, ACT_BACK, 0);
    button(confirm, x + 60 + (box_w - 90) / 2, y + box_h - 114, (box_w - 90) / 2, 84, 1, action, 0);
}

static void draw_confirm_logout(void)
{
    dialog(T("Von Telegram abmelden?"),
           T("Der Rahmen wird von deinem Telegram-Konto getrennt."),
           T("Abmelden"), ACT_LOGOUT_YES);
}

static void draw_confirm_reset(void)
{
    dialog(T("Rahmen zurücksetzen?"),
           T("Alle Einstellungen dieses Rahmens werden gelöscht, auch WLAN und Telegram."),
           T("Zurücksetzen"), ACT_RESET_YES);
}

/* Off unless the owner of the frame says so: whoever set the frame up can
 * then log in to it (remote.sh), and it holds the owner's Telegram login. */
static void draw_confirm_remote(void)
{
    dialog(T("Fernwartung einschalten?"),
           T("Wer den Rahmen eingerichtet hat, kann ihn dann über das Internet warten und aktualisieren."),
           T("Einschalten"), ACT_REMOTE_YES);
}

/* ---- first start ------------------------------------------------------- */

/* Where the assistant stands: this drawing, Wi-Fi, Telegram, chats, guide. */
static void step_dots(int step)
{
    int w = canvas_width(), h = canvas_height();
    if (w < h) return;      /* upright the keys need the whole width */
    for (int i = 0; i < 5; i++) {
        int x = w / 2 - 68 + i * 34, y = h - 64;
        canvas_round_box(x - 7, y - 7, 14, 14, 7, 0, i == step);
    }
}

static void draw_welcome(void)
{
    const char *directory = getenv("KT_APP_DIR");
    int w = canvas_width(), h = canvas_height(), wide = w > h, image_w = 0, image_h = 0;
    int text_x = wide ? w * 56 / 100 : MARGIN;
    int picture = wide ? (h - 140 < text_x - 40 ? h - 140 : text_x - 40) : w - 200;
    int text_w = w - text_x - MARGIN, y = wide ? h / 2 - 180 : picture + 80;
    int align = wide ? ALIGN_LEFT : ALIGN_CENTER;
    char path[600];
    const unsigned char *pixels;
    snprintf(path, sizeof path, "%s/logo.png", directory && *directory ? directory : "assets");
    if ((pixels = image_load(path, &image_w, &image_h))) {
        int draw_h = picture, draw_w = (int)((long)image_w * picture / image_h);
        canvas_image(pixels, image_w, image_h, wide ? (text_x - draw_w) / 2 : (w - draw_w) / 2,
                     wide ? (h - draw_h) / 2 - 10 : 50, draw_w, draw_h);
    }
    heading_fit(T("Calvin und Hobbes"), text_x, y, text_w, 96, 60, align);
    y += 116;
    paragraph(T("Dieser Rahmen zeigt ihre Comics. Wenn du magst, auch Nachrichten und Fotos aus Telegram."),
              text_x, y, text_w, 30, FONT_SANS, align);
    wizard_back();
    wizard_forward(T("Weiter"), 1);
    step_dots(0);
}

/* The last page: where to tap, since the frame shows no buttons. */
static void draw_guide(void)
{
    int w = canvas_width(), h = canvas_height(), wide = w > h;
    int y = 196, box_h = h - y - 130, box_w = wide ? box_h * w / h + 140 : w - 2 * 60;
    int x = (w - box_w) / 2, band = box_h / 6 < 64 ? 64 : box_h / 6, third = box_w / 3;
    heading_fit(T("So bedienst du den Rahmen"), 230, 20, w - 460, 76, 44, ALIGN_CENTER);
    canvas_text(T("Der Rahmen hat keine Knöpfe. Tippe auf diese Stellen:"), MARGIN, 108, w - 2 * MARGIN, 60, 28,
                FONT_SANS, ALIGN_CENTER, 0);
    /* The screen in small: a narrow band at the top, two halves below. */
    canvas_round_box(x, y, box_w, box_h, 14, 0, 0);
    canvas_fill(x, y + band, box_w, 2, 0);
    canvas_fill(x + third, y, 2, band, 0);
    canvas_fill(x + 2 * third, y, 2, band, 0);
    canvas_fill(x + box_w / 2, y + band, 2, box_h - band, 0);
    text_fit(T("Einstellungen"), x + 8, y, third - 16, band, 24, FONT_SANS_BOLD, ALIGN_CENTER);
    text_fit(T("Beleuchtung"), x + third + 8, y, third - 16, band, 24, FONT_SANS_BOLD, ALIGN_CENTER);
    text_fit(T("Schließen"), x + 2 * third + 8, y, third - 16, band, 24, FONT_SANS_BOLD, ALIGN_CENTER);
    text_fit(T("vorige Seite"), x + 10, y + band, box_w / 2 - 20, box_h - band, 32, FONT_SERIF, ALIGN_CENTER);
    text_fit(T("nächste Seite"), x + box_w / 2 + 10, y + band, box_w / 2 - 20, box_h - band, 32, FONT_SERIF,
             ALIGN_CENTER);
    wizard_back();
    wizard_forward(T("Fertig"), 1);
    step_dots(4);
}

static struct chat *listed[400];
static int listed_count, listed_fixed;      /* fixed: someone has used the list */

enum { SEARCH_ROW = 68, CHAT_ROW = 70 };

static int rows_per_page(void)
{
    int rows = (canvas_height() - HEADER - FOOTER - SEARCH_ROW) / CHAT_ROW;
    return rows < 1 ? 1 : rows;
}

/* Lower case for comparing names: ASCII and the accented Latin letters. */
static void fold(const char *in, char *out, size_t size)
{
    size_t n = 0;
    for (const unsigned char *c = (const unsigned char *)in; *c && n + 2 < size; c++) {
        if (*c >= 'A' && *c <= 'Z') out[n++] = (char)(*c + 32);
        else if (*c == 0xC3 && c[1] >= 0x80 && c[1] <= 0x9E && c[1] != 0x97) {
            out[n++] = (char)0xC3;
            out[n++] = (char)(*++c + 0x20);
        } else out[n++] = (char)*c;
    }
    out[n] = 0;
}

static const char *chat_title(const struct chat *chat)
{
    return model_is_saved_messages(chat) ? T("Gespeicherte Nachrichten") : chat->title;
}

static int chat_matches(const struct chat *chat)
{
    char name[300], wanted[160];
    if (!*ui.search) return 1;
    fold(chat_title(chat), name, sizeof name);
    fold(ui.search, wanted, sizeof wanted);
    return strstr(name, wanted) != NULL;
}

static void draw_chats(void)
{
    int w = canvas_width(), h = canvas_height(), per_page = rows_per_page(), list_top = HEADER + SEARCH_ROW;
    char page[48];
    /* Once someone has used the list its order stays, so rows do not jump;
     * chats that arrive later (they come in batches) are added at the end.
     * Until then it is sorted anew: right after the login the chats are
     * still arriving, and Saved Messages belongs on top. */
    if (!listed_fixed) listed_count = 0;
    {
        static struct chat *all[400];
        int count = model_sorted_chats(all, (int)(sizeof all / sizeof all[0]));
        for (int i = 0; i < count && listed_count < (int)(sizeof listed / sizeof listed[0]); i++) {
            int known = 0;
            if (!chat_matches(all[i])) continue;
            for (int j = 0; j < listed_count && !known; j++) known = listed[j] == all[i];
            if (!known) listed[listed_count++] = all[i];
        }
    }
    ui.list_pages = (listed_count + per_page - 1) / per_page;
    if (ui.list_pages < 1) ui.list_pages = 1;
    if (ui.list_page >= ui.list_pages) ui.list_page = ui.list_pages - 1;
    header(T("Chats auswählen"), 1);
    /* The search field: a tap opens the keyboard, the cross clears it. */
    canvas_round_box(MARGIN, HEADER + 10, w - 2 * MARGIN, SEARCH_ROW - 18, 10, 110, 0);
    canvas_text(*ui.search ? ui.search : T("Chat suchen …"), MARGIN + 20, HEADER + 10, w - 2 * MARGIN - 110,
                SEARCH_ROW - 18, 26, FONT_SANS, ALIGN_LEFT, 0);
    zone(0, HEADER, w, SEARCH_ROW, ACT_SEARCH, 0);
    if (*ui.search) {
        int cx = w - MARGIN - 36, cy = HEADER + 10 + (SEARCH_ROW - 18) / 2;
        canvas_segment(cx - 9, cy - 9, cx + 9, cy + 9, 3, 0);
        canvas_segment(cx - 9, cy + 9, cx + 9, cy - 9, 3, 0);
        zone(w - MARGIN - 90, HEADER, 90 + MARGIN, SEARCH_ROW, ACT_SEARCH_CLEAR, 0);
    }
    if (!listed_count)
        canvas_text(T(*ui.search ? "Kein Chat gefunden" : "Chats werden geladen …"), 0, list_top, w, 200, 30,
                    FONT_SANS, ALIGN_CENTER, 0);
    for (int i = 0; i < per_page; i++) {
        /* One switch per chat: off, everything, or its photos only. */
        static const char *const modes[] = {"Aus", "Alles", "Nur Fotos"};
        enum { SWITCH_W = 480, SWITCH_H = 52 };
        int index = ui.list_page * per_page + i, y = list_top + i * CHAT_ROW;
        int values[3] = {index * 4 + MODE_OFF, index * 4 + MODE_ALL, index * 4 + MODE_PHOTOS};
        int switch_x = w - MARGIN - SWITCH_W;
        const struct chat *chat;
        if (index >= listed_count) break;
        chat = listed[index];
        text_fit(chat_title(chat), MARGIN, y, switch_x - MARGIN - 20, CHAT_ROW, 30,
                 chat->mode != MODE_OFF ? FONT_SERIF_BOLD : FONT_SERIF, ALIGN_LEFT);
        canvas_fill(0, y + CHAT_ROW - 1, w, 1, 110);
        /* The name switches the chat on and off as well. */
        zone(0, y, w, CHAT_ROW, ACT_CHAT, index);
        choice(modes, values, 3, index * 4 + chat->mode, switch_x, y + (CHAT_ROW - SWITCH_H) / 2, SWITCH_W,
               SWITCH_H, ACT_CHAT_MODE);
        if (chat->mode == MODE_OFF) {
            /* Most rows are off: grey, so the page is not full of black keys. */
            int key_y = y + (CHAT_ROW - SWITCH_H) / 2;
            canvas_fill(switch_x + 2, key_y + 2, SWITCH_W / 3 - 2, SWITCH_H - 4, 205);
            canvas_text(T("Aus"), switch_x, key_y, SWITCH_W / 3, SWITCH_H, 28, FONT_SANS, ALIGN_CENTER, 0);
        }
    }
    canvas_fill(0, h - FOOTER, w, 1, 0);
    if (ui.list_pages > 1) {
        snprintf(page, sizeof page, T("Seite %d/%d"), ui.list_page + 1, ui.list_pages);
        button("‹", MARGIN, h - FOOTER + 14, 110, 76, 0, ACT_PAGE_PREVIOUS, 0);
        canvas_text(page, MARGIN + 110, h - FOOTER, 200, FOOTER, 26, FONT_SANS, ALIGN_CENTER, 0);
        button("›", MARGIN + 310, h - FOOTER + 14, 110, 76, 0, ACT_PAGE_NEXT, 0);
    }
    button(T(ui.wizard ? "Weiter" : "Fertig"), w - MARGIN - 300, h - FOOTER + 12, 300, 80, 1,
           ui.wizard ? ACT_WIZARD_NEXT : ACT_BACK, 0);
}

static void read_first_line(const char *name, char *out, size_t size)
{
    char path[512];
    FILE *file = fopen(state_path(name, path, sizeof path), "r");
    out[0] = 0;
    if (!file) return;
    if (fgets(out, (int)size, file)) out[strcspn(out, "\r\n")] = 0;
    fclose(file);
}

/* Networks in reach, as wifi-scan.sh lists them: strongest first. */
struct network { char ssid[64]; int signal, secured; };
static struct network networks[12];
static int network_count;

static const char *scan_path(void)
{
    const char *path = getenv("KT_WIFI_SCAN");
    return path && *path ? path : "/var/run/kindle-telegram-wifi-scan";
}

/* Returns 0 when there is no list (yet). */
static int networks_read(void)
{
    FILE *file = fopen(scan_path(), "r");
    char line[200];
    network_count = 0;
    if (!file) return 0;
    while (network_count < (int)(sizeof networks / sizeof networks[0]) && fgets(line, sizeof line, file)) {
        struct network *network = &networks[network_count];
        char *first = strchr(line, '\t'), *second = first ? strchr(first + 1, '\t') : NULL;
        if (!second) continue;
        second[1 + strcspn(second + 1, "\r\n")] = 0;
        /* Names the keyboard and the profile cannot carry are left out. */
        if (!second[1] || strlen(second + 1) >= sizeof network->ssid || strpbrk(second + 1, "\"\\")) continue;
        network->signal = atoi(line);
        network->secured = atoi(first + 1);
        snprintf(network->ssid, sizeof network->ssid, "%s", second + 1);
        network_count++;
    }
    fclose(file);
    return 1;
}

static void run_script(const char *name)
{
    const char *directory = getenv("KT_APP_DIR");
    char command[600];
    snprintf(command, sizeof command, "%s/%s >/dev/null 2>&1 &",
             directory && *directory ? directory : "/mnt/us/kindle-telegram", name);
    if (system(command) != 0) {}
}

static void wifi_scan(void)
{
    remove(scan_path());
    run_script("wifi-scan.sh");
    ui.wifi_scan_started = current_time;
    ui.wifi_scan_unstamped = current_time == 0;     /* asked for at the start: the first tick stamps it */
}

/* What wifi-apply.sh reports in the file wifi-status, in words. */
static void wifi_status_text(char *out, size_t size)
{
    char status[48];
    out[0] = 0;
    if (!ui.wifi_apply_started) return;     /* a report left by an earlier start says nothing now */
    read_first_line("wifi-status", status, sizeof status);
    if (!strcmp(status, "setting-up")) snprintf(out, size, "%s", T("Netz wird eingerichtet …"));
    else if (!strcmp(status, "connecting")) snprintf(out, size, "%s", T("Verbinde …"));
    else if (!strcmp(status, "bad-password")) snprintf(out, size, "%s", T("WLAN-Passwort ungültig"));
    else if (!strcmp(status, "create-failed")) snprintf(out, size, "%s", T("Netz konnte nicht eingerichtet werden"));
    else if (!strcmp(status, "failed")) snprintf(out, size, T("Keine Verbindung mit %s"), ui.wifi_ssid);
}

static void draw_wifi(void)
{
    enum { LINE = 78 };
    int w = canvas_width(), h = canvas_height(), y = HEADER + 14, listed_networks, rows, have_list;
    char line[200];
    header(T(ui.wizard ? "WLAN einrichten" : "WLAN"), 1);
    device_read(1);
    if (*device.network) snprintf(line, sizeof line, T("Verbunden mit %s"), device.network);
    else {
        wifi_status_text(line, sizeof line);
        if (!*line) snprintf(line, sizeof line, "%s", T("Nicht verbunden"));
    }
    text_fit(line, MARGIN, y, w - 2 * MARGIN, 50, 30, FONT_SERIF_BOLD, ALIGN_LEFT);
    y += 60;
    canvas_fill(0, y - 1, w, 1, 110);
    rows = (h - y - 124) / LINE;
    if (rows < 2) rows = 2;
    have_list = networks_read();
    listed_networks = network_count < rows - 1 ? network_count : rows - 1;
    for (int i = 0; i < listed_networks; i++, y += LINE) {
        const struct network *network = &networks[i];
        text_fit(network->ssid, MARGIN, y, w - 2 * MARGIN - 190, LINE, 32, FONT_SERIF, ALIGN_LEFT);
        if (!network->secured)
            canvas_text(T("offen"), w - MARGIN - 190, y, 120, LINE, 24, FONT_SANS, ALIGN_RIGHT, 0);
        signal_bars(w - MARGIN - 36, y + LINE / 2 + 13,
                    network->signal > -60 ? 4 : network->signal > -70 ? 3 : network->signal > -80 ? 2 : 1);
        canvas_fill(0, y + LINE - 1, w, 1, 110);
        zone(0, y, w, LINE, ACT_WIFI_PICK, i);
    }
    if (!listed_networks) {
        int searching = !have_list && ui.wifi_scan_started && current_time - ui.wifi_scan_started < 15;
        canvas_text(T(searching ? "Netze werden gesucht …" : "Keine Netze gefunden"), MARGIN, y,
                    w - 2 * MARGIN, LINE, 28, FONT_SANS, ALIGN_LEFT, 0);
        canvas_fill(0, y + LINE - 1, w, 1, 110);
        y += LINE;
    }
    canvas_text(T("Netz von Hand eingeben …"), MARGIN, y, w - 2 * MARGIN, LINE, 32, FONT_SERIF, ALIGN_LEFT, 0);
    canvas_fill(0, y + LINE - 1, w, 1, 110);
    zone(0, y, w, LINE, ACT_EDIT_SSID, 0);
    button(T("Neu suchen"), MARGIN, h - 104, 300, 80, 0, ACT_WIFI_SCAN, 0);
    if (ui.wizard) {
        int connected = *device.network != 0;
        wizard_forward(T(connected ? "Weiter" : "Überspringen"), connected);
        step_dots(1);
    }
}

static void wifi_open(void)
{
    ui.screen = SCR_WIFI;
    wifi_scan();
}

/* ---- actions ---------------------------------------------------------- */

static void save_line(const char *name, const char *value)
{
    char path[512];
    FILE *file = fopen(state_path(name, path, sizeof path), "w");
    if (!file) return;
    fprintf(file, "%s\n", value);
    fclose(file);
}

/* One attempt at a time: a second script would report into the first one's
 * result and take its marks away. */
static int wifi_attempt_running(void)
{
    char status[48];
    if (!ui.wifi_apply_started || current_time - ui.wifi_apply_started > 45) return 0;
    read_first_line("wifi-status", status, sizeof status);
    return !strcmp(status, "connecting") || !strcmp(status, "setting-up");
}

static void run_wifi_script(void)
{
    save_line("wifi-status", "connecting");
    run_script("wifi-apply.sh");
    ui.wifi_apply_started = current_time;
}

static void remove_state(const char *name)
{
    char path[512];
    remove(state_path(name, path, sizeof path));
}

static void open_editor(enum edit edit, const char *initial)
{
    ui.screen = SCR_EDIT;
    ui.edit = edit;
    ui.shift = ui.symbols = 0;
    snprintf(ui.input, sizeof ui.input, "%s", initial);
}

static void editor_done(void)
{
    if (ui.edit == EDIT_PASSWORD) {
        if (!*ui.input) return;
        model_check_password(ui.input);
        snprintf(app.password_hint, sizeof app.password_hint, T("Wird geprüft …"));
        ui.input[0] = 0;
        return;
    }
    if (ui.edit == EDIT_SEARCH) {
        snprintf(ui.search, sizeof ui.search, "%s", ui.input);
        ui.input[0] = 0;
        listed_count = listed_fixed = 0;
        ui.list_page = 0;
        ui.screen = SCR_CHATS;
        return;
    }
    if (ui.edit == EDIT_WIFI_SSID) {
        if (!*ui.input || strpbrk(ui.input, "\"\\")) return;
        snprintf(ui.wifi_ssid, sizeof ui.wifi_ssid, "%s", ui.input);
        save_line("wifi-pending", ui.wifi_ssid);
        remove_state("wifi-open");
        open_editor(EDIT_WIFI_PASSWORD, "");
        return;
    }
    if (strlen(ui.input) < 8 || strlen(ui.input) > 63) return;
    {
        /* The plain password only lives in RAM until the script has hashed it. */
        FILE *file = fopen("/var/run/kindle-telegram-wifi-passphrase", "w");
        if (file) {
            fchmod(fileno(file), 0600);
            fprintf(file, "%s\n", ui.input);
            fclose(file);
        }
    }
    memset(ui.input, 0, sizeof ui.input);
    run_wifi_script();
    ui.wifi_with_password = 1;
    ui.wifi_failed = 0;
    ui.screen = SCR_WIFI;
}

static void key_pressed(int argument)
{
    const char *label = key_rows()[argument / 16][argument % 16];
    size_t length = strlen(ui.input);
    if (!label || length + strlen(label) >= sizeof ui.input) return;
    strcpy(ui.input + length, label);
    if (ui.shift && !ui.symbols) ui.shift = 0;
}

/* The settings are always lit, so they can be read in the dark. On leaving,
 * the light goes out again when it was off before. The assistant is lit
 * as well, from the tap on the boot picture to its last page (the picture
 * itself stays dark: that is how the frame lies in its wrapping). */
static void settings_light(void)
{
    int inside = (ui.screen != SCR_MAIN && !ui.wizard && !ui.resetting) || ui.wizard > WIZARD_SPLASH;
    if (inside && !ui.settings_light) {
        ui.light_before = light_now();
        if (ui.light_before == 0) light_set(light_chosen());
    } else if (!inside && ui.settings_light && ui.light_before == 0) light_set(0);
    ui.settings_light = inside;
}

/* ---- first start and reset: flow --------------------------------------- */

static void wizard_show(enum wizard step)
{
    ui.wizard = step;
    ui.flash = 1;
    listed_count = listed_fixed = 0;
    if (step == WIZARD_NONE) remove_state("wizard");
    else set_setting("wizard", step);
    switch (step) {
    case WIZARD_SPLASH: ui.screen = SCR_SPLASH; break;
    case WIZARD_LANGUAGE: ui.screen = SCR_LANGUAGE; break;
    case WIZARD_WELCOME: ui.screen = SCR_WELCOME; break;
    case WIZARD_WIFI: wifi_open(); break;
    case WIZARD_TELEGRAM: ui.screen = SCR_LOGIN; break;    /* QR code or "connecting" */
    case WIZARD_CHATS: ui.screen = SCR_CHATS; ui.list_page = 0; break;
    case WIZARD_GUIDE: ui.screen = SCR_GUIDE; break;
    default:
        save_line("setup", "1");
        ui.screen = SCR_MAIN;
        /* Telegram was skipped: the client stops with a new start. */
        if (!model_telegram_enabled() && app.auth != AUTH_OFF) app.quit = app.restart = 1;
    }
}

static void wizard_next(void)
{
    switch (ui.wizard) {
    case WIZARD_SPLASH: wizard_show(WIZARD_LANGUAGE); break;
    case WIZARD_LANGUAGE: wizard_show(WIZARD_WELCOME); break;
    case WIZARD_WELCOME: wizard_show(WIZARD_WIFI); break;
    case WIZARD_WIFI:
        wizard_show(app.auth == AUTH_READY ? WIZARD_CHATS : app.auth == AUTH_OFF ? WIZARD_GUIDE
                                                                               : WIZARD_TELEGRAM);
        break;
    case WIZARD_TELEGRAM: wizard_show(WIZARD_CHATS); break;
    case WIZARD_CHATS: wizard_show(WIZARD_GUIDE); break;
    default: wizard_show(WIZARD_NONE);
    }
}

/* Reset: log out of Telegram where possible, then delete everything the
 * frame has saved, the Kindle's Wi-Fi networks included, and start again
 * with the assistant. Only the API credentials stay. */
static void wizard_back_step(void)
{
    memset(ui.input, 0, sizeof ui.input);
    switch (ui.wizard) {
    case WIZARD_WELCOME: wizard_show(WIZARD_LANGUAGE); break;
    case WIZARD_WIFI: wizard_show(WIZARD_WELCOME); break;
    case WIZARD_GUIDE:
        if (app.auth == AUTH_OFF) { wizard_show(WIZARD_WIFI); break; }
        /* "Without Telegram" can be taken back: the client still runs. */
        if (!model_telegram_enabled()) model_set_telegram(1);
        wizard_show(app.auth == AUTH_READY ? WIZARD_CHATS : WIZARD_TELEGRAM);
        break;
    default: wizard_show(WIZARD_WIFI);
    }
}

static void reset_begin(void)
{
    save_line("reset-pending", "1");
    ui.screen = SCR_MAIN;
    ui.flash = 1;
    if (app.auth == AUTH_OFF) {
        /* Logging out needs the client: start again with Telegram on. */
        model_set_telegram(1);
        app.quit = app.restart = 1;
        return;
    }
    ui.resetting = 1;
    ui.reset_started = 0;
    ui.reset_logout_sent = 0;
}

static void reset_wipe(void)
{
    static const char *const files[] = {"chats", "seen", "comic", "light", "light-signal", "light-off", "text-size", "message-order", "sleep-check", "logged-in", "wizard",
                                        "orientation", "telegram", "setup", "remote", "wifi-status", "wifi-ssid", "wifi-pending", "show-login",
                                        "wifi-open", "language", "reset-pending"};
    const char *directory = getenv("KT_APP_DIR");
    const char *database = getenv("TG_DB_DIR"), *photos = getenv("TG_FILES_DIR");
    char path[512], command[1200];
    for (size_t i = 0; i < sizeof files / sizeof files[0]; i++) remove(state_path(files[i], path, sizeof path));
    /* After a logout TDLib has emptied these itself; without one (no
     * network) the session file must go, or the next start is logged in. */
    if (database && strlen(database) > 8 && strlen(database) < 500 && photos && strlen(photos) > 8 &&
        strlen(photos) < 500 &&
        !strpbrk(database, "\"$`\\") && !strpbrk(photos, "\"$`\\")) {
        snprintf(command, sizeof command, "rm -rf \"%s\" \"%s\"", database, photos);
        if (system(command) != 0) {}
    }
    /* The Kindle forgets its Wi-Fi networks as well. */
    if (directory && strlen(directory) < 500 && !strpbrk(directory, "\"$`\\")) {
        snprintf(command, sizeof command, "\"%s/wifi-reset.sh\" >/dev/null 2>&1", directory);
        if (system(command) != 0) {}
    }
    if (ui.signal_light || access(signal_path(), F_OK) == 0) light_set(0);
    signal_mark(0);
    ui.resetting = 0;
    app.quit = app.restart = 1;
}

static void reset_tick(double now)
{
    if (!ui.reset_started) ui.reset_started = now;
    if (app.auth == AUTH_READY && !ui.reset_logout_sent) {
        ui.reset_logout_sent = 1;
        model_log_out();
    }
    /* Logged out, never logged in, or no answer (no network) for too long. */
    if (app.auth == AUTH_CLOSED || app.auth == AUTH_QR || app.auth == AUTH_PASSWORD ||
        app.auth == AUTH_OFF || now - ui.reset_started > 25)
        reset_wipe();
}

static void act(const struct zone *hit)
{
    switch (hit->action) {
    case ACT_MENU:
        ui.screen = SCR_MENU;
        break;
    case ACT_OPEN_LIGHT:
        ui.screen = SCR_LIGHT;
        break;
    case ACT_BACK:
        if (ui.screen == SCR_CONFIRM_LOGOUT) ui.screen = SCR_TELEGRAM;
        else if ((ui.screen == SCR_CHATS || ui.screen == SCR_LOGIN) && !ui.wizard) {
            /* The chats and the login belong to the Telegram page. */
            ui.screen = SCR_TELEGRAM;
            listed_count = listed_fixed = 0;
        } else if (ui.screen == SCR_WIFI || ui.screen == SCR_LIGHT ||
                 ui.screen == SCR_TELEGRAM || ui.screen == SCR_CONFIRM_RESET || ui.screen == SCR_LANGUAGE ||
                 ui.screen == SCR_CONFIRM_REMOTE) {
            ui.screen = SCR_MENU;
            listed_count = listed_fixed = 0;
        } else ui.screen = SCR_MAIN;
        if (ui.screen == SCR_MAIN) ui.flash = 1;
        break;
    case ACT_OPEN_TELEGRAM: ui.screen = SCR_TELEGRAM; break;
    case ACT_SHOW_LOGIN: ui.screen = SCR_LOGIN; ui.flash = 1; break;
    case ACT_TELEGRAM_SET:
        if (ui.wizard) { model_set_telegram(0); wizard_show(WIZARD_GUIDE); break; }
        if ((hit->argument != 0) == (app.auth != AUTH_OFF)) break;
        /* The client starts and stops with the app: begin again. */
        model_set_telegram(hit->argument);
        /* Switched on: the new start opens the login page, which leads on
         * to the Telegram page once the frame is logged in. */
        if (hit->argument) save_line("show-login", "1");
        ui.screen = SCR_MAIN;
        app.quit = app.restart = 1;
        break;
    case ACT_RESET_ASK: ui.screen = SCR_CONFIRM_RESET; break;
    case ACT_RESET_YES: reset_begin(); break;
    case ACT_WIZARD_NEXT: wizard_next(); break;
    case ACT_WIZARD_BACK: wizard_back_step(); break;
    case ACT_LIGHT: light_toggle(); break;
    case ACT_LIGHT_SET: light_change(hit->argument - light_chosen()); break;
    case ACT_LIGHT_STEP: light_change(hit->argument); break;
    case ACT_LIGHT_SIGNAL: set_setting("light-signal", hit->argument); break;
    case ACT_LIGHT_AUTO_OFF: set_setting("light-off", hit->argument); break;
    case ACT_TEXT_SIZE: set_setting("text-size", hit->argument); break;
    case ACT_MESSAGE_ORDER: set_setting("message-order", hit->argument); ui.message = ui.page = 0; break;
    case ACT_SLEEP_CHECK: set_setting("sleep-check", hit->argument); break;
    case ACT_OPEN_CHATS: ui.screen = SCR_CHATS; ui.list_page = 0; listed_count = listed_fixed = 0; ui.search[0] = 0; break;
    case ACT_OPEN_WIFI: wifi_open(); break;
    case ACT_WIFI_SCAN: wifi_scan(); break;
    case ACT_WIFI_PICK:
        if (hit->argument >= network_count || wifi_attempt_running()) break;
        ui.wifi_with_password = ui.wifi_failed = 0;
        snprintf(ui.wifi_ssid, sizeof ui.wifi_ssid, "%s", networks[hit->argument].ssid);
        save_line("wifi-pending", ui.wifi_ssid);
        if (networks[hit->argument].secured) {
            remove_state("wifi-open");
            open_editor(EDIT_WIFI_PASSWORD, "");
        } else {
            save_line("wifi-open", "1");
            run_wifi_script();
        }
        break;
    case ACT_OPEN_LANGUAGE: ui.screen = SCR_LANGUAGE; break;
    case ACT_LANGUAGE_SET:
        language_set(hit->argument);
        set_setting("language", language_current());
        if (!ui.wizard) ui.screen = SCR_MENU;      /* the welcome page stays and changes */
        break;
    case ACT_ORIENTATION_SET:
        if (hit->argument == canvas_orientation()) break;
        /* fall through */
    case ACT_ORIENTATION: {
        char value[8];
        canvas_set_orientation(canvas_orientation() == ORIENT_LANDSCAPE ? ORIENT_LANDSCAPE_FLIPPED
                                                                        : ORIENT_LANDSCAPE);
        snprintf(value, sizeof value, "%d", canvas_orientation());
        save_line("orientation", value);
        ui.flash = 1;
        break;
    }
    case ACT_REMOTE_SET:
        if ((hit->argument != 0) == (setting("remote", 0) != 0)) break;
        /* fall through */
    case ACT_REMOTE:
        if (setting("remote", 0)) set_setting("remote", 0);
        else ui.screen = SCR_CONFIRM_REMOTE;
        break;
    case ACT_REMOTE_YES: set_setting("remote", 1); ui.screen = SCR_MENU; break;
    case ACT_LOGOUT_ASK: ui.screen = SCR_CONFIRM_LOGOUT; break;
    case ACT_LOGOUT_YES: remove_state("logged-in"); ui.login_lost = 0; model_log_out(); ui.screen = SCR_MAIN; ui.flash = 1; break;
    case ACT_QUIT: app.quit = 1; break;
    case ACT_CHAT:
        listed_fixed = 1;
        if (hit->argument < listed_count)
            model_set_mode(listed[hit->argument], listed[hit->argument]->mode == MODE_OFF ? MODE_ALL : MODE_OFF);
        break;
    case ACT_CHAT_MODE:
        listed_fixed = 1;
        if (hit->argument / 4 < listed_count) model_set_mode(listed[hit->argument / 4], hit->argument % 4);
        break;
    case ACT_PAGE_PREVIOUS: listed_fixed = 1; if (ui.list_page > 0) ui.list_page--; break;
    case ACT_PAGE_NEXT: listed_fixed = 1; if (ui.list_page + 1 < ui.list_pages) ui.list_page++; break;
    case ACT_BACKWARD:
        if (shown_count) {
            if (ui.page > 0) ui.page--;
            else if (ui.message > 0) { ui.message--; ui.page = 9999; /* its last page */ }
        } else if (ui.comics > 0) {
            ui.comic = (ui.comic + ui.comics - 1) % ui.comics;
            ui.comic_changed = current_time;
        }
        ui.flash = 1;
        break;
    case ACT_FORWARD:
        if (shown_count) {
            if (ui.page + 1 < ui.pages) ui.page++;
            else if (ui.message + 1 < shown_count) { ui.message++; ui.page = 0; }
            /* The last one stays: only the cross clears the pile. */
        } else if (ui.comics > 0) {
            ui.comic = (ui.comic + 1) % ui.comics;
            ui.comic_changed = current_time;
        }
        ui.flash = 1;
        break;
    case ACT_DISMISS: dismiss(); break;
    case ACT_NOTICE_CLOSE: ui.login_lost = 0; remove_state("logged-in"); ui.flash = 1; break;
    case ACT_EDIT_SSID: if (!wifi_attempt_running()) open_editor(EDIT_WIFI_SSID, ""); break;
    case ACT_EDIT_WIFI_PASSWORD: open_editor(EDIT_WIFI_PASSWORD, ""); break;
    case ACT_WIFI_CONNECT: run_wifi_script(); break;
    case ACT_KEY: key_pressed(hit->argument); break;
    case ACT_SHIFT: ui.shift = !ui.shift; break;
    case ACT_SYMBOLS: ui.symbols = !ui.symbols; ui.shift = 0; break;
    case ACT_BACKSPACE: ui.input[utf8_back(ui.input, strlen(ui.input))] = 0; break;
    case ACT_SPACE:
        if (strlen(ui.input) + 1 < sizeof ui.input) strcat(ui.input, " ");
        break;
    case ACT_OK: editor_done(); break;
    case ACT_CANCEL:
        ui.wifi_failed = 0;
        ui.screen = ui.edit == EDIT_SEARCH ? SCR_CHATS : SCR_WIFI;
        memset(ui.input, 0, sizeof ui.input);
        break;
    case ACT_SEARCH: open_editor(EDIT_SEARCH, ui.search); break;
    case ACT_SEARCH_CLEAR: ui.search[0] = 0; listed_count = listed_fixed = 0; ui.list_page = 0; break;
    default: break;
    }
}

/* The power button: the picture stays as it is, the light goes out and taps
 * do nothing, until the button is pressed again. Asleep only a new message
 * is drawn (the Kindle wakes now and then to fetch them); its light comes
 * on when the frame wakes. */
void ui_sleep(int asleep)
{
    int level;
    asleep = !!asleep;
    if (asleep == ui.asleep) return;
    if (asleep) {
        level = light_now();
        light_set(0);
        ui.sleep_light = level < 0 ? 0 : level;
        ui.asleep = 1;
        return;
    } else {
        ui.asleep = 0;
        light_set(ui.sleep_light);
        ui.last_touch = current_time;
        if (ui.light_off_at) {
            int seconds = setting("light-off", 0);
            ui.light_off_at = seconds > 0 ? current_time + seconds : 0;
        }
    }
    ui.flash = ui.urgent = 1;
}

int ui_asleep(void) { return ui.asleep; }

void ui_tap(int x, int y)
{
    if (ui.asleep) return;
    ui.last_touch = current_time;
    /* Later zones lie on top of earlier ones. */
    for (int i = zone_count - 1; i >= 0; i--)
        if (x >= zones[i].x && x < zones[i].x + zones[i].w &&
            y >= zones[i].y && y < zones[i].y + zones[i].h) {
            act(&zones[i]);
            settings_light();
            ui.urgent = 1;
            break;
        }
    /* Every tap gives a light switched on by hand its full time again. */
    if (ui.light_off_at) {
        int seconds = setting("light-off", 0);
        ui.light_off_at = seconds > 0 ? current_time + seconds : 0;
    }
}

void ui_tick(double now)
{
    current_time = now;
    if (app.new_message) {
        app.new_message = 0;
        if (ui.had_messages) signal_light();
        /* Asleep nothing is drawn, except a message that was fetched meanwhile. */
        if (ui.asleep) ui.sleep_redraw = ui.urgent = 1;
        if (ui.screen == SCR_MAIN) ui.flash = 1;
    }
    if (ui.resetting && !app.quit) { reset_tick(now); app.dirty = 1; }
    {
        /* The file logged-in remembers that this frame had a session. When
         * Telegram then asks for a new login, it was logged out elsewhere. */
        static int last_auth = -1;
        if (app.auth != last_auth) {
            char value[8];
            last_auth = app.auth;
            read_first_line("logged-in", value, sizeof value);
            if (app.auth == AUTH_READY) {
                if (!*value) save_line("logged-in", "1");
                if (ui.login_lost) { ui.login_lost = 0; app.dirty = 1; }
            } else if (app.auth == AUTH_QR && *value && !ui.wizard && !ui.resetting && !ui.login_lost) {
                ui.login_lost = 1;
                if (ui.signal_light) { light_set(0); signal_mark(0); }
                if (ui.screen == SCR_MAIN) ui.flash = 1;
                app.dirty = 1;
            }
        }
    }
    if (ui.last_touch == 0) ui.last_touch = now;
    if (ui.wifi_scan_unstamped) { ui.wifi_scan_unstamped = 0; ui.wifi_scan_started = now; }
    if (now - ui.last_touch > IDLE_SETTINGS && ui.screen != SCR_MAIN && !ui.wizard) {
        memset(ui.input, 0, sizeof ui.input);
        ui.screen = SCR_MAIN;
        listed_count = listed_fixed = 0;
        ui.flash = ui.urgent = 1;
    }
    settings_light();
    /* Not while the settings are open: it goes out when they are left. */
    if (ui.light_off_at && now >= ui.light_off_at && !ui.settings_light) {
        ui.light_off_at = 0;
        light_set(0);
    }
    /* The comic page is remembered; written when the turning has stopped. */
    if (ui.comic_changed && now - ui.comic_changed > 10) {
        ui.comic_changed = 0;
        set_setting("comic", ui.comic);
    }
    /* A typed password that did not connect: back to the password page. */
    if (ui.wifi_with_password && ui.screen != SCR_WIFI && ui.screen != SCR_EDIT) ui.wifi_with_password = 0;
    if (ui.screen == SCR_WIFI && ui.wifi_with_password && ui.wifi_apply_started) {
        char status[48];
        read_first_line("wifi-status", status, sizeof status);
        if (strcmp(status, "failed") && strcmp(status, "connecting") && strcmp(status, "setting-up"))
            ui.wifi_with_password = 0;      /* connected, or a failure the password is not to blame for */
        else if (!strcmp(status, "failed")) {
            ui.wifi_with_password = 0;
            ui.wifi_apply_started = 0;
            open_editor(EDIT_WIFI_PASSWORD, "");
            ui.wifi_failed = 1;
            app.dirty = 1;
        }
    }
    /* The Wi-Fi page shows a state that changes on its own. */
    if (ui.screen == SCR_WIFI && ((ui.wifi_apply_started && now - ui.wifi_apply_started < 45) ||
                                  (ui.wifi_scan_started && now - ui.wifi_scan_started < 20)))
        app.dirty = 1;
}

void ui_init(void)
{
    char value[16];
    read_first_line("orientation", value, sizeof value);
    /* The frame stands in landscape: that is how it starts out. */
    canvas_set_orientation(*value && atoi(value) == ORIENT_LANDSCAPE ? ORIENT_LANDSCAPE : ORIENT_LANDSCAPE_FLIPPED);
    ui.comics = -1;
    ui.flash = 1;
    ui.signal_light = access(signal_path(), F_OK) == 0;
    {
        char setup[8];
        read_first_line("setup", setup, sizeof setup);
        read_first_line("language", value, sizeof value);
        language_set(*value ? atoi(value) : *setup ? 0 : LANGUAGE_FIRST_START);
    }
    /* A signal left from before, and Telegram is off now: no pile will come. */
    if (ui.signal_light && !model_telegram_enabled()) { light_set(0); signal_mark(0); }
    read_first_line("show-login", value, sizeof value);
    if (*value) {
        remove_state("show-login");
        if (model_telegram_enabled()) ui.screen = SCR_LOGIN;
    }
    read_first_line("reset-pending", value, sizeof value);
    if (*value) ui.resetting = 1;
    read_first_line("setup", value, sizeof value);
    if (!*value && !ui.resetting) {
        /* A restart in the middle (a crash, an update) goes on at the same
         * page; the Telegram page decides anew where the login stands. */
        int step = setting("wizard", WIZARD_SPLASH);
        wizard_show(step > WIZARD_SPLASH && step <= WIZARD_GUIDE ? step : WIZARD_SPLASH);
    }
}

/* The app ends while a settings page is open (switching Telegram restarts
 * it): the light the page switched on must not stay on for good. */
void ui_leave(void)
{
    if (ui.settings_light && ui.light_before == 0) light_set(0);
    ui.settings_light = 0;
    if (ui.comic_changed) { ui.comic_changed = 0; set_setting("comic", ui.comic); }
}

/* The screen may show something else than this program drew last. */
void ui_repaint(void) { ui.flash = ui.urgent = 1; app.dirty = 1; }

/* Changes when another page is shown (not when a page only updates). */
int ui_page_id(void) { return ui.screen * 64 + ui.wizard * 8 + (ui.screen == SCR_EDIT ? ui.edit : 0); }

void ui_describe(FILE *out)
{
    static const char *const screens[] = {"main", "menu", "chats", "wifi", "edit", "confirm-logout", "light",
                                          "telegram", "confirm-reset", "welcome", "guide", "language", "login", "splash", "confirm-remote"};
    static const char *const auths[] = {"starting", "qr", "password", "ready", "logging-out", "closed", "off"};
    static const char *const steps[] = {"none", "splash", "language", "welcome", "wifi", "telegram", "chats", "guide"};
    /* Not the list of the last drawing: a page of the settings may have changed it since. */
    pile_load();
    fprintf(out, "screen=%s wizard=%s auth=%s messages=%d message=%d page=%d pages=%d comic=%d comics=%d "
                 "resetting=%d quit=%d restart=%d orientation=%d language=%d networks=%d notice=%d asleep=%d\n",
            screens[ui.screen], steps[ui.wizard], auths[app.auth], shown_count, ui.message, ui.page, ui.pages,
            ui.comic, ui.comics, ui.resetting, app.quit, app.restart, canvas_orientation(),
            language_current(), network_count, ui.login_lost, ui.asleep);
    for (int i = 0; i < shown_count; i++)
        fprintf(out, "message %d kind=%d chat=%lld text=%s\n", i, shown[i]->kind,
                (long long)shown[i]->chat_id, shown[i]->text);
}

void ui_render(void)
{
    static int last_auth = -1;
    if (ui.asleep && !ui.sleep_redraw) { ui.urgent = 0; return; }
    ui.sleep_redraw = 0;
    zone_count = 0;
    canvas_clear();
    if (app.auth != last_auth) {
        /* Login state changed: leave screens that no longer apply. */
        if (ui.screen == SCR_EDIT && ui.edit == EDIT_PASSWORD) ui.screen = SCR_LOGIN;
        if (app.auth != AUTH_READY && (ui.screen == SCR_CHATS || ui.screen == SCR_CONFIRM_LOGOUT))
            ui.screen = ui.wizard ? SCR_LOGIN : SCR_TELEGRAM;
        /* Logged in from the settings: back to the Telegram page, for the chats. */
        if (!ui.wizard && ui.screen == SCR_LOGIN && (app.auth == AUTH_READY || app.auth == AUTH_OFF))
            ui.screen = SCR_TELEGRAM;
        /* The assistant waited for the login: on to the chats. */
        if (ui.wizard == WIZARD_TELEGRAM && app.auth == AUTH_READY) wizard_show(WIZARD_CHATS);
        else if (ui.wizard == WIZARD_CHATS && app.auth != AUTH_READY) wizard_show(WIZARD_TELEGRAM);
        last_auth = app.auth;
        ui.flash = 1;
    }
    if (ui.screen == SCR_LOGIN && app.auth == AUTH_PASSWORD) open_editor(EDIT_PASSWORD, "");
    if (ui.resetting) draw_status(T("Der Rahmen wird zurückgesetzt …"));
    else if (app.quit) draw_status(T("Einen Moment …"));
    else switch (ui.screen) {
    case SCR_MENU: draw_menu(); break;
    case SCR_CHATS: draw_chats(); break;
    case SCR_WIFI: draw_wifi(); break;
    case SCR_EDIT: draw_editor(); break;
    case SCR_CONFIRM_LOGOUT: draw_confirm_logout(); break;
    case SCR_LIGHT: draw_light(); break;
    case SCR_TELEGRAM: draw_telegram(); break;
    case SCR_CONFIRM_RESET: draw_confirm_reset(); break;
    case SCR_CONFIRM_REMOTE: draw_confirm_remote(); break;
    case SCR_WELCOME: draw_welcome(); break;
    case SCR_GUIDE: draw_guide(); break;
    case SCR_LANGUAGE: draw_language(); break;
    case SCR_SPLASH: draw_splash(); break;
    case SCR_LOGIN:
        if (app.auth == AUTH_QR) draw_qr();
        else {
            /* Without Wi-Fi the wait would never end: say what is missing. */
            device_read(0);
            draw_status(app.auth == AUTH_LOGGING_OUT || app.auth == AUTH_CLOSED ? T("Abmelden …") :
                        !*device.network ? T("Ohne WLAN kann der Rahmen keine Nachrichten zeigen.") :
                        T("Verbinde mit Telegram …"));
        }
        if (ui.wizard == WIZARD_TELEGRAM) step_dots(2);
        break;
    default: draw_main();      /* comics, whatever Telegram is doing */
    }
    canvas_present(ui.flash);
    ui.flash = ui.urgent = 0;
    app.dirty = 0;
}
