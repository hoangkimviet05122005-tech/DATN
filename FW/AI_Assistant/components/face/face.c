
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_log.h"

// Thư viện SSD1306 từ nopnop2002
#include "ssd1306.h"
#include "font8x8_basic.h"

static const char *TAG = "RobotEyes";

/* ============================================================
 * Cấu hình màn hình
 * ============================================================ */
#define OLED_WIDTH      128
#define OLED_HEIGHT     64
#include "define_parameter.h"


/* ============================================================
 * Tham số mắt
 * ============================================================ */
#define LEFT_EYE_X      32
#define RIGHT_EYE_X     96
#define EYES_Y          26
#define EYE_W           34
#define EYE_H           26
#define EYE_RADIUS      9
#define PUPIL_R         5
#define MOUTH_CX        64
#define MOUTH_Y         50

/* ============================================================
 * Trạng thái robot
 * ============================================================ */
typedef enum {
    STATE_IDLE = 0,
    STATE_BLINK,
    STATE_LOOK_LEFT,
    STATE_LOOK_RIGHT,
    STATE_TALKING,
    STATE_LISTENING,
    STATE_HAPPY,
} robot_state_t;

#include "face.h"
#include "button.h"
#include <stdatomic.h>

static _Atomic(const char *) status_text = "START";

void robot_status(const char *text)
{
    atomic_store(&status_text, text);
}

typedef struct {
    robot_state_t state;
    int  blink_frame;
    int  blink_counter;
    int  look_x;
    int  look_y;
    int  look_timer;
    int  talk_frame;
    int  listen_frame;
    int  happy_timer;
    bool is_talking;
    bool is_listening;
} face_t;

/* ============================================================
 * Frame buffer 128x64 bits
 * ============================================================ */
static uint8_t fb[OLED_WIDTH * OLED_HEIGHT / 8];

static SSD1306_t dev;

/* ============================================================
 * Frame buffer primitives
 * ============================================================ */
static inline void fb_clear(void) {
    memset(fb, 0, sizeof(fb));
}

static inline void fb_pixel(int x, int y, bool on) {
    if (x < 0 || x >= OLED_WIDTH || y < 0 || y >= OLED_HEIGHT) return;
    int i = x + (y / 8) * OLED_WIDTH;
    if (on) fb[i] |=  (1 << (y % 8));
    else    fb[i] &= ~(1 << (y % 8));
}

static void fb_fill_rect(int x, int y, int w, int h, bool on) {
    for (int dy = 0; dy < h; dy++)
        for (int dx = 0; dx < w; dx++)
            fb_pixel(x+dx, y+dy, on);
}

// Hình chữ nhật bo góc + tô đặc
static void fb_rounded_rect(int x, int y, int w, int h, int r, bool on) {
    if (w <= 0 || h <= 0) return;
    if (r > w/2) r = w/2;
    if (r > h/2) r = h/2;
    // Phần giữa
    fb_fill_rect(x+r, y,   w-2*r, h,   on);
    fb_fill_rect(x,   y+r, r,     h-2*r, on);
    fb_fill_rect(x+w-r, y+r, r,   h-2*r, on);
    // 4 góc bo tròn
    int cx_l = x+r, cx_r = x+w-r-1;
    int cy_t = y+r, cy_b = y+h-r-1;
    for (int dy = 0; dy <= r; dy++)
        for (int dx = 0; dx <= r; dx++)
            if (dx*dx + dy*dy <= r*r) {
                fb_pixel(cx_l-dx, cy_t-dy, on);
                fb_pixel(cx_r+dx, cy_t-dy, on);
                fb_pixel(cx_r+dx, cy_b+dy, on);
                fb_pixel(cx_l-dx, cy_b+dy, on);
            }
}

// Hình tròn tô đặc
static void fb_fill_circle(int cx, int cy, int r, bool on) {
    for (int dy = -r; dy <= r; dy++)
        for (int dx = -r; dx <= r; dx++)
            if (dx*dx + dy*dy <= r*r)
                fb_pixel(cx+dx, cy+dy, on);
}

/* ============================================================
 * Đẩy frame buffer lên OLED qua thư viện nopnop2002
 * ============================================================ */
