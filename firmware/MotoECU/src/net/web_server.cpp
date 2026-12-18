#include "web_server.h"
#include "console.h"
#include "wifi_net.h"
#include "../config/build_flags.h"

#if FEATURE_WIFI || FEATURE_USB_NET
#include <esp_http_server.h>
#include <lwip/sockets.h>

#if __has_include("../web/web_assets.h")
#include "../web/web_assets.h"
#else
// Chưa đóng gói trang web (tools/web_pack/pack.py): phát một trang nhắc.
struct WebAsset { const char* path; const char* mime; const uint8_t* data; uint32_t len; bool gzip; };
static const char kNoWeb[] = "<!doctype html><meta charset=utf-8><title>Moto ECU</title><p>Firmware nay chua kem trang web. "
                             "Chay tools/web_pack/pack.py roi build lai.";
static const WebAsset kWebAssets[] = {{"/index.html", "text/html; charset=utf-8", (const uint8_t*)kNoWeb, sizeof(kNoWeb) - 1, false}};
static const char kWebTag[] = "\"none\"";
#endif

namespace moto {

static const int kMaxSockets = 7;
static const size_t kJobBytes = 736;   // đủ một thông điệp giao thức
static const int kJobs = 8;

static httpd_handle_t g_srv = nullptr;
static WsEvents g_ev;
static uint32_t g_usbIp = 0;

struct Job {
  volatile bool busy;
  bool droppable;
  int fd;
  uint16_t len;
  uint8_t data[kJobBytes];
};
static Job* g_jobs = nullptr;           // ở PSRAM
static portMUX_TYPE g_mux = portMUX_INITIALIZER_UNLOCKED;

// IPv4 của một đầu socket (httpd nghe IPv6, địa chỉ IPv4 nằm trong dạng ::ffff:a.b.c.d).
static uint32_t localIp(int fd) {
  struct sockaddr_in6 a = {};
  socklen_t l = sizeof a;
  if (getsockname(fd, (struct sockaddr*)&a, &l) != 0) return 0;
  if (a.sin6_family == AF_INET) return ((struct sockaddr_in*)&a)->sin_addr.s_addr;
  uint32_t v;
  memcpy(&v, &a.sin6_addr.s6_addr[12], 4);
  return v;
}

// Tin cậy = vào qua WiFi do thiết bị phát (đã biết mật khẩu) hoặc qua cáp USB mạng, VÀ trang do chính thiết bị phát
// (chặn trang web lạ trong trình duyệt lén nối tới thiết bị).
static bool trustedRequest(httpd_req_t* req) {
  uint32_t ip = localIp(httpd_req_to_sockfd(req));
  bool wired = (wifiApActive() && ip == (uint32_t)wifiApIp()) || (g_usbIp && ip == g_usbIp);
  if (!wired) return false;
  char origin[80] = "", host[64] = "";
  if (httpd_req_get_hdr_value_str(req, "Origin", origin, sizeof origin) != ESP_OK) return true;   // không phải trình duyệt
  httpd_req_get_hdr_value_str(req, "Host", host, sizeof host);
  const char* p = strstr(origin, "://");
  return p && host[0] && !strcasecmp(p + 3, host);
}

static esp_err_t wsHandler(httpd_req_t* req) {
  int fd = httpd_req_to_sockfd(req);
  if (req->method == HTTP_GET) {   // bắt tay xong
    g_ev.open(fd, trustedRequest(req));
    return ESP_OK;
  }
  httpd_ws_frame_t f = {};
  esp_err_t r = httpd_ws_recv_frame(req, &f, 0);
  if (r != ESP_OK) return r;
  uint8_t buf[256];
  if (f.len > sizeof buf) return ESP_FAIL;   // trang chỉ gửi các dòng ngắn
  f.payload = buf;
  r = httpd_ws_recv_frame(req, &f, sizeof buf);
  if (r != ESP_OK) return r;
  if (f.type == HTTPD_WS_TYPE_TEXT || f.type == HTTPD_WS_TYPE_BINARY) g_ev.data(fd, buf, f.len);
  return ESP_OK;
}

static esp_err_t notFound(httpd_req_t* req);

static esp_err_t fileHandler(httpd_req_t* req) {
  const char* uri = req->uri;
  size_t n = strcspn(uri, "?#");
  const WebAsset* hit = nullptr;
  for (const WebAsset& a : kWebAssets) {
    if ((n == 1 && !strcmp(a.path, "/index.html")) || (strlen(a.path) == n && !memcmp(a.path, uri, n))) { hit = &a; break; }
  }
  if (!hit) return notFound(req);
  char tag[24] = "";
  httpd_resp_set_hdr(req, "ETag", kWebTag);
  httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
  if (httpd_req_get_hdr_value_str(req, "If-None-Match", tag, sizeof tag) == ESP_OK && !strcmp(tag, kWebTag)) {
    httpd_resp_set_status(req, "304 Not Modified");
    return httpd_resp_send(req, nullptr, 0);
  }
  httpd_resp_set_type(req, hit->mime);
  if (hit->gzip) httpd_resp_set_hdr(req, "Content-Encoding", "gzip");
  return httpd_resp_send(req, (const char*)hit->data, hit->len);
}

// Máy vừa vào WiFi của thiết bị hỏi địa chỉ lạ (kiểm tra mạng) → dẫn về trang thiết bị.
static esp_err_t notFound(httpd_req_t* req) {
  if (wifiApActive()) {
    char url[40];
    snprintf(url, sizeof url, "http://%s/", wifiApIp().toString().c_str());
    httpd_resp_set_status(req, "302 Found");
    httpd_resp_set_hdr(req, "Location", url);
    return httpd_resp_send(req, "Moto ECU", HTTPD_RESP_USE_STRLEN);
  }
  httpd_resp_set_status(req, "404 Not Found");
  return httpd_resp_send(req, "404", HTTPD_RESP_USE_STRLEN);
}

static void onClose(httpd_handle_t, int fd) {
  if (httpd_ws_get_fd_info(g_srv, fd) == HTTPD_WS_CLIENT_WEBSOCKET) g_ev.closed(fd);   // kết nối tải trang thì không báo
  close(fd);
}

bool webStart(const WsEvents& ev, uint32_t usbNetIp) {
  g_ev = ev;
  g_usbIp = usbNetIp;
  if (g_srv) return true;
  if (!g_jobs) g_jobs = (Job*)ps_calloc(kJobs, sizeof(Job));
  if (!g_jobs) g_jobs = (Job*)calloc(kJobs, sizeof(Job));
  if (!g_jobs) return false;
  for (int i = 0; i < kJobs; i++) g_jobs[i].busy = false;
  httpd_config_t c = HTTPD_DEFAULT_CONFIG();
  c.max_open_sockets = kMaxSockets;
  c.lru_purge_enable = true;          // trình duyệt mở nhiều kết nối để tải tệp: đóng cái lâu không dùng
  c.stack_size = 6144;
  c.core_id = 0;
  c.task_priority = 3;
  c.send_wait_timeout = 3;
  c.uri_match_fn = httpd_uri_match_wildcard;
  c.close_fn = onClose;
  if (httpd_start(&g_srv, &c) != ESP_OK) return false;
  httpd_uri_t ws = {};
  ws.uri = "/ws";
  ws.method = HTTP_GET;
  ws.handler = wsHandler;
  ws.is_websocket = true;
  httpd_register_uri_handler(g_srv, &ws);
  httpd_uri_t any = {};
  any.uri = "/*";
  any.method = HTTP_GET;
  any.handler = fileHandler;
  httpd_register_uri_handler(g_srv, &any);
  return true;
}

static void sendJob(void* arg) {
  Job* j = (Job*)arg;
  httpd_ws_frame_t f = {};
  f.type = HTTPD_WS_TYPE_BINARY;
  f.payload = j->data;
  f.len = j->len;
  if (httpd_ws_send_frame_async(g_srv, j->fd, &f) != ESP_OK) httpd_sess_trigger_close(g_srv, j->fd);
  j->busy = false;
}

bool webSend(int fd, const uint8_t* d, size_t n, bool droppable) {
  if (!g_srv || n > kJobBytes) return false;
  Job* j = nullptr;
  portENTER_CRITICAL(&g_mux);
  bool pending = false;
  for (int i = 0; i < kJobs; i++) {
    if (g_jobs[i].busy) pending = pending || (g_jobs[i].fd == fd && g_jobs[i].droppable);
    else if (!j) j = &g_jobs[i];
  }
  if (droppable && pending) j = nullptr;   // khung số trước còn đang gửi: bỏ khung này
  if (j) j->busy = true;
  portEXIT_CRITICAL(&g_mux);
  if (!j) return false;
  j->fd = fd;
  j->droppable = droppable;
  j->len = (uint16_t)n;
  memcpy(j->data, d, n);
  if (httpd_queue_work(g_srv, sendJob, j) != ESP_OK) { j->busy = false; return false; }
  return true;
}

// httpd_stop đóng mọi kết nối và gọi onClose (g_srv còn nguyên lúc đó nên vẫn báo được WebSocket nào đã đóng).
void webStop() {
  if (!g_srv) return;
  httpd_stop(g_srv);
  g_srv = nullptr;
  if (g_jobs) for (int i = 0; i < kJobs; i++) g_jobs[i].busy = false;   // việc gửi đang xếp hàng đã bị hủy
}
bool webRunning() { return g_srv != nullptr; }
void webClose(int fd) { if (g_srv) httpd_sess_trigger_close(g_srv, fd); }

}  // namespace moto

#else
namespace moto {
bool webStart(const WsEvents&, uint32_t) { return false; }
bool webSend(int, const uint8_t*, size_t, bool) { return false; }
void webStop() {}
bool webRunning() { return false; }
void webClose(int) {}
}  // namespace moto
#endif
