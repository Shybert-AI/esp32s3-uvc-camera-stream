/*
 * USB UVC camera -> MJPEG web stream on ESP32-S3.
 *
 * Uses the vendored IDF usb_stream driver (same one proven in the
 * usb_camera_mic_spk IDF project). Arduino Core's built-in uvc_host could
 * not enumerate this camera, so the driver sources live under src/.
 *
 * Features:
 *   - WiFi STA (shy) with automatic AP fallback (ESP32S3-UVC)
 *   - Web UI + /capture (single JPEG) + /stream (multipart MJPEG) + /status
 *   - Serial frame-rate report every 2s (original behaviour kept)
 *
 * Frame bridge: the UVC callback copies each MJPEG frame into a PSRAM
 * buffer under a mutex (try-lock, drop frame if busy -> never block USB).
 * HTTP handlers copy from that buffer into a per-request buffer before
 * sending, so slow clients never stall the camera task.
 */
#include <Arduino.h>
#include <WiFi.h>
#include <esp_http_server.h>
#include "usb_stream.h"
#include "web_page.h"

// ---------------- WiFi ----------------
static const char *WIFI_SSID = "shy";
static const char *WIFI_PASS = "12345678";
static const char *AP_SSID   = "ESP32S3-UVC";
static const char *AP_PASS   = "12345678";

// ---------------- frame store ----------------
#define JPEG_BUF_SIZE (64 * 1024)
static uint8_t  *s_jpeg_buf = nullptr;
static size_t    s_jpeg_len = 0;
static uint16_t  s_jpeg_w = 0, s_jpeg_h = 0;
static uint32_t  s_jpeg_seq = 0;
static SemaphoreHandle_t s_frame_mu = nullptr;

// ---------------- stats ----------------
static volatile uint32_t s_frames = 0;        // frames since last report
static volatile uint32_t s_total_frames = 0;  // frames since boot
static volatile uint32_t s_fps = 0;
static uint32_t s_last_report = 0;
static volatile bool s_connected = false;
static char s_ip[24] = "--";
static char s_mode[8] = "--";

// ---------------- UVC callbacks ----------------
static void camera_frame_cb(uvc_frame_t *frame, void *arg)
{
    s_frames++;
    s_total_frames++;
    s_jpeg_w = frame->width;
    s_jpeg_h = frame->height;

    if (frame->frame_format != UVC_FRAME_FORMAT_MJPEG) return;
    if (frame->data_bytes == 0 || frame->data_bytes > JPEG_BUF_SIZE) return;

    // Try-lock: if an HTTP handler is reading, drop this frame instead of
    // blocking the high-priority USB task.
    if (xSemaphoreTake(s_frame_mu, 0) == pdTRUE) {
        memcpy(s_jpeg_buf, frame->data, frame->data_bytes);
        s_jpeg_len = frame->data_bytes;
        s_jpeg_w   = frame->width;
        s_jpeg_h   = frame->height;
        s_jpeg_seq = frame->sequence;
        xSemaphoreGive(s_frame_mu);
    }
}

static void stream_state_cb(usb_stream_state_t state, void *arg)
{
    s_connected = (state == STREAM_CONNECTED);
    Serial.printf("[STREAM] state=%d\n", (int)state);
}

// ---------------- HTTP handlers ----------------
static esp_err_t h_index(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, INDEX_HTML, strlen(INDEX_HTML));
}

static esp_err_t h_status(httpd_req_t *req)
{
    char buf[256];
    int n = snprintf(buf, sizeof(buf),
        "{\"connected\":%s,\"w\":%u,\"h\":%u,\"fps\":%u,\"frames\":%u,"
        "\"ip\":\"%s\",\"mode\":\"%s\",\"uptime\":%u}",
        s_connected ? "true" : "false",
        (unsigned)s_jpeg_w, (unsigned)s_jpeg_h, (unsigned)s_fps,
        (unsigned)s_total_frames, s_ip, s_mode,
        (unsigned)(millis() / 1000));
    httpd_resp_set_type(req, "application/json; charset=utf-8");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, buf, n);
}