static void fb_flush(void) {
    // Thư viện nopnop2002 dùng ssd1306_display_image để ghi từng page
    // Mỗi page = 8 hàng pixel, 128 bytes
    for (int page = 0; page < OLED_HEIGHT / 8; page++) {
        ssd1306_display_image(&dev, page, 0, &fb[page * OLED_WIDTH], OLED_WIDTH);
    }
}

/* ============================================================
 * Vẽ một mắt
 * cx, cy: tâm mắt
 * w, h  : kích thước (h=0 → nhắm)
 * px, py: độ lệch con ngươi
 * ============================================================ */
static void draw_eye(int cx, int cy, int w, int h, int r, int px, int py) {
    if (h < 2) {
        // Mắt nhắm = 2 đường ngang
        for (int dx = -w/2; dx <= w/2; dx++) {
            fb_pixel(cx+dx, cy,   true);
            fb_pixel(cx+dx, cy+1, true);
        }
        return;
    }
    // Nền trắng (mắt sáng)
    fb_rounded_rect(cx-w/2, cy-h/2, w, h, r, true);

    // Con ngươi đen
    int max_px = w/2 - PUPIL_R - 2;
    int max_py = h/2 - PUPIL_R - 2;
    if (px >  max_px) px =  max_px;
    if (px < -max_px) px = -max_px;
    if (py >  max_py) py =  max_py;
    if (py < -max_py) py = -max_py;
    fb_fill_circle(cx+px, cy+py, PUPIL_R, false);
    // Điểm sáng nhỏ trên con ngươi
    fb_pixel(cx+px+2, cy+py-2, true);
    fb_pixel(cx+px+3, cy+py-2, true);
}

/* ============================================================
 * Vẽ miệng
 * ============================================================ */
static void draw_mouth_neutral(int cx, int y) {
    for (int dx = -12; dx <= 12; dx++) {
        fb_pixel(cx+dx, y,   true);
        fb_pixel(cx+dx, y+1, true);
    }
}

static void draw_mouth_talk(int cx, int y, int frame) {
    // frame 0-5: mở dần rồi đóng
    int opens[] = {0, 3, 6, 9, 6, 3};
    int o = opens[frame % 6];
    int w = 22;
    fb_rounded_rect(cx-w/2, y-1, w, 4+o, 3, true);
    if (o > 2)
        fb_fill_rect(cx-w/2+3, y+2, w-6, o-1, false); // khoang tối bên trong
}

static void draw_mouth_happy(int cx, int y) {
    // Nụ cười cong lên
    for (int dx = -14; dx <= 14; dx++) {
        float n = (float)dx / 14.0f;
        int curve = (int)(6.0f * n * n);
        fb_pixel(cx+dx, y+curve,   true);
        fb_pixel(cx+dx, y+curve+1, true);
    }
    // Má hồng
    fb_fill_circle(cx-20, y+2, 3, true);
    fb_fill_circle(cx+20, y+2, 3, true);
}

static void draw_mouth_listen(int cx, int y, int frame) {
    // Miệng hơi cong, có dấu chấm nhịp nhàng
    for (int dx = -12; dx <= 12; dx++) {
        float n = (float)dx / 12.0f;
        int arch = (int)(2.0f * n * n);
        fb_pixel(cx+dx, y+arch,   true);
        fb_pixel(cx+dx, y+arch+1, true);
    }
    // 3 dấu chấm nhấp nháy theo nhịp
    for (int i = 0; i < 3; i++) {
        bool dot_on = ((frame / 5 + i) % 3 != 2);
        if (dot_on) fb_fill_circle(cx - 12 + i*12, y+6, 2, true);
    }
}

/* ============================================================
 * Hiệu ứng lắng nghe: thanh sóng âm 2 bên
 * ============================================================ */
static void draw_sound_waves(int frame) {
    // Biên độ dao động
    int bars[] = {4, 7, 5, 8, 4, 6, 3};
    int n = 7;
    for (int i = 0; i < 4; i++) {
        int amp = bars[(frame/3 + i) % n];
        // Trái
        int lx = 2 + i*4;
        fb_fill_rect(lx, EYES_Y-amp, 3, amp*2, true);
        // Phải
        int rx = OLED_WIDTH - 5 - i*4;
        fb_fill_rect(rx, EYES_Y-amp, 3, amp*2, true);
    }
}

