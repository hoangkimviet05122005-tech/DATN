#pragma once
#include <stddef.h>
#include "esp_err.h"

typedef void *httpd_handle_t;
enum {HTTP_GET, HTTP_POST};
typedef struct {
    void *user_ctx;
    const char *key, *door, *type, *body;
    size_t content_len, offset;
    int status;
    char response[512];
} httpd_req_t;
typedef struct {
    const char *uri;
    int method;
    esp_err_t (*handler)(httpd_req_t *);
    void *user_ctx;
} httpd_uri_t;
typedef struct {
    int server_port, stack_size, recv_wait_timeout, send_wait_timeout, lru_purge_enable;
} httpd_config_t;

#define HTTPD_DEFAULT_CONFIG() { .server_port = 80 }
#define httpd_resp_set_type(req,type) ((void)0)
#define httpd_resp_set_hdr(req,key,value) ((void)0)
#define httpd_stop(server) ((void)0)
int httpd_start(httpd_handle_t *server, httpd_config_t *config);
int httpd_register_uri_handler(httpd_handle_t server, const httpd_uri_t *api);
int httpd_req_get_hdr_value_str(httpd_req_t *req, const char *name, char *out, size_t size);
int httpd_req_recv(httpd_req_t *req, char *buf, size_t size);
void httpd_resp_set_status(httpd_req_t *req, const char *status);
int httpd_resp_sendstr(httpd_req_t *req, const char *body);