static esp_err_t h_capture(httpd_req_t *req)
{
    uint8_t *out = (uint8_t *)heap_caps_malloc(JPEG_BUF_SIZE, MALLOC_CAP_SPIRAM);
    if (!out) { httpd_resp_send_500(req); return ESP_FAIL; }

    size_t len = 0;
    uint16_t w = 0, h = 0;
    if (xSemaphoreTake(s_frame_mu, pdMS_TO_TICKS(1000)) == pdTRUE) {
        len = s_jpeg_len;
        w = s_jpeg_w; h = s_jpeg_h;
        if (len) memcpy(out, s_jpeg_buf, len);
        xSemaphoreGive(s_frame_mu);
    }
    if (!len) {
        free(out);
        httpd_resp_send_500(req);
        return ESP_FAIL;
    }

    httpd_resp_set_type(req, "image/jpeg");
    httpd_resp_set_hdr(req, "Content-Disposition", "inline; filename=capture.jpg");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    esp_err_t r = httpd_resp_send(req, (const char *)out, len);
    free(out);
    Serial.printf("[HTTP] capture %uB %ux%u\n", (unsigned)len, w, h);
    return r;
}

static const char *STREAM_TYPE =
    "multipart/x-mixed-replace;boundary=123456789000000000000987654321";
static const char *STREAM_BOUNDARY = "\r\n--123456789000000000000987654321\r\n";

static esp_err_t h_stream(httpd_req_t *req)
{
    uint8_t *out = (uint8_t *)heap_caps_malloc(JPEG_BUF_SIZE, MALLOC_CAP_SPIRAM);
    if (!out) { httpd_resp_send_500(req); return ESP_FAIL; }

    httpd_resp_set_type(req, STREAM_TYPE);
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");

    esp_err_t res = ESP_OK;
    uint32_t last_seq = 0;
    size_t len = 0;
    uint16_t w = 0, h = 0;

    while (true) {
        uint32_t seq = 0;
        if (xSemaphoreTake(s_frame_mu, pdMS_TO_TICKS(500)) == pdTRUE) {
            seq = s_jpeg_seq;
            if (seq != last_seq && s_jpeg_len) {
                len = s_jpeg_len;
                w = s_jpeg_w; h = s_jpeg_h;
                memcpy(out, s_jpeg_buf, len);
            }
            xSemaphoreGive(s_frame_mu);
        }

        if (seq != last_seq && len) {
            last_seq = seq;
            if ((res = httpd_resp_send_chunk(req, STREAM_BOUNDARY, strlen(STREAM_BOUNDARY))) != ESP_OK) break;
            char part[96];
            int hlen = snprintf(part, sizeof(part),
                                "Content-Type: image/jpeg\r\nContent-Length: %u\r\n"
                                "X-Resolution: %ux%u\r\n\r\n",
                                (unsigned)len, w, h);
            if ((res = httpd_resp_send_chunk(req, part, hlen)) != ESP_OK) break;
            if ((res = httpd_resp_send_chunk(req, (const char *)out, len)) != ESP_OK) break;
        } else {
            vTaskDelay(pdMS_TO_TICKS(20));   // no new frame yet
        }
    }

    free(out);
    Serial.printf("[HTTP] stream client left (0x%x)\n", (unsigned)res);
    return res;
}

static httpd_handle_t s_server = nullptr;

static void start_http_server()
{
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.max_uri_handlers = 8;
    cfg.max_open_sockets  = 6;
    cfg.stack_size = 8192;

    if (httpd_start(&s_server, &cfg) != ESP_OK) {
        Serial.println("[HTTP] start FAILED");
        return;
    }
    httpd_uri_t idx  = {"/",       HTTP_GET, h_index,   nullptr};
    httpd_uri_t cap  = {"/capture",HTTP_GET, h_capture, nullptr};
    httpd_uri_t strm = {"/stream", HTTP_GET, h_stream,  nullptr};
    httpd_uri_t stat = {"/status", HTTP_GET, h_status,  nullptr};
    httpd_register_uri_handler(s_server, &idx);
    httpd_register_uri_handler(s_server, &cap);
    httpd_register_uri_handler(s_server, &strm);
    httpd_register_uri_handler(s_server, &stat);
    Serial.printf("[HTTP] ready at http://%s/\n", s_ip);
}