/* ============================================================
 * Render toàn bộ khuôn mặt
 * ============================================================ */
static void render(face_t *f) {
    fb_clear();

    int w = EYE_W, h = EYE_H, r = EYE_RADIUS;
    int px = f->look_x, py = f->look_y;

    switch (f->state) {

    case STATE_BLINK: {
        // Frame 0-3: nhắm dần, 4-7: mở dần
        int hh;
        int bf = f->blink_frame;
        if (bf <= 3)      hh = EYE_H - bf * (EYE_H / 4);
        else              hh = (bf - 4) * (EYE_H / 4);
        if (hh < 2) hh = 2;
        draw_eye(LEFT_EYE_X,  EYES_Y, w, hh, r > hh/2 ? hh/2 : r, px, py);
        draw_eye(RIGHT_EYE_X, EYES_Y, w, hh, r > hh/2 ? hh/2 : r, px, py);
        draw_mouth_neutral(MOUTH_CX, MOUTH_Y);
        break;
    }

    case STATE_HAPPY:
        // Mắt híp cười (h giảm + cong lên)
        draw_eye(LEFT_EYE_X,  EYES_Y, w, EYE_H/2, 6, 0, 0);
        draw_eye(RIGHT_EYE_X, EYES_Y, w, EYE_H/2, 6, 0, 0);
        // Xoá nửa dưới để tạo hình cười
        fb_fill_rect(LEFT_EYE_X  - w/2, EYES_Y, w, EYE_H/2+2, false);
        fb_fill_rect(RIGHT_EYE_X - w/2, EYES_Y, w, EYE_H/2+2, false);
        draw_mouth_happy(MOUTH_CX, MOUTH_Y);
        break;

    case STATE_TALKING:
        draw_eye(LEFT_EYE_X,  EYES_Y, w, h, r, px, py);
        draw_eye(RIGHT_EYE_X, EYES_Y, w, h, r, px, py);
        draw_mouth_talk(MOUTH_CX, MOUTH_Y, f->talk_frame);
        break;

    case STATE_LISTENING:
        // Mắt nhìn hơi chú ý (nhỏ hơn chút, offset y lên trên)
        draw_eye(LEFT_EYE_X,  EYES_Y-1, w-2, h-2, r, 0, -2);
        draw_eye(RIGHT_EYE_X, EYES_Y-1, w-2, h-2, r, 0, -2);
        draw_mouth_listen(MOUTH_CX, MOUTH_Y, f->listen_frame);
        draw_sound_waves(f->listen_frame);
        break;

    default: // IDLE, LOOK_*
        draw_eye(LEFT_EYE_X,  EYES_Y, w, h, r, px, py);
        draw_eye(RIGHT_EYE_X, EYES_Y, w, h, r, px, py);
        draw_mouth_neutral(MOUTH_CX, MOUTH_Y);
        break;
    }

    char line[17];
    snprintf(line, sizeof(line), "%-10.10s %3d%%", atomic_load(&status_text), get_volume());
    for (int i = 0; line[i]; i++)
    {
        memcpy(&fb[i * 8], font8x8_basic_tr[(uint8_t)line[i] & 127], 8);
    }
    fb_flush();
}

/* ============================================================
 * Cập nhật trạng thái (gọi mỗi 33ms ≈ 30fps)
 * ============================================================ */
