/*
 * Proof of concept: TDLib on the Kindle.
 * Sets the TDLib parameters, requests a QR-code login, prints the login link
 * (and a terminal QR code), reads the 2FA password from stdin if needed, then
 * lists the first chats and reports memory use.
 *
 * Environment: TG_API_ID, TG_API_HASH (from my.telegram.org),
 *              TG_DB_DIR (TDLib database, default ./tdlib-db).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <td/telegram/td_json_client.h>

#include "qrcodegen.h"

static int client_id;
static double started_at;

static double now(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

static void log_line(const char *format, const char *value) {
    printf("[%6.1fs] ", now() - started_at);
    printf(format, value);
    printf("\n");
    fflush(stdout);
}

static void print_memory(void) {
    FILE *status = fopen("/proc/self/status", "r");
    char line[256];
    if (!status) return;
    while (fgets(line, sizeof line, status)) {
        if (!strncmp(line, "VmRSS", 5) || !strncmp(line, "VmHWM", 5) || !strncmp(line, "Threads", 7)) {
            line[strcspn(line, "\n")] = 0;
            log_line("%s", line);
        }
    }
    fclose(status);
}

/* Copies the string value of "key" out of a JSON text; enough for a test. */
static int json_string(const char *json, const char *key, char *out, size_t out_size) {
    char pattern[64];
    const char *p;
    size_t n = 0;
    snprintf(pattern, sizeof pattern, "\"%s\":\"", key);
    p = strstr(json, pattern);
    if (!p) return 0;
    p += strlen(pattern);
    while (*p && *p != '"' && n + 1 < out_size) {
        if (*p == '\\' && p[1]) p++;
        out[n++] = *p++;
    }
    out[n] = 0;
    return 1;
}

static void print_qr(const char *text) {
    uint8_t qr[qrcodegen_BUFFER_LEN_MAX], temp[qrcodegen_BUFFER_LEN_MAX];
    int size, x, y;
    if (!qrcodegen_encodeText(text, temp, qr, qrcodegen_Ecc_LOW, qrcodegen_VERSION_MIN,
                              qrcodegen_VERSION_MAX, qrcodegen_Mask_AUTO, true)) return;
    size = qrcodegen_getSize(qr);
    /* Two modules per text row with half-block characters, 2 modules quiet zone. */
    for (y = -2; y < size + 2; y += 2) {
        for (x = -2; x < size + 2; x++) {
            int top = qrcodegen_getModule(qr, x, y);
            int bottom = qrcodegen_getModule(qr, x, y + 1);
            fputs(top && bottom ? " " : top ? "\xe2\x96\x84" : bottom ? "\xe2\x96\x80" : "\xe2\x96\x88", stdout);
        }
        fputc('\n', stdout);
    }
    fflush(stdout);
}

static void send_parameters(void) {
    char request[1024];
    const char *api_id = getenv("TG_API_ID");
    const char *api_hash = getenv("TG_API_HASH");
    const char *db_dir = getenv("TG_DB_DIR");
    if (!api_id || !api_hash) {
        fprintf(stderr, "TG_API_ID and TG_API_HASH must be set\n");
        exit(2);
    }
    snprintf(request, sizeof request,
        "{\"@type\":\"setTdlibParameters\",\"database_directory\":\"%s\","
        "\"use_file_database\":true,\"use_chat_info_database\":true,\"use_message_database\":true,"
        "\"api_id\":%d,\"api_hash\":\"%s\",\"system_language_code\":\"de\","
        "\"device_model\":\"Kindle Paperwhite 2\",\"system_version\":\"Linux\","
        "\"application_version\":\"0.1\"}",
        db_dir ? db_dir : "tdlib-db", atoi(api_id), api_hash);
    td_send(client_id, request);
}

static void handle_authorization(const char *json) {
    char value[512];
    if (strstr(json, "authorizationStateWaitTdlibParameters")) {
        send_parameters();
    } else if (strstr(json, "authorizationStateWaitPhoneNumber")) {
        log_line("%s", "requesting QR-code login");
        td_send(client_id, "{\"@type\":\"requestQrCodeAuthentication\",\"other_user_ids\":[]}");
    } else if (strstr(json, "authorizationStateWaitOtherDeviceConfirmation")) {
        if (json_string(json, "link", value, sizeof value)) {
            log_line("login link: %s", value);
            print_qr(value);
            log_line("%s", "scan in Telegram: Settings > Devices > Link Desktop Device");
        }
    } else if (strstr(json, "authorizationStateWaitPassword")) {
        char password[256], request[600];
        printf("2FA password: ");
        fflush(stdout);
        if (!fgets(password, sizeof password, stdin)) exit(1);
        password[strcspn(password, "\r\n")] = 0;
        /* Test only: a password with quotes or backslashes would need escaping. */
        snprintf(request, sizeof request,
                 "{\"@type\":\"checkAuthenticationPassword\",\"password\":\"%s\"}", password);
        td_send(client_id, request);
    } else if (strstr(json, "authorizationStateReady")) {
        log_line("%s", "logged in, loading chats");
        print_memory();
        td_send(client_id, "{\"@type\":\"getChats\",\"limit\":20,\"@extra\":\"chats\"}");
    } else if (strstr(json, "authorizationStateClosed")) {
        log_line("%s", "closed");
        exit(0);
    }
}

int main(void) {
    int chats = 0;
    double chats_done_at = 0;
    setvbuf(stdout, NULL, _IOLBF, 0);
    started_at = now();
    td_execute("{\"@type\":\"setLogVerbosityLevel\",\"new_verbosity_level\":1}");
    client_id = td_create_client_id();
    td_send(client_id, "{\"@type\":\"getOption\",\"name\":\"version\",\"@extra\":\"version\"}");
    log_line("%s", "TDLib client created");
    print_memory();

    for (;;) {
        const char *json = td_receive(1.0);
        char value[512];
        if (chats_done_at && now() - chats_done_at > 5.0) {
            /* Let the chat updates settle, then report and close cleanly. */
            log_line("%s", "done");
            print_memory();
            chats_done_at = 0;
            td_send(client_id, "{\"@type\":\"close\"}");
        }
        if (!json) continue;
        if (strstr(json, "\"@type\":\"updateAuthorizationState\"")) {
            handle_authorization(json);
        } else if (strstr(json, "\"@extra\":\"version\"")) {
            if (json_string(json, "value", value, sizeof value)) log_line("TDLib version %s", value);
        } else if (strstr(json, "\"@type\":\"updateNewChat\"")) {
            if (json_string(json, "title", value, sizeof value) && chats++ < 20) log_line("chat: %s", value);
        } else if (strstr(json, "\"@extra\":\"chats\"")) {
            log_line("%s", "chat list received");
            chats_done_at = now();
        } else if (strstr(json, "\"@type\":\"error\"")) {
            log_line("error: %s", json);
        } else if (strstr(json, "\"@type\":\"updateConnectionState\"")) {
            const char *state = strstr(json, "\"state\":");
            if (state && json_string(state, "@type", value, sizeof value)) log_line("%s", value);
        }
    }
}