// ---------------- setup / loop ----------------
void setup()
{
    Serial.begin(115200);
    delay(300);
    Serial.println("========== UVC WEB MONITOR ==========");

    s_frame_mu = xSemaphoreCreateMutex();
    s_jpeg_buf = (uint8_t *)heap_caps_malloc(JPEG_BUF_SIZE, MALLOC_CAP_SPIRAM);
    Serial.printf("[MEM] jpeg_buf=%p\n", s_jpeg_buf);

    // --- WiFi: STA first, fall back to AP ---
    WiFi.setSleep(false);
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    Serial.printf("[WiFi] connecting to %s", WIFI_SSID);
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 12000) {
        delay(300);
        Serial.print('.');
    }
    if (WiFi.status() == WL_CONNECTED) {
        snprintf(s_ip, sizeof(s_ip), "%s", WiFi.localIP().toString().c_str());
        strcpy(s_mode, "STA");
    } else {
        Serial.print(" [timeout -> AP]");
        WiFi.mode(WIFI_AP);
        WiFi.softAP(AP_SSID, AP_PASS);
        snprintf(s_ip, sizeof(s_ip), "%s", WiFi.softAPIP().toString().c_str());
        strcpy(s_mode, "AP");
    }
    Serial.printf("\n[WiFi] mode=%s ip=%s\n", s_mode, s_ip);

    // --- UVC stream ---
    const uint32_t buf_size = 55 * 1024;
    uint8_t *xfer_a = (uint8_t *)heap_caps_malloc(buf_size, MALLOC_CAP_SPIRAM);
    uint8_t *xfer_b = (uint8_t *)heap_caps_malloc(buf_size, MALLOC_CAP_SPIRAM);
    uint8_t *frame_buf = (uint8_t *)heap_caps_malloc(buf_size, MALLOC_CAP_SPIRAM);
    Serial.printf("[UVC] buffers a=%p b=%p frame=%p\n", xfer_a, xfer_b, frame_buf);

    uvc_config_t cfg = {};
    // 640x480: same JPEG bitrate from the camera but ~4x fewer pixels,
    // so each pixel carries more detail -> visibly sharper than 1280x720.
    cfg.frame_width = 640;
    cfg.frame_height = 480;
    cfg.frame_interval = FPS2INTERVAL(15);
    cfg.xfer_buffer_size = buf_size;
    cfg.xfer_buffer_a = xfer_a;
    cfg.xfer_buffer_b = xfer_b;
    cfg.frame_buffer_size = buf_size;
    cfg.frame_buffer = frame_buf;
    cfg.frame_cb = camera_frame_cb;
    cfg.frame_cb_arg = NULL;

    esp_err_t e = uvc_streaming_config(&cfg);
    Serial.printf("[UVC] uvc_streaming_config=0x%x\n", e);
    e = usb_streaming_state_register(stream_state_cb, NULL);
    Serial.printf("[UVC] state_register=0x%x\n", e);
    e = usb_streaming_start();
    Serial.printf("[UVC] streaming_start=0x%x\n", e);
    e = usb_streaming_connect_wait(10000);
    Serial.printf("[UVC] connect_wait=0x%x\n", e);
    s_connected = (e == ESP_OK);

    // --- Web server ---
    start_http_server();

    s_last_report = millis();
    Serial.println("[UVC] ready");
}

void loop()
{
    uint32_t now = millis();
    if (now - s_last_report >= 2000) {
        uint32_t dt = now - s_last_report;
        s_fps = s_frames * 1000 / dt;
        Serial.printf("[UVC] %ux%u fps=%u total=%u\n",
                      s_jpeg_w, s_jpeg_h, s_fps, (unsigned)s_total_frames);
        s_frames = 0;
        s_last_report = now;
    }
    delay(100);
}