static void update(face_t *f) {
    // Ưu tiên: listening > talking > blink > random
    if (f->is_listening) {
        f->state = STATE_LISTENING;
        f->listen_frame++;
        f->look_x = f->look_y = 0;
        return;
    }
    if (f->is_talking) {
        f->state = STATE_TALKING;
        f->talk_frame = (f->talk_frame + 1) % 6;
        return;
    }
    if (f->state == STATE_HAPPY) {
        f->happy_timer--;
        if (f->happy_timer <= 0) f->state = STATE_IDLE;
        return;
    }
    if (f->state == STATE_BLINK) {
        f->blink_frame++;
        if (f->blink_frame >= 8) {
            f->state = STATE_IDLE;
            f->blink_frame = 0;
            f->blink_counter = 90 + rand() % 90;
        }
        return;
    }
    // Chớp mắt tự động
    if (--f->blink_counter <= 0) {
        f->state = STATE_BLINK;
        f->blink_frame = 0;
        return;
    }
    // Nhìn xung quanh ngẫu nhiên
    if (f->state == STATE_LOOK_LEFT || f->state == STATE_LOOK_RIGHT) {
        if (--f->look_timer <= 0) {
            // Trả về giữa dần
            f->look_x = f->look_x * 2 / 3;
            if (abs(f->look_x) < 2) { f->look_x = 0; f->state = STATE_IDLE; }
        }
        return;
    }
    if (f->state == STATE_IDLE) {
        int r = rand() % 250;
        if (r < 4) {
            f->state = STATE_LOOK_LEFT;
            f->look_x = -8; f->look_y = 0;
            f->look_timer = 25 + rand() % 25;
        } else if (r < 8) {
            f->state = STATE_LOOK_RIGHT;
            f->look_x = 8; f->look_y = 0;
            f->look_timer = 25 + rand() % 25;
        }
    }
}

/* ============================================================
 * Command Queue
 * ============================================================ */
typedef enum {
    CMD_TALK_START, CMD_TALK_STOP,
    CMD_LISTEN_START, CMD_LISTEN_STOP,
    CMD_HAPPY,
} cmd_t;

static QueueHandle_t q;

void face_init(void)
{
    q = xQueueCreate(16, sizeof(cmd_t));
    ESP_ERROR_CHECK(q ? ESP_OK : ESP_ERR_NO_MEM);
}

// API công khai - gọi từ task khác
void robot_talk_start(void)   { cmd_t c = CMD_TALK_START;   xQueueSend(q, &c, 0); }
void robot_talk_stop(void)    { cmd_t c = CMD_TALK_STOP;    xQueueSend(q, &c, 0); }
void robot_listen_start(void) { cmd_t c = CMD_LISTEN_START; xQueueSend(q, &c, 0); }
void robot_listen_stop(void)  { cmd_t c = CMD_LISTEN_STOP;  xQueueSend(q, &c, 0); }
void robot_happy(void)        { cmd_t c = CMD_HAPPY;        xQueueSend(q, &c, 0); }

/* ============================================================
 * Face Task (30 FPS)
 * ============================================================ */
void face_task(void *arg) {
    i2c_master_init(&dev, I2C_SDA_PIN, I2C_SCL_PIN, -1);
    ssd1306_init(&dev, OLED_WIDTH, OLED_HEIGHT);
    ssd1306_clear_screen(&dev, false);
    ssd1306_contrast(&dev, 0xFF);
    ESP_LOGI(TAG, "OLED initialized (%dx%d)", OLED_WIDTH, OLED_HEIGHT);

    face_t f = {
        .state         = STATE_IDLE,
        .blink_counter = 90,
        .blink_frame   = 0,
        .look_x = 0, .look_y = 0,
        .talk_frame    = 0,
        .listen_frame  = 0,
        .happy_timer   = 0,
        .is_talking    = false,
        .is_listening  = false,
    };

    cmd_t cmd;
    TickType_t last = xTaskGetTickCount();

    while (1) {
        while (xQueueReceive(q, &cmd, 0) == pdTRUE) {
            switch (cmd) {
            case CMD_TALK_START:   f.is_talking=true;  f.is_listening=false; break;
            case CMD_TALK_STOP:    f.is_talking=false; f.state=STATE_IDLE;   break;
            case CMD_LISTEN_START: f.is_listening=true; f.is_talking=false;
                                   f.listen_frame=0;                          break;
            case CMD_LISTEN_STOP:  f.is_listening=false; f.state=STATE_IDLE; break;
            case CMD_HAPPY:        f.state=STATE_HAPPY; f.happy_timer=60;
                                   f.is_talking=false; f.is_listening=false;  break;
            }
        }
        update(&f);
        render(&f);
        vTaskDelayUntil(&last, pdMS_TO_TICKS(33));
    }
}

