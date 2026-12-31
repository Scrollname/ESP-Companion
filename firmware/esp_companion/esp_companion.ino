// Media remote: poses as a Bangle.js watch for Gadgetbridge
#include <lvgl.h>
#include <sys/time.h>
#include <Preferences.h>
#include "esp_lcd_touch_axs5106l.h"

// #define DIRECT_RENDER_MODE // Uncomment to enable full frame buffer

#include <Arduino_GFX_Library.h>

#define ROTATION 1   // landscape; use 3 to flip 180 degrees
// #define ROTATION 1
// #define ROTATION 2
// #define ROTATION 3


#define GFX_BL 46

#define Touch_I2C_SDA 42
#define Touch_I2C_SCL 41
#define Touch_RST     47
#define Touch_INT     48

Arduino_DataBus *bus = new Arduino_ESP32SPI(45 /* DC */, 21 /* CS */, 38 /* SCK */, 39 /* MOSI */);

Arduino_GFX *gfx = new Arduino_ST7789(
  bus, 40 /* RST */, 0 /* rotation */, false /* IPS */,
  172 /* width */, 320 /* height */,
  34 /*col_offset1*/, 0 /*uint8_t row_offset1*/,
  34 /*col_offset2*/, 0 /*row_offset2*/);

void lcd_reg_init(void) {
  static const uint8_t init_operations[] = {
    BEGIN_WRITE,
    WRITE_COMMAND_8, 0x11,  // 2: Out of sleep mode, no args, w/delay
    END_WRITE,
    DELAY, 120,

    BEGIN_WRITE,
    WRITE_C8_D16, 0xDF, 0x98, 0x53,
    WRITE_C8_D8, 0xB2, 0x23, 

    WRITE_COMMAND_8, 0xB7,
    WRITE_BYTES, 4,
    0x00, 0x47, 0x00, 0x6F,

    WRITE_COMMAND_8, 0xBB,
    WRITE_BYTES, 6,
    0x1C, 0x1A, 0x55, 0x73, 0x63, 0xF0,

    WRITE_C8_D16, 0xC0, 0x44, 0xA4,
    WRITE_C8_D8, 0xC1, 0x16, 

    WRITE_COMMAND_8, 0xC3,
    WRITE_BYTES, 8,
    0x7D, 0x07, 0x14, 0x06, 0xCF, 0x71, 0x72, 0x77,

    WRITE_COMMAND_8, 0xC4,
    WRITE_BYTES, 12,
    0x00, 0x00, 0xA0, 0x79, 0x0B, 0x0A, 0x16, 0x79, 0x0B, 0x0A, 0x16, 0x82,

    WRITE_COMMAND_8, 0xC8,
    WRITE_BYTES, 32,
    0x3F, 0x32, 0x29, 0x29, 0x27, 0x2B, 0x27, 0x28, 0x28, 0x26, 0x25, 0x17, 0x12, 0x0D, 0x04, 0x00, 0x3F, 0x32, 0x29, 0x29, 0x27, 0x2B, 0x27, 0x28, 0x28, 0x26, 0x25, 0x17, 0x12, 0x0D, 0x04, 0x00,

    WRITE_COMMAND_8, 0xD0,
    WRITE_BYTES, 5,
    0x04, 0x06, 0x6B, 0x0F, 0x00,

    WRITE_C8_D16, 0xD7, 0x00, 0x30,
    WRITE_C8_D8, 0xE6, 0x14, 
    WRITE_C8_D8, 0xDE, 0x01, 

    WRITE_COMMAND_8, 0xB7,
    WRITE_BYTES, 5,
    0x03, 0x13, 0xEF, 0x35, 0x35,

    WRITE_COMMAND_8, 0xC1,
    WRITE_BYTES, 3,
    0x14, 0x15, 0xC0,

    WRITE_C8_D16, 0xC2, 0x06, 0x3A,
    WRITE_C8_D16, 0xC4, 0x72, 0x12,
    WRITE_C8_D8, 0xBE, 0x00, 
    WRITE_C8_D8, 0xDE, 0x02, 

    WRITE_COMMAND_8, 0xE5,
    WRITE_BYTES, 3,
    0x00, 0x02, 0x00,

    WRITE_COMMAND_8, 0xE5,
    WRITE_BYTES, 3,
    0x01, 0x02, 0x00,

    WRITE_C8_D8, 0xDE, 0x00, 
    WRITE_C8_D8, 0x35, 0x00, 
    WRITE_C8_D8, 0x3A, 0x05, 

    WRITE_COMMAND_8, 0x2A,
    WRITE_BYTES, 4,
    0x00, 0x22, 0x00, 0xCD,

    WRITE_COMMAND_8, 0x2B,
    WRITE_BYTES, 4,
    0x00, 0x00, 0x01, 0x3F,

    WRITE_C8_D8, 0xDE, 0x02, 

    WRITE_COMMAND_8, 0xE5,
    WRITE_BYTES, 3,
    0x00, 0x02, 0x00,
    
    WRITE_C8_D8, 0xDE, 0x00, 
    WRITE_C8_D8, 0x36, 0x00,
    WRITE_COMMAND_8, 0x21,
    END_WRITE,
    
    DELAY, 10,

    BEGIN_WRITE,
    WRITE_COMMAND_8, 0x29,  // 5: Main screen turn on, no args, w/delay
    END_WRITE
  };
  bus->batchOperation(init_operations, sizeof(init_operations));
}

uint32_t screenWidth;
uint32_t screenHeight;
uint32_t bufSize;
lv_disp_draw_buf_t draw_buf;
lv_color_t *disp_draw_buf;
lv_disp_drv_t disp_drv;

#if LV_USE_LOG != 0
/* Serial debugging */
void my_print(const char *buf)
{
  Serial.printf(buf);
  Serial.flush();
}
#endif

/* Display flushing */
void my_disp_flush(lv_disp_drv_t *disp_drv, const lv_area_t *area, lv_color_t *color_p)
{
#ifndef DIRECT_RENDER_MODE
  uint32_t w = (area->x2 - area->x1 + 1);
  uint32_t h = (area->y2 - area->y1 + 1);

#if (LV_COLOR_16_SWAP != 0)
  gfx->draw16bitBeRGBBitmap(area->x1, area->y1, (uint16_t *)&color_p->full, w, h);
#else
  gfx->draw16bitRGBBitmap(area->x1, area->y1, (uint16_t *)&color_p->full, w, h);
#endif
#endif // #ifndef DIRECT_RENDER_MODE

  lv_disp_flush_ready(disp_drv);
}

/*Read the touchpad*/
int pressStartX = 0, pressStartY = 0;
bool asleep = false;
bool pcManualSleep = false;
void wake();
void touchpad_read_cb(lv_indev_drv_t *indev_drv, lv_indev_data_t *data)
{
  touch_data_t touch_data;
  // uint16_t touchpad_x[1] = { 0 };
  // uint16_t touchpad_y[1] = { 0 };
  uint8_t touchpad_cnt = 0;

  /* Read touch controller data */
  // esp_lcd_touch_read_data(touch_handle);
  bsp_touch_read();
  /* Get coordinates */
  // bool touchpad_pressed = esp_lcd_touch_get_coordinates(touch_handle, touchpad_x, touchpad_y, NULL, &touchpad_cnt, 1);
  bool touchpad_pressed = bsp_touch_get_coordinates(&touch_data);

  if (touchpad_pressed) {
    data->point.x = touch_data.coords[0].x;
    data->point.y = touch_data.coords[0].y;
    data->state = LV_INDEV_STATE_PRESSED;
    // printf("x:%03d, y:%03d\r\n", touchpad_x[0], touchpad_y[0]);
  } else {
    data->state = LV_INDEV_STATE_RELEASED;
  }
  // The touch that wakes the screen must not click anything
  static bool swallow = false;
  bool touched = data->state == LV_INDEV_STATE_PR;
  if (asleep && touched) { wake(); swallow = true; }
  if (swallow) {
    if (!touched) swallow = false;
    data->state = LV_INDEV_STATE_REL;
    lv_disp_trig_activity(NULL);
  }
  static bool wasDown = false;
  bool down = data->state == LV_INDEV_STATE_PR;
  if (down && !wasDown) { pressStartX = data->point.x; pressStartY = data->point.y; }
  wasDown = down;
}

// Nordic UART service, used by Bangle.js
lv_obj_t *statusLabel, *titleLabel, *artistLabel, *playBtn;
bool playing = false;
lv_obj_t *progressBg = nullptr, *progressFill, *posLabel, *durLabel, *volLabel;
int trackDur = 0, trackPos = 0;   // seconds
uint32_t posStamp = 0;            // when trackPos was set

float tzHours = 0;
lv_obj_t *homeScr, *mediaScr;
lv_obj_t *clockLabel, *dateLabel, *homeStatus;
extern "C" const lv_font_t inter_16, inter_20, inter_48, jp_16, jp_20;
lv_font_t fontBody, fontTitle, fontJpBody, fontJpTitle;   // Inter -> JP -> LVGL icons
lv_obj_t *settingsScr, *brightLabel;
bool monoUi = false;
lv_obj_t *sleepBtn = nullptr, *sleepIco = nullptr;
lv_obj_t *drawerNamesBtn = nullptr, *drawerNamesIco = nullptr;
lv_obj_t *mediaStyleBtn = nullptr, *mediaStyleIco = nullptr;
lv_obj_t *monoUiBtn = nullptr, *monoUiIco = nullptr, *monoUiValue = nullptr;
void settingsUpdate();
void refreshMonoApps();
Preferences prefs;
int brightness = 160;            // 10..255
lv_obj_t *drawerScr;
int iconScale = 100;             // play/pause pop animation, in %
lv_obj_t *pcScr, *monScr, *fullScr, *pcState, *fullPanel;
extern "C" const lv_font_t mono_12;
struct PcStats {
  int cpu, cpuTemp, gpu, gpuTemp;
  int ramUsed, ramTotal;    // GB x10
  int diskUsed, diskTotal;  // GB
  int vramUsed, vramTotal;  // MB
  int cores, core[32];
} pc;
uint8_t cpuHist[60], gpuHist[60];  // newest last
int fullMode = 0;                  // 0 cpu, 1 mem, 2 gpu
uint32_t lastPc = 0;             // when the PC last sent data
bool pcActive = false;
lv_obj_t *sleepValue, *drawerNamesValue = NULL, *drawerGrid = NULL;
bool drawerNames = false;
void populateDrawer();
const int SLEEP_SECS[] = {15, 30, 60, 0};
const char *SLEEP_TEXT[] = {"15 s", "30 s", "1 min", "Never"};
int sleepChoice = 1;
lv_obj_t *lookScr, *dial;
lv_obj_t *lookValue[5];
lv_obj_t *lookBtn[5], *lookFaceTxt = nullptr, *lookFaceDial = nullptr;
lv_obj_t *lookFaceH = nullptr, *lookFaceM = nullptr;
lv_obj_t *lookSecLbl = nullptr, *lookPosFrame = nullptr, *lookPosDot = nullptr, *lookInfoSub = nullptr;
// Look settings: analog face, seconds, analog position, side info
int look[5] = {1, 0, 2, 2, 0};
const char *LOOK_KEYS[] = {"face", "secs", "pos", "info", "dsize"};
const char *LOOK_NAMES[] = {"Face", "Seconds", "Analog position", "Side info", "Date size"};
const int LOOK_COUNT[] = {2, 2, 3, 3, 3};
const char *LOOK_TEXT[5][3] = {{"Digital", "Analog"}, {"Off", "On"},
                               {"Center", "Left", "Right"}, {"Date", "Time", "Both"},
                               {"Small", "Medium", "Large"}};
lv_obj_t *parentScr;             // where "back" goes from an app
lv_obj_t *dcScr, *timerScr, *osuScr;
bool dcBack();
bool tmrBack();
bool monBack();
bool osuBack();
void osuCloseSheet();
bool osuHandleSwipe(lv_dir_t dir);
void osuParse(const char *line);
void osuRefresh();
void buildOsu();
void monApplyTheme();
void closeAppSheets(lv_obj_t *from);
bool handleAppSheetSwipe(lv_obj_t *now, lv_dir_t dir);
bool timerKeepAwake();

int currentPos() {
  int pos = trackPos + (playing ? (millis() - posStamp) / 1000 : 0);
  return trackDur > 0 && pos > trackDur ? trackDur : pos;
}

void setPos(int pos) { trackPos = pos; posStamp = millis(); }

lv_obj_t *mediaCardPanel = nullptr;
lv_obj_t *mediaPlayPill = nullptr;
lv_obj_t *mediaPlayPillIcon = nullptr;
lv_obj_t *mediaTrackBar = nullptr;
lv_obj_t *mediaTrackFill = nullptr;
lv_obj_t *mediaTrackKnob = nullptr;
lv_obj_t *mediaPrevBtn = nullptr;
lv_obj_t *mediaNextBtn = nullptr;
lv_obj_t *mediaStyleValue = nullptr;
lv_obj_t *mediaOptPanel = nullptr;
lv_obj_t *mediaOptStyleBtn = nullptr, *mediaOptStyleIco = nullptr;
lv_obj_t *mediaOptArtBtn = nullptr, *mediaOptArtIco = nullptr;
lv_obj_t *mediaOptScrollBtn = nullptr, *mediaOptScrollIco = nullptr;
lv_obj_t *mediaOptFullBtn = nullptr, *mediaOptFullOuter = nullptr, *mediaOptFullInner = nullptr;
bool mediaOptOpen = false;
int mediaArtMode = 0;  // 0 Dim, 1 Bright, 2 Off
bool mediaScroll = false, mediaFull = true;
uint32_t artBtnBg = 0xFFFFFF, artBtnPress = 0xCCCCCC, artBtnFg = 0x111111;
bool artHasColor = false;
void showMediaOpts(bool open);
void mediaOptUpdate();
void applyMediaPillColor();

void updateProgress(lv_timer_t *) {
  int pos = currentPos();
  int w = trackDur > 0 ? pos * 280 / trackDur : 0;
  lv_obj_set_width(progressFill, w);
  if (mediaTrackFill && mediaTrackKnob && mediaTrackBar) {
    int bw = lv_obj_get_width(mediaTrackBar);
    int cw = trackDur > 0 ? (pos * bw) / trackDur : 0;
    cw = constrain(cw, 0, bw);
    lv_obj_set_width(mediaTrackFill, cw);
    lv_obj_align_to(mediaTrackKnob, mediaTrackBar, LV_ALIGN_LEFT_MID, cw - 3, 0);
  }
  lv_label_set_text_fmt(posLabel, "%d:%02d", pos / 60, pos % 60);
  lv_label_set_text_fmt(durLabel, "%d:%02d", trackDur / 60, trackDur % 60);
}

void scaleIcon(void *obj, int32_t v) {
  iconScale = v;
  lv_obj_invalidate((lv_obj_t *)obj);
}

void showPlaying(bool p) {
  if (p == playing) { setPos(currentPos()); return; }
  setPos(currentPos());  // freeze or restart the clock
  playing = p;
  if (mediaPlayPillIcon) lv_label_set_text(mediaPlayPillIcon, p ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY);
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, playBtn);
  lv_anim_set_exec_cb(&a, scaleIcon);
  lv_anim_set_values(&a, 60, 100);
  lv_anim_set_time(&a, 250);
  lv_anim_set_path_cb(&a, lv_anim_path_overshoot);
  lv_anim_start(&a);
}

// ---------- Notifications ----------
lv_obj_t *makeScreen() {
  lv_obj_t *scr = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scr, lv_color_black(), 0);
  lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
  return scr;
}

// Rounded dark gray card, iOS style
lv_obj_t *makeBox(lv_obj_t *parent, int w, int h) {
  lv_obj_t *box = lv_obj_create(parent);
  lv_obj_remove_style_all(box);
  lv_obj_set_size(box, w, h);
  lv_obj_set_style_bg_color(box, lv_color_hex(0x1C1C1E), 0);
  lv_obj_set_style_bg_color(box, lv_color_hex(0x48484A), LV_STATE_PRESSED);
  lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(box, 16, 0);
  lv_obj_set_style_text_color(box, lv_color_white(), 0);
  lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
  return box;
}

int screenLevel(lv_obj_t *scr) {
  if (scr == fullScr) return 4;
  if (scr == homeScr) return 0;
  if (scr == drawerScr) return 1;
  if (scr == monScr) return 3;
  return 2;
}

// Switch screens with a slide
void applyMediaUi();

void nav(lv_obj_t *to) {
  lv_obj_t *from = lv_scr_act();
  if (to == from) return;
  if (screenLevel(to) == 2 && (screenLevel(from) < 2 || (from == pcScr && to == dcScr))) parentScr = from;
  lv_scr_load_anim_t anim;
  if (from == homeScr && to == drawerScr) anim = LV_SCR_LOAD_ANIM_OVER_TOP;
  else if (from == drawerScr && to == homeScr) anim = LV_SCR_LOAD_ANIM_OUT_BOTTOM;
  else if (from == homeScr && to == pcScr) anim = LV_SCR_LOAD_ANIM_OVER_RIGHT;
  else if (screenLevel(to) > screenLevel(from) || (from == pcScr && (to == dcScr || to == mediaScr))) anim = LV_SCR_LOAD_ANIM_OVER_LEFT;
  else anim = LV_SCR_LOAD_ANIM_OUT_RIGHT;
  if (from == mediaScr && mediaOptOpen) showMediaOpts(false);
  closeAppSheets(from);
  if (to == mediaScr) applyMediaUi();
  lv_scr_load_anim(to, anim, 250, 0, false);
}

bool mediaFromPc = false;
void goBack() {
  lv_obj_t *now = lv_scr_act();
  if (now == homeScr) return;
  if (now == fullScr) nav(monScr);
  else if (now == monScr && monBack()) return;
  else if (now == monScr) nav(pcScr);
  else if (now == osuScr && osuBack()) return;
  else if (now == osuScr) nav(pcScr);
  else if (now == mediaScr && mediaOptOpen) { showMediaOpts(false); return; }
  else if (now == mediaScr && mediaFromPc) { mediaFromPc = false; nav(pcScr); }
  else if (now == pcScr) nav(homeScr);
  else if (now == dcScr && dcBack()) return;
  else if (now == timerScr && tmrBack()) return;
  else if (now == drawerScr) nav(homeScr);
  else nav(parentScr ? parentScr : homeScr);
}

// Right swipe that starts at the left edge = back
bool isBackSwipe(lv_dir_t dir) { return dir == LV_DIR_RIGHT && pressStartX < 35; }

void onBackSwipe(lv_event_t *) {
  lv_dir_t dir = lv_indev_get_gesture_dir(lv_indev_get_act());
  lv_obj_t *now = lv_scr_act();
  if (handleAppSheetSwipe(now, dir)) return;
  // Notifications also close with a swipe up from the bottom edge
  bool bottomUp = dir == LV_DIR_TOP && pressStartY > 140 && now == drawerScr;
  if (!bottomUp && !isBackSwipe(dir)) return;
  if (bottomUp && now == drawerScr) {  // slide away upwards
    lv_indev_wait_release(lv_indev_get_act());
    lv_scr_load_anim(homeScr, LV_SCR_LOAD_ANIM_OUT_TOP, 250, 0, false);
    return;
  }
  lv_indev_wait_release(lv_indev_get_act());
  goBack();
}

lv_obj_t *boxLabel(lv_obj_t *box, const String &text) {
  lv_obj_t *label = lv_label_create(box);
  lv_label_set_text(label, text.c_str());
  lv_obj_center(label);
  return label;
}

void goTo(lv_event_t *e) {
  lv_obj_t *dst = *(lv_obj_t **)lv_event_get_user_data(e);
  if (dst == mediaScr) mediaFromPc = false;
  nav(dst);
}

// PC clock sync line: TIME:<utc_epoch>|<tz_offset_sec>
void pcTimeParse(const char *line) {
  if (strncmp(line, "TIME:", 5) != 0) return;
  const char *p = line + 5;
  long long epoch = atoll(p);
  if (epoch < 1000000000LL) return;
  const char *sep = strchr(p, '|');
  const char *sep2 = sep ? strchr(sep + 1, '|') : NULL;
  suseconds_t usec = sep2 ? (suseconds_t)atol(sep2 + 1) : 0;
  timeval tv = {(time_t)epoch, usec};
  settimeofday(&tv, NULL);
  if (sep) tzHours = atoi(sep + 1) / 3600.0f;
}

// ---------- Clock faces ----------
bool localTime(tm &t) {
  time_t now = time(NULL);
  if (now < 1000000000) return false;  // not set yet
  now += (time_t)(tzHours * 3600);
  gmtime_r(&now, &t);
  return true;
}

void setText(lv_obj_t *label, const char *text) {
  if (strcmp(lv_label_get_text(label), text)) lv_label_set_text(label, text);
}

// One hand or tick; angle in degrees clockwise from 12
void dialLine(lv_draw_ctx_t *ctx, int cx, int cy, float deg, int from, int to, int width, uint32_t color) {
  lv_draw_line_dsc_t dsc;
  lv_draw_line_dsc_init(&dsc);
  dsc.color = lv_color_hex(color);
  dsc.width = width;
  dsc.round_start = dsc.round_end = 1;
  float r = deg * DEG_TO_RAD;
  lv_point_t a = {(lv_coord_t)(cx + sinf(r) * from), (lv_coord_t)(cy - cosf(r) * from)};
  lv_point_t b = {(lv_coord_t)(cx + sinf(r) * to), (lv_coord_t)(cy - cosf(r) * to)};
  lv_draw_line(ctx, &dsc, &a, &b);
}

void drawDial(lv_event_t *e) {
  lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
  lv_area_t area;
  lv_obj_get_coords(lv_event_get_target(e), &area);
  int cx = (area.x1 + area.x2) / 2, cy = (area.y1 + area.y2) / 2;
  int r = lv_area_get_width(&area) / 2 - 2;
  for (int i = 0; i < 12; i++)
    dialLine(ctx, cx, cy, i * 30, r - (i % 3 ? 5 : 10), r, i % 3 ? 2 : 3, i % 3 ? 0x8E8E93 : 0xFFFFFF);
  tm t;
  if (!localTime(t)) return;
  dialLine(ctx, cx, cy, (t.tm_hour % 12) * 30 + t.tm_min * 0.5f, 0, r * 50 / 100, 6, 0xFFFFFF);
  dialLine(ctx, cx, cy, t.tm_min * 6 + t.tm_sec * 0.1f, 0, r * 76 / 100, 4, 0xFFFFFF);
  if (look[1]) dialLine(ctx, cx, cy, t.tm_sec * 6, -12, r * 86 / 100, 2, 0x8E8E93);
  dialLine(ctx, cx, cy, 0, 0, 1, 8, 0xFFFFFF);  // center dot
}

void place(lv_obj_t *obj, bool show, int x, int y, int w) {
  if (!show) { lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN); return; }
  lv_obj_clear_flag(obj, LV_OBJ_FLAG_HIDDEN);
  lv_obj_set_width(obj, w);
  lv_obj_align(obj, LV_ALIGN_TOP_LEFT, x, y);
}

void updateClock(lv_timer_t *);

// Arrange the home screen for the chosen look
void applyFace() {
  bool analog = look[0], secs = look[1];
  int pos = look[2], info = look[3];
  lv_obj_set_style_text_font(clockLabel, &inter_48, 0);
  const lv_font_t *dateFonts[] = {&fontBody, &fontTitle, &lv_font_montserrat_24};
  lv_obj_set_style_text_font(dateLabel, dateFonts[look[4]], 0);
  if (!analog) {
    place(dial, false, 0, 0, 0);
    place(clockLabel, true, 0, 40, 320);
    place(dateLabel, true, 0, 92, 320);
    place(homeStatus, true, 20, 132, 280);
  } else if (pos == 0) {  // only the clock
    place(dial, true, 80, 6, 160);
    lv_obj_set_height(dial, 160);
    place(clockLabel, false, 0, 0, 0);
    place(dateLabel, false, 0, 0, 0);
    place(homeStatus, false, 0, 0, 0);
  } else {
    int side = pos == 1 ? 164 : 6;  // x of the text column
    bool date = info != 1, clock = info != 0;
    place(dial, true, pos == 1 ? 6 : 164, 11, 150);
    lv_obj_set_height(dial, 150);
    // the large font is too wide for the column when seconds are shown
    if (secs) lv_obj_set_style_text_font(clockLabel, &fontTitle, 0);
    place(clockLabel, clock, side, date ? 30 : 56, 150);
    place(dateLabel, date, side, clock ? 86 : 60, 150);
    place(homeStatus, true, side, 140, 150);
  }
  updateClock(NULL);
  lv_obj_invalidate(homeScr);
}

void showLook() {
  bool analog = look[0] != 0;
  bool secs = look[1] != 0;
  int pos = look[2], info = look[3], dsize = look[4];

  if (lookBtn[0]) {
    lv_obj_set_style_bg_color(lookBtn[0], lv_color_hex(analog ? 0xFFFFFF : 0x1C1C1E), 0);
    if (analog) {
      lv_obj_add_flag(lookFaceTxt, LV_OBJ_FLAG_HIDDEN);
      lv_obj_clear_flag(lookFaceDial, LV_OBJ_FLAG_HIDDEN);
      lv_obj_set_style_border_color(lookFaceDial, lv_color_hex(0x111111), 0);
      lv_obj_set_style_bg_color(lookFaceH, lv_color_hex(0x111111), 0);
      lv_obj_set_style_bg_color(lookFaceM, lv_color_hex(0x111111), 0);
    } else {
      lv_obj_clear_flag(lookFaceTxt, LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(lookFaceDial, LV_OBJ_FLAG_HIDDEN);
      lv_obj_set_style_text_color(lookFaceTxt, lv_color_hex(0xFFFFFF), 0);
    }
  }
  if (lookBtn[1]) {
    lv_obj_set_style_bg_color(lookBtn[1], lv_color_hex(secs ? 0xFFFFFF : 0x1C1C1E), 0);
    lv_obj_set_style_text_color(lookSecLbl, lv_color_hex(secs ? 0x111111 : 0x6E6E73), 0);
  }
  if (lookBtn[2]) {
    uint32_t bg = pos == 0 ? 0x1C1C1E : pos == 1 ? 0x48484A : 0xFFFFFF;
    uint32_t fg = pos == 2 ? 0x111111 : 0xFFFFFF;
    lv_obj_set_style_bg_color(lookBtn[2], lv_color_hex(bg), 0);
    lv_obj_set_style_opa(lookBtn[2], analog ? LV_OPA_COVER : LV_OPA_40, 0);
    lv_obj_set_style_border_color(lookPosFrame, lv_color_hex(fg), 0);
    lv_obj_set_style_bg_color(lookPosDot, lv_color_hex(fg), 0);
    if (pos == 0) lv_obj_align(lookPosDot, LV_ALIGN_CENTER, 0, 0);
    else if (pos == 1) lv_obj_align(lookPosDot, LV_ALIGN_LEFT_MID, 5, 0);
    else lv_obj_align(lookPosDot, LV_ALIGN_RIGHT_MID, -5, 0);
  }
  if (lookBtn[3]) {
    uint32_t bg = info == 2 ? 0xFFFFFF : info == 1 ? 0x48484A : 0x1C1C1E;
    uint32_t fg = info == 2 ? 0x111111 : 0xFFFFFF;
    uint32_t sub = info == 2 ? 0x555555 : 0x8E8E93;
    lv_obj_set_style_bg_color(lookBtn[3], lv_color_hex(bg), 0);
    lv_obj_set_style_opa(lookBtn[3], (analog && pos != 0) ? LV_OPA_COVER : LV_OPA_40, 0);
    lv_obj_set_style_text_color(lookInfoSub, lv_color_hex(sub), 0);
    lv_label_set_text(lookValue[3], LOOK_TEXT[3][info]);
    lv_obj_set_style_text_color(lookValue[3], lv_color_hex(fg), 0);
  }
  if (lookBtn[4]) {
    const lv_font_t *szFonts[] = {&fontBody, &fontTitle, &lv_font_montserrat_24};
    uint32_t bg = dsize == 2 ? 0xFFFFFF : dsize == 1 ? 0x48484A : 0x1C1C1E;
    uint32_t fg = dsize == 2 ? 0x111111 : 0xFFFFFF;
    lv_obj_set_style_bg_color(lookBtn[4], lv_color_hex(bg), 0);
    lv_obj_set_style_text_font(lookValue[4], szFonts[dsize], 0);
    lv_obj_set_style_text_color(lookValue[4], lv_color_hex(fg), 0);
    lv_obj_center(lookValue[4]);
  }
}

void onLook(lv_event_t *e) {
  int i = (intptr_t)lv_event_get_user_data(e);
  look[i] = (look[i] + 1) % LOOK_COUNT[i];
  prefs.putInt(LOOK_KEYS[i], look[i]);
  showLook();
  applyFace();
}

void buildLook() {
  static const int LOOK_DEF[5] = {1, 0, 2, 2, 0};
  for (int i = 0; i < 5; i++)
    look[i] = constrain(prefs.getInt(LOOK_KEYS[i], LOOK_DEF[i]), 0, LOOK_COUNT[i] - 1);

  auto makeTile = [&](int idx, int x, int y, int w, int h) {
    lv_obj_t *b = makeBox(lookScr, w, h);
    lv_obj_set_style_radius(b, 16, 0);
    lv_obj_set_pos(b, x, y);
    lv_obj_add_event_cb(b, onLook, LV_EVENT_CLICKED, (void *)(intptr_t)idx);
    lookBtn[idx] = b;
    return b;
  };

  // Top-left: Face (Digital 12:00 / Analog dial)
  lv_obj_t *b0 = makeTile(0, 10, 8, 146, 74);
  lookFaceTxt = lv_label_create(b0);
  lv_obj_set_style_text_font(lookFaceTxt, &lv_font_montserrat_24, 0);
  lv_label_set_text(lookFaceTxt, "12:00");
  lv_obj_center(lookFaceTxt);

  lookFaceDial = lv_obj_create(b0);
  lv_obj_remove_style_all(lookFaceDial);
  lv_obj_set_size(lookFaceDial, 34, 34);
  lv_obj_set_style_radius(lookFaceDial, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_opa(lookFaceDial, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(lookFaceDial, 3, 0);
  lv_obj_set_style_border_opa(lookFaceDial, LV_OPA_COVER, 0);
  lv_obj_clear_flag(lookFaceDial, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_center(lookFaceDial);

  lookFaceH = lv_obj_create(lookFaceDial);
  lv_obj_remove_style_all(lookFaceH);
  lv_obj_set_size(lookFaceH, 3, 10);
  lv_obj_set_style_radius(lookFaceH, 1, 0);
  lv_obj_set_style_bg_opa(lookFaceH, LV_OPA_COVER, 0);
  lv_obj_clear_flag(lookFaceH, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_align(lookFaceH, LV_ALIGN_CENTER, 0, -4);

  lookFaceM = lv_obj_create(lookFaceDial);
  lv_obj_remove_style_all(lookFaceM);
  lv_obj_set_size(lookFaceM, 9, 3);
  lv_obj_set_style_radius(lookFaceM, 1, 0);
  lv_obj_set_style_bg_opa(lookFaceM, LV_OPA_COVER, 0);
  lv_obj_clear_flag(lookFaceM, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_align(lookFaceM, LV_ALIGN_CENTER, 3, 0);

  // Top-right: Seconds (:00)
  lv_obj_t *b1 = makeTile(1, 164, 8, 146, 74);
  lookSecLbl = lv_label_create(b1);
  lv_obj_set_style_text_font(lookSecLbl, &lv_font_montserrat_32, 0);
  lv_label_set_text(lookSecLbl, ":00");
  lv_obj_center(lookSecLbl);

  // Bottom-left: Analog position (mini screen + dot)
  lv_obj_t *b2 = makeTile(2, 10, 90, 94, 74);
  lookPosFrame = lv_obj_create(b2);
  lv_obj_remove_style_all(lookPosFrame);
  lv_obj_set_size(lookPosFrame, 48, 28);
  lv_obj_set_style_radius(lookPosFrame, 6, 0);
  lv_obj_set_style_bg_opa(lookPosFrame, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(lookPosFrame, 2, 0);
  lv_obj_set_style_border_opa(lookPosFrame, LV_OPA_COVER, 0);
  lv_obj_clear_flag(lookPosFrame, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_center(lookPosFrame);

  lookPosDot = lv_obj_create(lookPosFrame);
  lv_obj_remove_style_all(lookPosDot);
  lv_obj_set_size(lookPosDot, 14, 14);
  lv_obj_set_style_radius(lookPosDot, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_opa(lookPosDot, LV_OPA_COVER, 0);
  lv_obj_clear_flag(lookPosDot, LV_OBJ_FLAG_CLICKABLE);

  // Bottom-middle: Side info (Date / Time / Both)
  lv_obj_t *b3 = makeTile(3, 113, 90, 94, 74);
  lookInfoSub = lv_label_create(b3);
  lv_obj_set_style_text_font(lookInfoSub, &mono_12, 0);
  lv_label_set_text(lookInfoSub, "SIDE");
  lv_obj_align(lookInfoSub, LV_ALIGN_CENTER, 0, -14);
  lookValue[3] = lv_label_create(b3);
  lv_obj_set_style_text_font(lookValue[3], &fontTitle, 0);
  lv_obj_align(lookValue[3], LV_ALIGN_CENTER, 0, 8);

  // Bottom-right: Date size (scaling Aa)
  lv_obj_t *b4 = makeTile(4, 216, 90, 94, 74);
  lookValue[4] = lv_label_create(b4);
  lv_label_set_text(lookValue[4], "Aa");
  lv_obj_center(lookValue[4]);

  showLook();
}

void updateClock(lv_timer_t *) {
  const char *status = (pcActive && playing) ? lv_label_get_text(titleLabel) : "";
  setText(homeStatus, status);
  tm t;
  if (!localTime(t)) return;
  char buf[32];
  strftime(buf, sizeof(buf), look[1] ? "%H:%M:%S" : "%H:%M", &t);
  setText(clockLabel, buf);
  extern lv_obj_t *dcTimeLbl;
  if (dcTimeLbl) {
    char tbuf[8];
    strftime(tbuf, sizeof(tbuf), "%H:%M", &t);
    setText(dcTimeLbl, tbuf);
  }
  bool side = look[0] && look[2];  // two lines in the narrow column
  strftime(buf, sizeof(buf), side ? "%A\n%d %B" : "%a, %d %B", &t);
  setText(dateLabel, buf);
  static int lastSecond = -1;
  if (look[0] && t.tm_sec != lastSecond) {
    lastSecond = t.tm_sec;
    lv_obj_invalidate(dial);
  }
}

void sendPcMediaCmd(const char *cmd);
uint32_t pcPlayHoldUntil = 0;

void onButton(lv_event_t *e) {
  const char *cmd = (const char *)lv_event_get_user_data(e);
  if (!strcmp(cmd, "toggle")) {
    pcPlayHoldUntil = millis() + 1500;
    sendPcMediaCmd("PLAYPAUSE");
    showPlaying(!playing);
  } else if (!strcmp(cmd, "next")) {
    sendPcMediaCmd("NEXT");
  } else if (!strcmp(cmd, "previous")) {
    sendPcMediaCmd("PREV");
  }
}

// Swipe left/right = next/previous, up/down = volume
void onSwipe(lv_event_t *e) {
  lv_dir_t dir = lv_indev_get_gesture_dir(lv_indev_get_act());
  lv_indev_wait_release(lv_indev_get_act());  // don't also click play
  if (mediaOptOpen) {
    if (dir == LV_DIR_TOP || isBackSwipe(dir)) showMediaOpts(false);
    return;
  }
  if (dir == LV_DIR_BOTTOM && pressStartY < 35) {
    showMediaOpts(true);
    return;
  }
  if (isBackSwipe(dir)) goBack();
}

lv_obj_t *makeText(lv_align_t align, int x, int y, int w) {
  lv_obj_t *label = lv_label_create(lv_scr_act());
  lv_obj_set_width(label, w);
  lv_label_set_long_mode(label, LV_LABEL_LONG_SCROLL_CIRCULAR);
  lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_text_color(label, lv_color_white(), 0);
  lv_obj_align(label, align, x, y);
  lv_label_set_text(label, "");
  return label;
}

// Draws the white play triangle or pause bars
void drawPlayIcon(lv_event_t *e) {
  lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target(e), &a);
  lv_coord_t cx = (a.x1 + a.x2) / 2, cy = (a.y1 + a.y2) / 2;
  auto S = [](int v) { return (lv_coord_t)(v * iconScale / 100); };
  lv_draw_rect_dsc_t dsc;
  lv_draw_rect_dsc_init(&dsc);
  dsc.bg_color = lv_color_white();
  if (playing) {
    lv_area_t left = {(lv_coord_t)(cx - S(14)), (lv_coord_t)(cy - S(18)), (lv_coord_t)(cx - S(5)), (lv_coord_t)(cy + S(18))};
    lv_area_t right = {(lv_coord_t)(cx + S(5)), (lv_coord_t)(cy - S(18)), (lv_coord_t)(cx + S(14)), (lv_coord_t)(cy + S(18))};
    lv_draw_rect(ctx, &dsc, &left);
    lv_draw_rect(ctx, &dsc, &right);
  } else {
    lv_point_t pts[3] = {{(lv_coord_t)(cx - S(12)), (lv_coord_t)(cy - S(19))},
                         {(lv_coord_t)(cx + S(18)), cy},
                         {(lv_coord_t)(cx - S(12)), (lv_coord_t)(cy + S(19))}};
    lv_draw_polygon(ctx, &dsc, pts, 3);
  }
}

// A plain rectangle used for the timeline
lv_obj_t *makeLine(uint32_t color, int width) {
  lv_obj_t *line = lv_obj_create(lv_scr_act());
  lv_obj_remove_style_all(line);
  lv_obj_set_size(line, width, 4);
  lv_obj_set_pos(line, 20, 154);
  lv_obj_set_style_bg_color(line, lv_color_hex(color), 0);
  lv_obj_set_style_bg_opa(line, LV_OPA_COVER, 0);
  return line;
}


// ---- Serial cover art (RGB565) for Media background + thumb ----
static const uint16_t ART_W = 96, ART_H = 96;
static uint8_t *artBuf = nullptr;
static size_t artBufCap = 0;
static lv_img_dsc_t artDsc = {};
static lv_obj_t *artBgImg = nullptr, *artBgDim = nullptr, *artThumbImg = nullptr, *artFallbackIcon = nullptr;
static bool artReading = false;
static bool artDirty = false;
static size_t artNeed = 0, artGot = 0, artChunk = 0;
static uint32_t artLastByteMs = 0;
static char artHdrBuf[48];
static int artHdrLen = 0;

void artEnsureBuf(size_t need) {
  if (artBuf && artBufCap >= need) return;
  if (artBuf) { free(artBuf); artBuf = nullptr; artBufCap = 0; }
  artBuf = (uint8_t *)heap_caps_malloc(need, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!artBuf && need <= 32768) artBuf = (uint8_t *)malloc(need);
  if (artBuf) artBufCap = need;
}

void applyMediaPillColor() {
  if (!mediaPlayPill || !mediaPlayPillIcon) return;
  bool useArt = !monoUi && mediaArtMode != 2 && artHasColor;
  lv_obj_set_style_bg_color(mediaPlayPill, lv_color_hex(useArt ? artBtnBg : 0xFFFFFF), 0);
  lv_obj_set_style_bg_color(mediaPlayPill, lv_color_hex(useArt ? artBtnPress : 0xCCCCCC), LV_STATE_PRESSED);
  lv_obj_set_style_text_color(mediaPlayPillIcon, lv_color_hex(useArt ? artBtnFg : 0x111111), 0);
}

void artExtractAccent() {
  uint64_t sr = 0, sg = 0, sb = 0, sw = 0;
  for (int y = 0; y < ART_H; y += 4) {
    for (int x = 0; x < ART_W; x += 4) {
      size_t o = (size_t)(y * ART_W + x) * 2;
      if (o + 1 >= artGot) continue;
      uint16_t px = ((uint16_t)artBuf[o] << 8) | artBuf[o + 1];
      int r = ((px >> 11) & 0x1F) * 255 / 31;
      int g = ((px >> 5) & 0x3F) * 255 / 63;
      int b = (px & 0x1F) * 255 / 31;
      int mx = max(r, max(g, b));
      int mn = min(r, min(g, b));
      if (mx < 36) continue;
      int sat = mx - mn;
      uint32_t w = 1 + (uint32_t)(sat * sat) / 32;
      sr += (uint64_t)r * w;
      sg += (uint64_t)g * w;
      sb += (uint64_t)b * w;
      sw += w;
    }
  }
  if (!sw) { artHasColor = false; return; }
  int r = (int)(sr / sw), g = (int)(sg / sw), b = (int)(sb / sw);
  int mx = max(r, max(g, b));
  if (mx < 1) { artHasColor = false; return; }
  int vr = r * 255 / mx, vg = g * 255 / mx, vb = b * 255 / mx;
  int bgR = (vr * 35 + 255 * 65) / 100;
  int bgG = (vg * 35 + 255 * 65) / 100;
  int bgB = (vb * 35 + 255 * 65) / 100;
  artBtnBg = ((uint32_t)bgR << 16) | ((uint32_t)bgG << 8) | bgB;
  artBtnPress = ((uint32_t)(bgR * 82 / 100) << 16) | ((uint32_t)(bgG * 82 / 100) << 8) | (bgB * 82 / 100);
  artBtnFg = ((uint32_t)(vr * 22 / 100) << 16) | ((uint32_t)(vg * 22 / 100) << 8) | (vb * 22 / 100);
  artHasColor = true;
}

void artApply() {
  if (!artBuf || !artGot || !artBgImg) return;
  artExtractAccent();
#if LV_COLOR_16_SWAP == 0
  for (size_t i = 0; i + 1 < artGot; i += 2) {
    uint8_t t = artBuf[i];
    artBuf[i] = artBuf[i + 1];
    artBuf[i + 1] = t;
  }
#endif
  artDsc.header.always_zero = 0;
  artDsc.header.w = ART_W;
  artDsc.header.h = ART_H;
  artDsc.header.cf = LV_IMG_CF_TRUE_COLOR;
  artDsc.data_size = artGot;
  artDsc.data = artBuf;

  lv_img_set_src(artBgImg, &artDsc);
  lv_img_set_pivot(artBgImg, ART_W / 2, ART_H / 2);
  lv_img_set_zoom(artBgImg, 860);
  lv_obj_center(artBgImg);
  if (mediaArtMode != 2) {
    lv_obj_clear_flag(artBgImg, LV_OBJ_FLAG_HIDDEN);
    if (artBgDim) {
      lv_obj_set_style_bg_opa(artBgDim, mediaArtMode == 1 ? LV_OPA_20 : LV_OPA_50, 0);
      lv_obj_clear_flag(artBgDim, LV_OBJ_FLAG_HIDDEN);
    }
  }
  applyMediaPillColor();
  lv_obj_invalidate(artBgImg);
  if (artThumbImg) lv_obj_add_flag(artThumbImg, LV_OBJ_FLAG_HIDDEN);
  if (artFallbackIcon) lv_obj_add_flag(artFallbackIcon, LV_OBJ_FLAG_HIDDEN);
}

// Returns true if byte was consumed by an in-progress ART transfer
bool artFeedByte(uint8_t c) {
  uint32_t nowMs = millis();
  if (artReading) {
    if (nowMs - artLastByteMs > 350) {
      artReading = false;
      artGot = 0;
      artChunk = 0;
      artHdrLen = 0;
      Serial.println("ART_TIMEOUT");
    } else {
      artLastByteMs = nowMs;
      artBuf[artGot++] = c;
      artChunk++;
      if (artGot >= artNeed) {
        artReading = false;
        artDirty = true;
        Serial.println("ART_OK");
        Serial.flush();
      } else if (artChunk >= 128) {
        artChunk = 0;
        Serial.println("ART_ACK");
        Serial.flush();
      }
      return true;
    }
  }
  if (c == '\r') return false;
  if (c == '\n') {
    artHdrBuf[artHdrLen] = 0;
    artHdrLen = 0;
    unsigned w = 0, h = 0, sz = 0;
    if (sscanf(artHdrBuf, "ART:%u:%u:%u", &w, &h, &sz) == 3 && w == ART_W && h == ART_H && sz == ART_W * ART_H * 2) {
      artEnsureBuf(sz);
      if (!artBuf) {
        Serial.println("ART_OOM");
        return true;
      }
      artNeed = sz;
      artGot = 0;
      artChunk = 0;
      artLastByteMs = nowMs;
      artReading = true;
      Serial.println("ART_GO");
      Serial.flush();
      return true;
    }
    return false;
  }
  if (artHdrLen < (int)sizeof(artHdrBuf) - 1) {
    artHdrBuf[artHdrLen++] = (char)c;
    if (artHdrLen == 4 && strncmp(artHdrBuf, "ART:", 4) != 0 && !artHdrBuf[0]) artHdrLen = 0;
  }
  return false;
}

// BOOT: 1x = Back, 2x = Home, Hold (600ms) = PC mode
void handleBootButton() {
  static int lastState = HIGH;
  static uint32_t lastChange = 0, downAt = 0, firstRel = 0;
  static int pressCount = 0;
  static bool holdFired = false, wakeSwallow = false;
  int st = digitalRead(0);
  uint32_t now = millis();

  if (st != lastState && now - lastChange > 35) {
    lastChange = now;
    lastState = st;
    if (st == LOW) {
      if (asleep) { wake(); wakeSwallow = true; pressCount = 0; return; }
      downAt = now;
      holdFired = false;
    } else {
      if (wakeSwallow) { wakeSwallow = false; return; }
      if (holdFired) { holdFired = false; return; }
      if (pressCount == 0) {
        pressCount = 1;
        firstRel = now;
      } else {
        pressCount = 0;
        if (homeScr) { lv_disp_trig_activity(NULL); nav(homeScr); }
      }
    }
  }

  if (lastState == LOW && !wakeSwallow && !holdFired && now - downAt >= 600) {
    holdFired = true;
    pressCount = 0;
    wake();
    if (pcScr) nav(pcScr);
  }
  if (pressCount == 1 && lastState == HIGH && now - firstRel > 280) {
    pressCount = 0;
    lv_disp_trig_activity(NULL);
    goBack();
  }
}


int mediaStyle = 1;  // 0 = classic centered, 1 = card layout
void sendPcMediaCmd(const char *cmd) {
  Serial.print("MEDIA:");
  Serial.println(cmd);
}

void applyMediaStyle() {
  if (!mediaCardPanel || !playBtn || !titleLabel || !artistLabel || !statusLabel) return;
  lv_label_long_mode_t lm = mediaScroll ? LV_LABEL_LONG_SCROLL_CIRCULAR : LV_LABEL_LONG_DOT;
  lv_label_set_long_mode(titleLabel, lm);
  lv_label_set_long_mode(artistLabel, lm);
  lv_label_set_long_mode(statusLabel, lm);

  bool card = (mediaStyle == 1);
  if (card) {
    lv_obj_set_size(mediaCardPanel, mediaFull ? 320 : 304, mediaFull ? 172 : 156);
    lv_obj_set_style_radius(mediaCardPanel, mediaFull ? 0 : 18, 0);
    lv_obj_center(mediaCardPanel);
    if (mediaTrackBar) lv_obj_set_width(mediaTrackBar, mediaFull ? 184 : 168);
    lv_obj_clear_flag(mediaCardPanel, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_background(mediaCardPanel);
    if (artBgDim) lv_obj_move_background(artBgDim);
    if (artBgImg) lv_obj_move_background(artBgImg);
    lv_obj_add_flag(playBtn, LV_OBJ_FLAG_HIDDEN);
    if (mediaPrevBtn) lv_obj_add_flag(mediaPrevBtn, LV_OBJ_FLAG_HIDDEN);
    if (mediaNextBtn) lv_obj_add_flag(mediaNextBtn, LV_OBJ_FLAG_HIDDEN);
    if (artFallbackIcon) lv_obj_add_flag(artFallbackIcon, LV_OBJ_FLAG_HIDDEN);
    if (artThumbImg) lv_obj_add_flag(artThumbImg, LV_OBJ_FLAG_HIDDEN);
    if (volLabel) lv_obj_add_flag(volLabel, LV_OBJ_FLAG_HIDDEN);
    if (progressBg) lv_obj_add_flag(progressBg, LV_OBJ_FLAG_HIDDEN);
    if (progressFill) lv_obj_add_flag(progressFill, LV_OBJ_FLAG_HIDDEN);
    if (posLabel) lv_obj_add_flag(posLabel, LV_OBJ_FLAG_HIDDEN);
    if (durLabel) lv_obj_add_flag(durLabel, LV_OBJ_FLAG_HIDDEN);
    int tx = mediaFull ? 16 : 22, ty = mediaFull ? 36 : 30, tw = mediaFull ? 206 : 192;
    lv_obj_set_width(titleLabel, tw);
    lv_obj_align(titleLabel, LV_ALIGN_TOP_LEFT, tx, ty);
    lv_obj_set_style_text_align(titleLabel, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_set_width(artistLabel, tw);
    lv_obj_align(artistLabel, LV_ALIGN_TOP_LEFT, tx, ty + 28);
    lv_obj_set_style_text_align(artistLabel, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_set_width(statusLabel, tw);
    lv_obj_align(statusLabel, LV_ALIGN_TOP_LEFT, tx, ty + 52);
    lv_obj_set_style_text_align(statusLabel, LV_TEXT_ALIGN_LEFT, 0);
    updateProgress(NULL);
    applyMediaPillColor();
  } else {
    lv_obj_add_flag(mediaCardPanel, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(playBtn, LV_OBJ_FLAG_HIDDEN);
    if (mediaPrevBtn) lv_obj_clear_flag(mediaPrevBtn, LV_OBJ_FLAG_HIDDEN);
    if (mediaNextBtn) lv_obj_clear_flag(mediaNextBtn, LV_OBJ_FLAG_HIDDEN);
    if (volLabel) lv_obj_add_flag(volLabel, LV_OBJ_FLAG_HIDDEN);
    if (progressBg) lv_obj_clear_flag(progressBg, LV_OBJ_FLAG_HIDDEN);
    if (progressFill) lv_obj_clear_flag(progressFill, LV_OBJ_FLAG_HIDDEN);
    if (posLabel) lv_obj_clear_flag(posLabel, LV_OBJ_FLAG_HIDDEN);
    if (durLabel) lv_obj_clear_flag(durLabel, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_width(titleLabel, 230);
    lv_obj_align(titleLabel, LV_ALIGN_TOP_MID, 0, 8);
    lv_obj_set_style_text_align(titleLabel, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_width(artistLabel, 230);
    lv_obj_align(artistLabel, LV_ALIGN_TOP_MID, 0, 34);
    lv_obj_set_style_text_align(artistLabel, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_width(statusLabel, 230);
    lv_obj_align(statusLabel, LV_ALIGN_TOP_MID, 0, 56);
    lv_obj_set_style_text_align(statusLabel, LV_TEXT_ALIGN_CENTER, 0);
  }
  if (mediaOptOpen && mediaOptPanel) lv_obj_move_foreground(mediaOptPanel);
  if (mediaPlayPillIcon) {
    lv_label_set_text(mediaPlayPillIcon, playing ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY);
  }
}

void mediaOptUpdate() {
  if (mediaOptStyleBtn && mediaOptStyleIco) {
    lv_obj_set_style_bg_color(mediaOptStyleBtn, lv_color_hex(mediaStyle ? 0xFFFFFF : 0x1C1C1E), 0);
    lv_label_set_text(mediaOptStyleIco, mediaStyle ? LV_SYMBOL_COPY : LV_SYMBOL_LIST);
    lv_obj_set_style_text_color(mediaOptStyleIco, lv_color_hex(mediaStyle ? 0x111111 : 0xFFFFFF), 0);
  }
  if (mediaOptArtBtn && mediaOptArtIco) {
    int m = constrain(mediaArtMode, 0, 2);
    uint32_t bg = m == 1 ? 0xFFFFFF : m == 0 ? 0x48484A : 0x1C1C1E;
    uint32_t fg = m == 1 ? 0x111111 : m == 0 ? 0xFFFFFF : 0x6E6E73;
    lv_obj_set_style_bg_color(mediaOptArtBtn, lv_color_hex(bg), 0);
    lv_label_set_text(mediaOptArtIco, m == 2 ? LV_SYMBOL_EYE_CLOSE : LV_SYMBOL_IMAGE);
    lv_obj_set_style_text_color(mediaOptArtIco, lv_color_hex(fg), 0);
  }
  if (mediaOptScrollBtn && mediaOptScrollIco) {
    lv_obj_set_style_bg_color(mediaOptScrollBtn, lv_color_hex(mediaScroll ? 0xFFFFFF : 0x1C1C1E), 0);
    lv_obj_set_style_text_color(mediaOptScrollIco, lv_color_hex(mediaScroll ? 0x111111 : 0x6E6E73), 0);
  }
  if (mediaOptFullBtn && mediaOptFullOuter && mediaOptFullInner) {
    uint32_t fg = mediaFull ? 0x111111 : 0x6E6E73;
    lv_obj_set_style_bg_color(mediaOptFullBtn, lv_color_hex(mediaFull ? 0xFFFFFF : 0x1C1C1E), 0);
    lv_obj_set_style_border_color(mediaOptFullOuter, lv_color_hex(fg), 0);
    lv_obj_set_size(mediaOptFullInner, mediaFull ? 32 : 20, mediaFull ? 20 : 12);
    lv_obj_set_style_radius(mediaOptFullInner, mediaFull ? 3 : 2, 0);
    lv_obj_set_style_bg_color(mediaOptFullInner, lv_color_hex(fg), 0);
    lv_obj_center(mediaOptFullInner);
  }
}

void mediaOptGone(lv_anim_t *) {
  if (!mediaOptOpen && mediaOptPanel) lv_obj_add_flag(mediaOptPanel, LV_OBJ_FLAG_HIDDEN);
}

void showMediaOpts(bool open) {
  if (!mediaOptPanel || open == mediaOptOpen) return;
  mediaOptOpen = open;
  lv_anim_del(mediaOptPanel, NULL);
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, mediaOptPanel);
  lv_anim_set_exec_cb(&a, (lv_anim_exec_xcb_t)lv_obj_set_y);
  if (open) {
    mediaOptUpdate();
    lv_obj_clear_flag(mediaOptPanel, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(mediaOptPanel);
    lv_anim_set_values(&a, -172, 0);
    lv_anim_set_time(&a, 220);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
  } else {
    lv_anim_set_values(&a, lv_obj_get_y(mediaOptPanel), -172);
    lv_anim_set_time(&a, 180);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in);
    lv_anim_set_ready_cb(&a, mediaOptGone);
  }
  lv_anim_start(&a);
}

void onMediaOptScroll(lv_event_t *) {
  mediaScroll = !mediaScroll;
  prefs.putBool("mscroll", mediaScroll);
  applyMediaStyle();
  mediaOptUpdate();
}

void onMediaOptFull(lv_event_t *) {
  mediaFull = !mediaFull;
  prefs.putBool("mfull", mediaFull);
  applyMediaStyle();
  mediaOptUpdate();
}

void onMediaOptStyle(lv_event_t *) {
  mediaStyle = (mediaStyle + 1) % 2;
  prefs.putInt("mstyle", mediaStyle);
  settingsUpdate();
  applyMediaStyle();
  mediaOptUpdate();
}

void onMediaOptArt(lv_event_t *) {
  mediaArtMode = (mediaArtMode + 1) % 3;
  prefs.putInt("mart", mediaArtMode);
  applyMediaUi();
  mediaOptUpdate();
}

void buildMedia() {
  lv_obj_t *scr = mediaScr;
  lv_scr_load(scr);  // makeText and makeLine add to the active screen
  lv_obj_add_event_cb(scr, onSwipe, LV_EVENT_GESTURE, NULL);

  titleLabel = makeText(LV_ALIGN_TOP_MID, 0, 8, 230);
  lv_obj_set_style_text_font(titleLabel, &fontTitle, 0);
  artistLabel = makeText(LV_ALIGN_TOP_MID, 0, 34, 230);
  statusLabel = makeText(LV_ALIGN_TOP_MID, 0, 56, 230);

  // Dimmed full-screen cover background (behind controls)
  artBgImg = lv_img_create(scr);
  lv_img_set_zoom(artBgImg, 860);
  lv_obj_center(artBgImg);
  lv_obj_clear_flag(artBgImg, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(artBgImg, LV_OBJ_FLAG_HIDDEN);
  lv_obj_move_background(artBgImg);

  artBgDim = lv_obj_create(scr);
  lv_obj_remove_style_all(artBgDim);
  lv_obj_set_size(artBgDim, 320, 172);
  lv_obj_set_pos(artBgDim, 0, 0);
  lv_obj_set_style_bg_color(artBgDim, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(artBgDim, LV_OPA_80, 0);
  lv_obj_add_flag(artBgDim, LV_OBJ_FLAG_HIDDEN);
  lv_obj_clear_flag(artBgDim, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_move_background(artBgDim);
  lv_obj_move_background(artBgImg);

  // Cover art thumbnail + fallback
  artFallbackIcon = makeText(LV_ALIGN_LEFT_MID, 20, 6, 68);
  lv_obj_add_flag(artFallbackIcon, LV_OBJ_FLAG_HIDDEN);

  artThumbImg = lv_img_create(scr);
  lv_obj_set_size(artThumbImg, 72, 72);
  lv_obj_set_pos(artThumbImg, 14, 46);
  lv_img_set_size_mode(artThumbImg, LV_IMG_SIZE_MODE_REAL);
  lv_img_set_zoom(artThumbImg, 192);
  lv_obj_set_style_radius(artThumbImg, 10, 0);
  lv_obj_set_style_clip_corner(artThumbImg, true, 0);
  lv_obj_add_flag(artThumbImg, LV_OBJ_FLAG_HIDDEN);

  playBtn = lv_obj_create(scr);
  lv_obj_remove_style_all(playBtn);
  lv_obj_set_size(playBtn, 68, 68);
  lv_obj_align(playBtn, LV_ALIGN_CENTER, 0, 6);
  lv_obj_clear_flag(playBtn, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_event_cb(playBtn, onButton, LV_EVENT_CLICKED, (void *)"toggle");
  lv_obj_add_event_cb(playBtn, drawPlayIcon, LV_EVENT_DRAW_MAIN, NULL);

  auto styleNavBtn = [](lv_obj_t *btn, const char *sym) {
    lv_obj_remove_style_all(btn);
    lv_obj_set_size(btn, 84, 72);
    lv_obj_clear_flag(btn, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(btn, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_opa(btn, LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_opa(btn, LV_OPA_TRANSP, LV_STATE_PRESSED);
    lv_obj_t *lbl = lv_label_create(btn);
    lv_label_set_text(lbl, sym);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(lbl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_color(lbl, lv_color_hex(0x888888), LV_STATE_PRESSED);
    lv_obj_center(lbl);
  };

  lv_obj_t *prevBtn = lv_btn_create(scr);
  styleNavBtn(prevBtn, LV_SYMBOL_PREV);
  lv_obj_align(prevBtn, LV_ALIGN_CENTER, -96, 6);
  lv_obj_add_event_cb(prevBtn, onButton, LV_EVENT_CLICKED, (void *)"previous");
  mediaPrevBtn = prevBtn;

  lv_obj_t *nextBtn = lv_btn_create(scr);
  styleNavBtn(nextBtn, LV_SYMBOL_NEXT);
  lv_obj_align(nextBtn, LV_ALIGN_CENTER, 96, 6);
  lv_obj_add_event_cb(nextBtn, onButton, LV_EVENT_CLICKED, (void *)"next");
  mediaNextBtn = nextBtn;

  // Style 1: Android-style card layout (art-tinted play pill, straight bar + knob)
  mediaCardPanel = lv_obj_create(scr);
  lv_obj_set_size(mediaCardPanel, 304, 156);
  lv_obj_center(mediaCardPanel);
  lv_obj_set_style_pad_all(mediaCardPanel, 0, 0);
  lv_obj_clear_flag(mediaCardPanel, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_radius(mediaCardPanel, 18, 0);
  lv_obj_set_style_bg_color(mediaCardPanel, lv_color_hex(0x16171C), 0);
  lv_obj_set_style_bg_opa(mediaCardPanel, LV_OPA_40, 0);
  lv_obj_set_style_border_width(mediaCardPanel, 0, 0);
  lv_obj_add_flag(mediaCardPanel, LV_OBJ_FLAG_HIDDEN);

  mediaPlayPill = lv_obj_create(mediaCardPanel);
  lv_obj_set_size(mediaPlayPill, 76, 56);
  lv_obj_align(mediaPlayPill, LV_ALIGN_RIGHT_MID, -12, -10);
  lv_obj_set_style_pad_all(mediaPlayPill, 0, 0);
  lv_obj_clear_flag(mediaPlayPill, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(mediaPlayPill, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_radius(mediaPlayPill, 20, 0);
  lv_obj_set_style_bg_color(mediaPlayPill, lv_color_hex(0xFFFFFF), 0);
  lv_obj_set_style_bg_opa(mediaPlayPill, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(mediaPlayPill, lv_color_hex(0xCCCCCC), LV_STATE_PRESSED);
  lv_obj_set_style_border_width(mediaPlayPill, 0, 0);
  lv_obj_add_event_cb(mediaPlayPill, onButton, LV_EVENT_CLICKED, (void *)"toggle");

  mediaPlayPillIcon = lv_label_create(mediaPlayPill);
  lv_label_set_text(mediaPlayPillIcon, LV_SYMBOL_PLAY);
  lv_obj_set_style_text_font(mediaPlayPillIcon, &lv_font_montserrat_24, 0);
  lv_obj_set_style_text_color(mediaPlayPillIcon, lv_color_hex(0x111111), 0);
  lv_obj_center(mediaPlayPillIcon);

  auto makeCardNav = [&](lv_align_t al, int ox, const char *sym, const char *cmd) {
    lv_obj_t *b = lv_obj_create(mediaCardPanel);
    lv_obj_remove_style_all(b);
    lv_obj_set_size(b, 56, 48);
    lv_obj_align(b, al, ox, -4);
    lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(b, onButton, LV_EVENT_CLICKED, (void *)cmd);
    lv_obj_t *l = lv_label_create(b);
    lv_label_set_text(l, sym);
    lv_obj_set_style_text_font(l, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_color(l, lv_color_hex(0x888888), LV_STATE_PRESSED);
    lv_obj_center(l);
    return b;
  };
  makeCardNav(LV_ALIGN_BOTTOM_LEFT, 4, LV_SYMBOL_PREV, "previous");
  makeCardNav(LV_ALIGN_BOTTOM_RIGHT, -4, LV_SYMBOL_NEXT, "next");

  mediaTrackBar = lv_obj_create(mediaCardPanel);
  lv_obj_set_size(mediaTrackBar, 168, 4);
  lv_obj_align(mediaTrackBar, LV_ALIGN_BOTTOM_MID, 0, -26);
  lv_obj_set_style_pad_all(mediaTrackBar, 0, 0);
  lv_obj_clear_flag(mediaTrackBar, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(mediaTrackBar, lv_color_hex(0x4A4C54), 0);
  lv_obj_set_style_border_width(mediaTrackBar, 0, 0);
  lv_obj_set_style_radius(mediaTrackBar, 2, 0);

  mediaTrackFill = lv_obj_create(mediaTrackBar);
  lv_obj_set_size(mediaTrackFill, 0, 4);
  lv_obj_set_pos(mediaTrackFill, 0, 0);
  lv_obj_set_style_bg_color(mediaTrackFill, lv_color_hex(0xFFFFFF), 0);
  lv_obj_set_style_border_width(mediaTrackFill, 0, 0);
  lv_obj_set_style_radius(mediaTrackFill, 2, 0);

  mediaTrackKnob = lv_obj_create(mediaCardPanel);
  lv_obj_set_size(mediaTrackKnob, 6, 16);
  lv_obj_align_to(mediaTrackKnob, mediaTrackBar, LV_ALIGN_LEFT_MID, -3, 0);
  lv_obj_clear_flag(mediaTrackKnob, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(mediaTrackKnob, lv_color_hex(0xFFFFFF), 0);
  lv_obj_set_style_border_width(mediaTrackKnob, 0, 0);
  lv_obj_set_style_radius(mediaTrackKnob, 3, 0);
  lv_obj_move_foreground(mediaTrackKnob);

  volLabel = makeText(LV_ALIGN_RIGHT_MID, -20, 6, 70);

  progressBg = makeLine(0x333333, 280);     // track
  progressFill = makeLine(0xFFFFFF, 0);     // progress
  posLabel = makeText(LV_ALIGN_BOTTOM_LEFT, 20, -22, 60);
  lv_obj_set_style_text_align(posLabel, LV_TEXT_ALIGN_LEFT, 0);
  durLabel = makeText(LV_ALIGN_BOTTOM_RIGHT, -20, -22, 60);
  lv_obj_set_style_text_align(durLabel, LV_TEXT_ALIGN_RIGHT, 0);
  mediaArtMode = constrain(prefs.getInt("mart", 0), 0, 2);
  mediaScroll = prefs.getBool("mscroll", false);
  mediaFull = prefs.getBool("mfull", true);
  mediaOptPanel = lv_obj_create(scr);
  lv_obj_remove_style_all(mediaOptPanel);
  lv_obj_set_size(mediaOptPanel, 320, 172);
  lv_obj_set_pos(mediaOptPanel, 0, -172);
  lv_obj_set_style_bg_color(mediaOptPanel, lv_color_hex(0x0E0E12), 0);
  lv_obj_set_style_bg_opa(mediaOptPanel, LV_OPA_COVER, 0);
  lv_obj_clear_flag(mediaOptPanel, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(mediaOptPanel, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(mediaOptPanel, LV_OBJ_FLAG_GESTURE_BUBBLE);
  lv_obj_add_flag(mediaOptPanel, LV_OBJ_FLAG_HIDDEN);

  auto addOptTile = [&](int x, int y, const char *sym, lv_event_cb_t cb, lv_obj_t **outBtn) {
    lv_obj_t *b = makeBox(mediaOptPanel, 146, 68);
    lv_obj_set_style_radius(b, 16, 0);
    lv_obj_set_pos(b, x, y);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);
    *outBtn = b;
    lv_obj_t *ico = lv_label_create(b);
    lv_obj_set_style_text_font(ico, &lv_font_montserrat_32, 0);
    lv_label_set_text(ico, sym);
    lv_obj_center(ico);
    return ico;
  };
  mediaOptStyleIco = addOptTile(10, 8, LV_SYMBOL_LIST, onMediaOptStyle, &mediaOptStyleBtn);
  mediaOptArtIco = addOptTile(164, 8, LV_SYMBOL_IMAGE, onMediaOptArt, &mediaOptArtBtn);
  mediaOptScrollIco = addOptTile(10, 84, LV_SYMBOL_LOOP, onMediaOptScroll, &mediaOptScrollBtn);

  mediaOptFullBtn = makeBox(mediaOptPanel, 146, 68);
  lv_obj_set_style_radius(mediaOptFullBtn, 16, 0);
  lv_obj_set_pos(mediaOptFullBtn, 164, 84);
  lv_obj_add_event_cb(mediaOptFullBtn, onMediaOptFull, LV_EVENT_CLICKED, NULL);

  mediaOptFullOuter = lv_obj_create(mediaOptFullBtn);
  lv_obj_remove_style_all(mediaOptFullOuter);
  lv_obj_set_size(mediaOptFullOuter, 36, 24);
  lv_obj_set_style_radius(mediaOptFullOuter, 5, 0);
  lv_obj_set_style_bg_opa(mediaOptFullOuter, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(mediaOptFullOuter, 2, 0);
  lv_obj_set_style_border_opa(mediaOptFullOuter, LV_OPA_COVER, 0);
  lv_obj_clear_flag(mediaOptFullOuter, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_center(mediaOptFullOuter);

  mediaOptFullInner = lv_obj_create(mediaOptFullOuter);
  lv_obj_remove_style_all(mediaOptFullInner);
  lv_obj_set_style_bg_opa(mediaOptFullInner, LV_OPA_COVER, 0);
  lv_obj_clear_flag(mediaOptFullInner, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_center(mediaOptFullInner);

  lv_obj_t *optBar = makeBox(mediaOptPanel, 90, 5);
  lv_obj_set_style_bg_color(optBar, lv_color_hex(0x8E8E93), 0);
  lv_obj_clear_flag(optBar, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_align(optBar, LV_ALIGN_BOTTOM_MID, 0, -6);
  mediaOptUpdate();

  lv_timer_create(updateProgress, 500, NULL);
  applyMediaStyle();
}

// ---------- Screen sleep ----------
void wake() {
  bool wasManual = pcManualSleep;
  asleep = false;
  pcManualSleep = false;
  ledcWrite(GFX_BL, brightness);
  lv_disp_trig_activity(NULL);
  if (wasManual) Serial.println("SLEEP:0");
}

void pcSleepParse(const char *line) {
  if (strncmp(line, "SLEEP:", 6) != 0) return;
  if (line[6] == '1') {
    pcManualSleep = true;
    asleep = true;
    ledcWrite(GFX_BL, 0);
  } else {
    pcManualSleep = false;
    wake();
  }
}

void checkSleep() {
  if (pcManualSleep) {
    if (!asleep) { asleep = true; ledcWrite(GFX_BL, 0); }
    return;
  }
  if (pcActive) { if (asleep) wake(); else lv_disp_trig_activity(NULL); return; }
  int secs = SLEEP_SECS[sleepChoice];
  if (asleep || !secs || timerKeepAwake()) return;
  if (lv_disp_get_inactive_time(NULL) > secs * 1000UL) {
    asleep = true;
    ledcWrite(GFX_BL, 0);
  }
}

void onSleepRow(lv_event_t *) {
  sleepChoice = (sleepChoice + 1) % 4;
  prefs.putInt("sleep", sleepChoice);
  settingsUpdate();
}

void onDrawerNamesRow(lv_event_t *) {
  drawerNames = !drawerNames;
  prefs.putBool("dnames", drawerNames);
  settingsUpdate();
  populateDrawer();
}

// ---------- Settings ----------
void showBrightness() {
  lv_label_set_text_fmt(brightLabel, "%d%%", brightness * 100 / 255);
}

void settingsUpdate() {
  if (sleepBtn && sleepIco && sleepValue) {
    bool on = SLEEP_SECS[sleepChoice] > 0;
    lv_obj_set_style_bg_color(sleepBtn, lv_color_hex(on ? 0xFFFFFF : 0x1C1C1E), 0);
    lv_obj_set_style_text_color(sleepIco, lv_color_hex(on ? 0x111111 : 0x6E6E73), 0);
    lv_label_set_text(sleepValue, SLEEP_TEXT[sleepChoice]);
    lv_obj_set_style_text_color(sleepValue, lv_color_hex(on ? 0x111111 : 0x8E8E93), 0);
  }
  if (drawerNamesBtn && drawerNamesIco && drawerNamesValue) {
    lv_obj_set_style_bg_color(drawerNamesBtn, lv_color_hex(drawerNames ? 0xFFFFFF : 0x1C1C1E), 0);
    lv_obj_set_style_text_color(drawerNamesIco, lv_color_hex(drawerNames ? 0x111111 : 0x6E6E73), 0);
    lv_label_set_text(drawerNamesValue, drawerNames ? "On" : "Off");
    lv_obj_set_style_text_color(drawerNamesValue, lv_color_hex(drawerNames ? 0x111111 : 0x8E8E93), 0);
  }
  if (mediaStyleBtn && mediaStyleIco && mediaStyleValue) {
    lv_obj_set_style_bg_color(mediaStyleBtn, lv_color_hex(mediaStyle ? 0xFFFFFF : 0x1C1C1E), 0);
    lv_label_set_text(mediaStyleIco, mediaStyle ? LV_SYMBOL_COPY : LV_SYMBOL_LIST);
    lv_obj_set_style_text_color(mediaStyleIco, lv_color_hex(mediaStyle ? 0x111111 : 0xFFFFFF), 0);
    lv_label_set_text(mediaStyleValue, mediaStyle ? "Card" : "Classic");
    lv_obj_set_style_text_color(mediaStyleValue, lv_color_hex(mediaStyle ? 0x111111 : 0x8E8E93), 0);
  }
  if (monoUiBtn && monoUiIco && monoUiValue) {
    lv_obj_set_style_bg_color(monoUiBtn, lv_color_hex(monoUi ? 0xFFFFFF : 0x1C1C1E), 0);
    lv_obj_set_style_text_color(monoUiIco, lv_color_hex(monoUi ? 0x111111 : 0x6E6E73), 0);
    lv_label_set_text(monoUiValue, monoUi ? "Mono" : "Color");
    lv_obj_set_style_text_color(monoUiValue, lv_color_hex(monoUi ? 0x111111 : 0x8E8E93), 0);
  }
}

void onMonoUiRow(lv_event_t *) {
  monoUi = !monoUi;
  prefs.putBool("mono", monoUi);
  settingsUpdate();
  refreshMonoApps();
}

void onSlider(lv_event_t *e) {
  brightness = lv_slider_get_value(lv_event_get_target(e));
  ledcWrite(GFX_BL, brightness);
  showBrightness();
  if (lv_event_get_code(e) == LV_EVENT_RELEASED) prefs.putInt("bright", brightness);
}


void onPcSwipe(lv_event_t *) {
  lv_dir_t dir = lv_indev_get_gesture_dir(lv_indev_get_act());
  lv_indev_wait_release(lv_indev_get_act());
  if (dir == LV_DIR_LEFT) {
    mediaFromPc = true;
    wake();
    nav(mediaScr);
  }
}

void onHomeSwipe(lv_event_t *) {
  lv_dir_t dir = lv_indev_get_gesture_dir(lv_indev_get_act());
  lv_indev_wait_release(lv_indev_get_act());
  if (dir == LV_DIR_TOP) nav(drawerScr);
  else if (dir == LV_DIR_LEFT) { mediaFromPc = false; nav(mediaScr); }
  else if (dir == LV_DIR_RIGHT) nav(pcScr);
}

void onMediaStyleRow(lv_event_t *) {
  mediaStyle = (mediaStyle + 1) % 2;
  prefs.putInt("mstyle", mediaStyle);
  settingsUpdate();
  applyMediaStyle();
  mediaOptUpdate();
}

void buildSettings() {
  lv_obj_t *bCard = makeBox(settingsScr, 300, 54);
  lv_obj_set_pos(bCard, 10, 10);
  lv_obj_set_style_bg_color(bCard, lv_color_hex(0x1C1C1E), LV_STATE_PRESSED);

  lv_obj_t *slider = lv_slider_create(bCard);
  lv_obj_set_size(slider, 210, 20);
  lv_obj_align(slider, LV_ALIGN_LEFT_MID, 14, 0);
  lv_slider_set_range(slider, 10, 255);
  lv_slider_set_value(slider, brightness, LV_ANIM_OFF);
  lv_obj_set_ext_click_area(slider, 16);
  lv_obj_clear_flag(slider, LV_OBJ_FLAG_GESTURE_BUBBLE);
  lv_obj_set_style_radius(slider, 10, LV_PART_MAIN);
  lv_obj_set_style_bg_color(slider, lv_color_hex(0x333333), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_radius(slider, 10, LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(slider, lv_color_white(), LV_PART_INDICATOR);
  lv_obj_set_style_bg_opa(slider, LV_OPA_TRANSP, LV_PART_KNOB);
  lv_obj_set_style_pad_all(slider, 0, LV_PART_KNOB);
  lv_obj_add_event_cb(slider, onSlider, LV_EVENT_VALUE_CHANGED, NULL);
  lv_obj_add_event_cb(slider, onSlider, LV_EVENT_RELEASED, NULL);

  brightLabel = lv_label_create(bCard);
  lv_obj_set_style_text_font(brightLabel, &fontTitle, 0);
  lv_obj_set_style_text_color(brightLabel, lv_color_white(), 0);
  lv_obj_align(brightLabel, LV_ALIGN_RIGHT_MID, -14, 0);
  showBrightness();

  sleepChoice = constrain(prefs.getInt("sleep", 1), 0, 3);
  drawerNames = prefs.getBool("dnames", false);
  mediaStyle = constrain(prefs.getInt("mstyle", 1), 0, 1);
  monoUi = prefs.getBool("mono", false);

  auto addSetTile = [&](int x, const char *icoTxt, lv_event_cb_t cb,
                        lv_obj_t **outBtn, lv_obj_t **outIco, lv_obj_t **outVal) {
    lv_obj_t *b = makeBox(settingsScr, 72, 88);
    lv_obj_set_style_radius(b, 14, 0);
    lv_obj_set_pos(b, x, 74);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);
    *outBtn = b;
    lv_obj_t *ico = lv_label_create(b);
    lv_obj_set_style_text_font(ico, &lv_font_montserrat_24, 0);
    lv_label_set_text(ico, icoTxt);
    lv_obj_align(ico, LV_ALIGN_CENTER, 0, -14);
    *outIco = ico;
    lv_obj_t *val = lv_label_create(b);
    lv_obj_set_style_text_font(val, &fontBody, 0);
    lv_obj_align(val, LV_ALIGN_CENTER, 0, 18);
    *outVal = val;
  };
  addSetTile(10, LV_SYMBOL_POWER, onSleepRow, &sleepBtn, &sleepIco, &sleepValue);
  addSetTile(86, "Aa", onDrawerNamesRow, &drawerNamesBtn, &drawerNamesIco, &drawerNamesValue);
  addSetTile(162, LV_SYMBOL_LIST, onMediaStyleRow, &mediaStyleBtn, &mediaStyleIco, &mediaStyleValue);
  addSetTile(238, "B/W", onMonoUiRow, &monoUiBtn, &monoUiIco, &monoUiValue);
  settingsUpdate();
}
// ---------- App drawer ----------
struct App { const char *icon; const char *name; lv_obj_t **screen; };
const App APPS[] = {
  {LV_SYMBOL_USB, "PC", &pcScr},
  {LV_SYMBOL_AUDIO, "Media", &mediaScr},
  {LV_SYMBOL_BELL, "Timer", &timerScr},
  {LV_SYMBOL_EYE_OPEN, "Look", &lookScr},
  {LV_SYMBOL_SETTINGS, "Settings", &settingsScr},
};

void onDrawerSwipe(lv_event_t *) {
  if (lv_indev_get_gesture_dir(lv_indev_get_act()) != LV_DIR_BOTTOM) return;
  lv_indev_wait_release(lv_indev_get_act());
  nav(homeScr);
}

void populateDrawer() {
  if (!drawerGrid) return;
  lv_obj_clean(drawerGrid);
  int i = 0;
  for (const App &app : APPS) {  // 4 per row; new apps wrap and scroll
    int x = (i % 4) * 80;
    if (drawerNames) {
      int y = (i / 4) * 72 + 12;
      lv_obj_t *icon = makeBox(drawerGrid, 40, 40);
      lv_obj_set_pos(icon, x + 20, y);
      boxLabel(icon, app.icon);
      lv_obj_add_event_cb(icon, goTo, LV_EVENT_CLICKED, app.screen);
      lv_obj_t *name = lv_label_create(drawerGrid);
      lv_label_set_text(name, app.name);
      lv_obj_set_width(name, 80);
      lv_obj_set_style_text_align(name, LV_TEXT_ALIGN_CENTER, 0);
      lv_obj_set_pos(name, x, y + 42);
    } else {
      int y = (i / 4) * 82 + 4;
      lv_obj_t *icon = makeBox(drawerGrid, 72, 74);
      lv_obj_set_pos(icon, x + 4, y);
      lv_obj_t *lbl = boxLabel(icon, app.icon);
      lv_obj_set_style_text_font(lbl, &lv_font_montserrat_32, 0);
      lv_obj_add_event_cb(icon, goTo, LV_EVENT_CLICKED, app.screen);
    }
    i++;
  }
}

void buildDrawer() {
  drawerNames = prefs.getBool("dnames", false);
  drawerGrid = lv_obj_create(drawerScr);
  lv_obj_remove_style_all(drawerGrid);
  lv_obj_set_size(drawerGrid, 320, 164);
  lv_obj_set_pos(drawerGrid, 0, 4);
  lv_obj_set_scroll_dir(drawerGrid, LV_DIR_VER);
  lv_obj_clear_flag(drawerGrid, LV_OBJ_FLAG_SCROLL_ELASTIC);
  lv_obj_set_style_text_color(drawerGrid, lv_color_white(), 0);
  populateDrawer();
  lv_obj_add_event_cb(drawerScr, onDrawerSwipe, LV_EVENT_GESTURE, NULL);
}

#include "ui.h"
#include "app_discord.h"
#include "app_timer.h"

AppSheet monSheet;

bool monBack() {
  if (monSheet.open) { sheetSet(monSheet, false); return true; }
  return false;
}

void closeAppSheets(lv_obj_t *from) {
  if (from == dcScr && dcSheet.open) sheetSet(dcSheet, false);
  else if (from == timerScr && tmrSheet.open) sheetSet(tmrSheet, false);
  else if (from == monScr && monSheet.open) sheetSet(monSheet, false);
  else if (from == osuScr) osuCloseSheet();
}

bool handleAppSheetSwipe(lv_obj_t *now, lv_dir_t dir) {
  if (now == dcScr) return sheetHandleGesture(dcSheet, dir);
  if (now == timerScr) return sheetHandleGesture(tmrSheet, dir);
  if (now == monScr) return sheetHandleGesture(monSheet, dir);
  if (now == osuScr) return osuHandleSwipe(dir);
  return false;
}

void refreshMonoApps() {
  applyMediaPillColor();
  dcUpdateUi();
  if (tmrDigits) tmrDraw();
  monApplyTheme();
  osuRefresh();
}

// ---------- PC mode ----------
lv_obj_t *pcText(lv_obj_t *parent, const char *text, uint32_t color) {
  lv_obj_t *label = lv_label_create(parent);
  lv_label_set_text(label, text);
  lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
  return label;
}

lv_obj_t *pcCard(int x, const char *icon, const char *name, lv_obj_t **target) {
  lv_obj_t *card = makeBox(pcScr, 140, 100);
  lv_obj_set_pos(card, x, 46);
  lv_obj_t *i = pcText(card, icon, 0xFFFFFF);
  lv_obj_set_style_text_font(i, &lv_font_montserrat_32, 0);
  lv_obj_align(i, LV_ALIGN_CENTER, 0, -18);
  lv_obj_t *n = pcText(card, name, 0xFFFFFF);
  lv_obj_set_style_text_font(n, &fontTitle, 0);
  lv_obj_align(n, LV_ALIGN_CENTER, 0, 22);
  lv_obj_add_event_cb(card, goTo, LV_EVENT_CLICKED, target);
  return card;
}

// ---------- btop-style monitor ----------
struct MonTheme {
  const char *name;
  uint32_t bg, card, cpuBox, memBox, gpuBox;
  uint32_t title, text, dim, meterBg;
  uint32_t low, mid, high;
};
const int MON_THEME_COUNT = 6;
static const MonTheme MON_THEMES[MON_THEME_COUNT] = {
  {"Default", 0x000000, 0x16161A, 0x556D59, 0x8A8A55, 0x6A64A8, 0xFFFFFF, 0xF8F8F2, 0x8E8E93, 0x30303A, 0x50FA7B, 0xF1FA8C, 0xFF5555},
  {"Nord",    0x0B0E14, 0x161C26, 0x5E81AC, 0x81A1C1, 0xB48EAD, 0xECEFF4, 0xE5E9F0, 0x7B88A1, 0x2E3440, 0x88C0D0, 0xEBCB8B, 0xBF616A},
  {"Gruvbox", 0x141617, 0x22201E, 0x689D6A, 0xD79921, 0xB16286, 0xFBF1C7, 0xEBDBB2, 0x928374, 0x3C3836, 0xB8BB26, 0xFABD2F, 0xFB4934},
  {"Matrix",  0x000500, 0x08170B, 0x1B6E2D, 0x1B6E2D, 0x1B6E2D, 0x7CFF96, 0x50FA7B, 0x2B7A3E, 0x0D2412, 0x22C55E, 0x6EE787, 0xD9FFE2},
  {"Amber",   0x0A0600, 0x1A1104, 0x8A5200, 0x8A5200, 0x8A5200, 0xFFD27D, 0xFFB000, 0x8C6214, 0x2A1B05, 0xCC7A00, 0xFFB000, 0xFFE08A},
  {"Mono",    0x000000, 0x18181A, 0x6E6E73, 0x6E6E73, 0x6E6E73, 0xFFFFFF, 0xF8F8F2, 0x8E8E93, 0x2C2C2E, 0xFFFFFF, 0xAEAEB2, 0x6E6E73},
};
int monTheme = 0;
int monGraphMode = 1;  // 0 Bars, 1 Line, 2 Area
int monLayout = 2;     // 0 btop, 1 GPU Top, 2 Cards
int monBoxStyle = 1;   // 0 Outline, 1 Filled, 2 Minimal
lv_obj_t *monPanels[3] = {nullptr, nullptr, nullptr};
lv_obj_t *monOptThemeVal = nullptr, *monOptGraphVal = nullptr;
lv_obj_t *monOptLayoutVal = nullptr, *monOptStyleVal = nullptr;

int monCurIdx() {
  return monoUi ? (MON_THEME_COUNT - 1) : constrain(monTheme, 0, MON_THEME_COUNT - 1);
}

uint32_t dimColor(uint32_t c) {
  return ((((c >> 16) & 0xFF) / 3) << 16) | ((((c >> 8) & 0xFF) / 3) << 8) | ((c & 0xFF) / 3);
}

void monApplyTheme() {
  const MonTheme &th = MON_THEMES[monCurIdx()];
  static const int L[3][3][4] = {
    {{4, 2, 312, 86}, {4, 92, 154, 78}, {162, 92, 154, 78}},   // btop
    {{162, 92, 154, 78}, {4, 92, 154, 78}, {4, 2, 312, 86}},   // GPU Top
    {{4, 6, 100, 160}, {216, 6, 100, 160}, {110, 6, 100, 160}}, // Cards
  };
  int lay = constrain(monLayout, 0, 2);
  for (int i = 0; i < 3; i++) {
    if (!monPanels[i]) continue;
    lv_obj_set_pos(monPanels[i], L[lay][i][0], L[lay][i][1]);
    lv_obj_set_size(monPanels[i], L[lay][i][2], L[lay][i][3]);
  }
  if (monScr) {
    lv_obj_set_style_bg_color(monScr, lv_color_hex(th.bg), 0);
    lv_obj_invalidate(monScr);
  }
  if (fullScr) {
    lv_obj_set_style_bg_color(fullScr, lv_color_hex(th.bg), 0);
    lv_obj_invalidate(fullScr);
  }
}

void monSheetSync() {
  static const char *GRAPH_NAMES[] = {"Bars", "Line", "Area"};
  static const char *LAY_NAMES[]   = {"btop", "GPU Top", "Cards"};
  static const char *STYLE_NAMES[] = {"Outline", "Filled", "Minimal"};
  if (monOptThemeVal) lv_label_set_text(monOptThemeVal, MON_THEMES[constrain(monTheme, 0, MON_THEME_COUNT - 1)].name);
  if (monOptGraphVal) lv_label_set_text(monOptGraphVal, GRAPH_NAMES[constrain(monGraphMode, 0, 2)]);
  if (monOptLayoutVal) lv_label_set_text(monOptLayoutVal, LAY_NAMES[constrain(monLayout, 0, 2)]);
  if (monOptStyleVal) lv_label_set_text(monOptStyleVal, STYLE_NAMES[constrain(monBoxStyle, 0, 2)]);
}

void onMonTheme(lv_event_t *) {
  monTheme = (monTheme + 1) % MON_THEME_COUNT;
  prefs.putInt("mtheme", monTheme);
  monApplyTheme();
  monSheetSync();
}

void onMonGraph(lv_event_t *) {
  monGraphMode = (monGraphMode + 1) % 3;
  prefs.putInt("mgr", monGraphMode);
  monApplyTheme();
  monSheetSync();
}

void onMonLayout(lv_event_t *) {
  monLayout = (monLayout + 1) % 3;
  prefs.putInt("mlay", monLayout);
  monApplyTheme();
  monSheetSync();
}

void onMonStyle(lv_event_t *) {
  monBoxStyle = (monBoxStyle + 1) % 3;
  prefs.putInt("mbox", monBoxStyle);
  monApplyTheme();
  monSheetSync();
}

uint32_t loadColor(int v) {
  const MonTheme &th = MON_THEMES[monCurIdx()];
  return v < 50 ? th.low : v < 80 ? th.mid : th.high;
}

int percent(int used, int total) { return total > 0 ? constrain(used * 100 / total, 0, 100) : 0; }

void fillRect(lv_draw_ctx_t *ctx, int x, int y, int w, int h, uint32_t color) {
  lv_draw_rect_dsc_t dsc;
  lv_draw_rect_dsc_init(&dsc);
  dsc.bg_color = lv_color_hex(color);
  lv_area_t a = {(lv_coord_t)x, (lv_coord_t)y, (lv_coord_t)(x + w - 1), (lv_coord_t)(y + h - 1)};
  lv_draw_rect(ctx, &dsc, &a);
}

void monoText(lv_draw_ctx_t *ctx, int x, int y, int w, const char *text, uint32_t color,
              lv_text_align_t align) {
  lv_draw_label_dsc_t dsc;
  lv_draw_label_dsc_init(&dsc);
  dsc.font = &mono_12;
  dsc.color = lv_color_hex(color);
  dsc.align = align;
  lv_area_t a = {(lv_coord_t)x, (lv_coord_t)y, (lv_coord_t)(x + w - 1), (lv_coord_t)(y + 16)};
  lv_draw_label(ctx, &dsc, &a, text, NULL);
}

void drawFontText(lv_draw_ctx_t *ctx, int x, int y, int w, const lv_font_t *font,
                  const char *text, uint32_t color, lv_text_align_t align) {
  lv_draw_label_dsc_t dsc;
  lv_draw_label_dsc_init(&dsc);
  dsc.font = font;
  dsc.color = lv_color_hex(color);
  dsc.align = align;
  lv_area_t a = {(lv_coord_t)x, (lv_coord_t)y, (lv_coord_t)(x + w - 1), (lv_coord_t)(y + font->line_height + 2)};
  lv_draw_label(ctx, &dsc, &a, text, NULL);
}

void drawBar(lv_draw_ctx_t *ctx, int x, int y, int w, int h, int pct, uint32_t fillCol) {
  const MonTheme &th = MON_THEMES[monCurIdx()];
  lv_draw_rect_dsc_t dsc;
  lv_draw_rect_dsc_init(&dsc);
  dsc.radius = h / 2;
  dsc.bg_color = lv_color_hex(th.meterBg);
  lv_area_t bg = {(lv_coord_t)x, (lv_coord_t)y, (lv_coord_t)(x + w - 1), (lv_coord_t)(y + h - 1)};
  lv_draw_rect(ctx, &dsc, &bg);
  int fw = constrain(pct, 0, 100) * w / 100;
  if (fw > 0) {
    dsc.bg_color = lv_color_hex(fillCol);
    lv_area_t fg = {(lv_coord_t)x, (lv_coord_t)y, (lv_coord_t)(x + max(fw, h) - 1), (lv_coord_t)(y + h - 1)};
    if (fg.x2 > bg.x2) fg.x2 = bg.x2;
    lv_draw_rect(ctx, &dsc, &fg);
  }
}

// Thin rounded box (Outline / Filled / Minimal)
void drawBox(lv_draw_ctx_t *ctx, const lv_area_t &a, const char *title, const char *info, uint32_t color) {
  const MonTheme &th = MON_THEMES[monCurIdx()];
  if (monBoxStyle == 0) {
    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    dsc.bg_opa = LV_OPA_TRANSP;
    dsc.border_color = lv_color_hex(color);
    dsc.border_width = 1;
    dsc.radius = 6;
    lv_area_t box = {a.x1, (lv_coord_t)(a.y1 + 6), a.x2, a.y2};
    lv_draw_rect(ctx, &dsc, &box);
    int w = strlen(title) * 8;
    fillRect(ctx, a.x1 + 8, a.y1, w + 6, 13, th.bg);
    monoText(ctx, a.x1 + 11, a.y1 - 1, w + 4, title, th.title, LV_TEXT_ALIGN_LEFT);
    if (info && info[0]) {
      w = strlen(info) * 8;
      fillRect(ctx, a.x2 - w - 14, a.y1, w + 6, 13, th.bg);
      monoText(ctx, a.x2 - w - 11, a.y1 - 1, w + 4, info, th.text, LV_TEXT_ALIGN_LEFT);
    }
    return;
  }
  if (monBoxStyle == 1) {
    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    dsc.bg_color = lv_color_hex(th.card);
    dsc.bg_opa = LV_OPA_COVER;
    dsc.border_color = lv_color_hex(dimColor(color));
    dsc.border_width = 1;
    dsc.radius = 10;
    lv_draw_rect(ctx, &dsc, &a);
  }
  monoText(ctx, a.x1 + 8, a.y1 + 2, 100, title, th.title, LV_TEXT_ALIGN_LEFT);
  if (info && info[0]) {
    monoText(ctx, a.x1 + 8, a.y1 + 2, lv_area_get_width(&a) - 16, info, th.text, LV_TEXT_ALIGN_RIGHT);
  }
}

void drawGraph(lv_draw_ctx_t *ctx, int x, int y, int w, int h, const uint8_t *hist) {
  if (monGraphMode == 0) {
    for (int i = 0; i < 60; i++) {
      int x1 = x + i * w / 60, x2 = x + (i + 1) * w / 60;
      int bar = max(1, hist[i] * h / 100);
      fillRect(ctx, x1, y + h - bar, max(1, x2 - x1 - 1), bar, loadColor(hist[i]));
    }
    return;
  }
  if (monGraphMode == 2) {
    for (int i = 0; i < 60; i++) {
      int x1 = x + i * w / 60, x2 = x + (i + 1) * w / 60;
      int bar = max(1, hist[i] * h / 100);
      fillRect(ctx, x1, y + h - bar, max(1, x2 - x1), bar, dimColor(loadColor(hist[i])));
    }
  }
  lv_draw_line_dsc_t dsc;
  lv_draw_line_dsc_init(&dsc);
  dsc.width = 2;
  dsc.round_start = dsc.round_end = 1;
  lv_point_t prev = {(lv_coord_t)x, (lv_coord_t)(y + h - 1 - (hist[0] * (h - 2) / 100))};
  for (int i = 1; i < 60; i++) {
    lv_point_t cur = {(lv_coord_t)(x + i * (w - 1) / 59), (lv_coord_t)(y + h - 1 - (hist[i] * (h - 2) / 100))};
    dsc.color = lv_color_hex(loadColor(hist[i]));
    lv_draw_line(ctx, &dsc, &prev, &cur);
    prev = cur;
  }
}

void drawCardView(lv_draw_ctx_t *ctx, const lv_area_t &a, int id) {
  const MonTheme &th = MON_THEMES[monCurIdx()];
  uint32_t col = id == 0 ? th.cpuBox : id == 1 ? th.memBox : th.gpuBox;
  if (monBoxStyle != 2) {
    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    dsc.radius = 14;
    if (monBoxStyle == 1) {
      dsc.bg_color = lv_color_hex(th.card);
      dsc.bg_opa = LV_OPA_COVER;
      dsc.border_color = lv_color_hex(dimColor(col));
      dsc.border_width = 1;
    } else {
      dsc.bg_opa = LV_OPA_TRANSP;
      dsc.border_color = lv_color_hex(col);
      dsc.border_width = 1;
    }
    lv_draw_rect(ctx, &dsc, &a);
  }
  int w = lv_area_get_width(&a);
  char buf[32];
  if (id == 0) {
    monoText(ctx, a.x1, a.y1 + 10, w, "CPU", th.dim, LV_TEXT_ALIGN_CENTER);
    snprintf(buf, sizeof(buf), "%d%%", pc.cpu);
    drawFontText(ctx, a.x1, a.y1 + 30, w, &lv_font_montserrat_24, buf, loadColor(pc.cpu), LV_TEXT_ALIGN_CENTER);
    snprintf(buf, sizeof(buf), "%d\xC2\xB0""C", pc.cpuTemp);
    drawFontText(ctx, a.x1, a.y1 + 65, w, &lv_font_montserrat_24, buf, th.text, LV_TEXT_ALIGN_CENTER);
    snprintf(buf, sizeof(buf), "%d cores", pc.cores);
    monoText(ctx, a.x1, a.y1 + 108, w, buf, th.dim, LV_TEXT_ALIGN_CENTER);
    drawBar(ctx, a.x1 + 10, a.y2 - 22, w - 20, 8, pc.cpu, loadColor(pc.cpu));
  } else if (id == 2) {
    monoText(ctx, a.x1, a.y1 + 10, w, "GPU", th.dim, LV_TEXT_ALIGN_CENTER);
    snprintf(buf, sizeof(buf), "%d%%", pc.gpu);
    drawFontText(ctx, a.x1, a.y1 + 30, w, &lv_font_montserrat_24, buf, loadColor(pc.gpu), LV_TEXT_ALIGN_CENTER);
    snprintf(buf, sizeof(buf), "%d\xC2\xB0""C", pc.gpuTemp);
    drawFontText(ctx, a.x1, a.y1 + 65, w, &lv_font_montserrat_24, buf, th.text, LV_TEXT_ALIGN_CENTER);
    snprintf(buf, sizeof(buf), "%.1f/%.0fG", pc.vramUsed / 1024.0, pc.vramTotal / 1024.0);
    monoText(ctx, a.x1, a.y1 + 108, w, buf, th.dim, LV_TEXT_ALIGN_CENTER);
    drawBar(ctx, a.x1 + 10, a.y2 - 22, w - 20, 8, pc.gpu, loadColor(pc.gpu));
  } else {
    int rp = percent(pc.ramUsed, pc.ramTotal);
    int dp = percent(pc.diskUsed, pc.diskTotal);
    monoText(ctx, a.x1, a.y1 + 10, w, "RAM", th.dim, LV_TEXT_ALIGN_CENTER);
    snprintf(buf, sizeof(buf), "%d%%", rp);
    drawFontText(ctx, a.x1, a.y1 + 26, w, &fontTitle, buf, loadColor(rp), LV_TEXT_ALIGN_CENTER);
    snprintf(buf, sizeof(buf), "%.1f/%.0fG", pc.ramUsed / 10.0, pc.ramTotal / 10.0);
    monoText(ctx, a.x1, a.y1 + 52, w, buf, th.text, LV_TEXT_ALIGN_CENTER);
    drawBar(ctx, a.x1 + 10, a.y1 + 69, w - 20, 6, rp, loadColor(rp));

    monoText(ctx, a.x1, a.y1 + 88, w, "DISK", th.dim, LV_TEXT_ALIGN_CENTER);
    snprintf(buf, sizeof(buf), "%d%%", dp);
    drawFontText(ctx, a.x1, a.y1 + 104, w, &fontTitle, buf, loadColor(dp), LV_TEXT_ALIGN_CENTER);
    snprintf(buf, sizeof(buf), "%d/%dG", pc.diskUsed, pc.diskTotal);
    monoText(ctx, a.x1, a.y1 + 130, w, buf, th.text, LV_TEXT_ALIGN_CENTER);
    drawBar(ctx, a.x1 + 10, a.y1 + 146, w - 20, 6, dp, loadColor(dp));
  }
}

void drawFullView(lv_draw_ctx_t *ctx, const lv_area_t &a, int id) {
  const MonTheme &th = MON_THEMES[monCurIdx()];
  uint32_t col = id == 0 ? th.cpuBox : id == 1 ? th.memBox : th.gpuBox;
  if (monBoxStyle != 2) {
    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    dsc.radius = 12;
    if (monBoxStyle == 1) {
      dsc.bg_color = lv_color_hex(th.card);
      dsc.bg_opa = LV_OPA_COVER;
      dsc.border_color = lv_color_hex(dimColor(col));
      dsc.border_width = 1;
    } else {
      dsc.bg_opa = LV_OPA_TRANSP;
      dsc.border_color = lv_color_hex(col);
      dsc.border_width = 1;
    }
    lv_draw_rect(ctx, &dsc, &a);
  }

  int x = a.x1 + 12, w = lv_area_get_width(&a) - 24, h = lv_area_get_height(&a);
  char buf[32];

  if (id == 0) {
    drawFontText(ctx, x, a.y1 + 8, 90, &lv_font_montserrat_24, "CPU", th.title, LV_TEXT_ALIGN_LEFT);
    snprintf(buf, sizeof(buf), "%d%%  %d\xC2\xB0""C", pc.cpu, pc.cpuTemp);
    drawFontText(ctx, x, a.y1 + 8, w, &lv_font_montserrat_24, buf, loadColor(pc.cpu), LV_TEXT_ALIGN_RIGHT);
    int n = max(1, pc.cores), step = w / n;
    int barH = h - 68;
    for (int i = 0; i < pc.cores; i++) {
      int bar = max(2, pc.core[i] * barH / 100);
      fillRect(ctx, x + i * step + 2, a.y2 - 26 - bar, max(3, step - 4), bar, loadColor(pc.core[i]));
      snprintf(buf, sizeof(buf), "%d", i);
      if (step >= 20) drawFontText(ctx, x + i * step, a.y2 - 22, step, &fontBody, buf, th.dim, LV_TEXT_ALIGN_CENTER);
      else if (step >= 14) monoText(ctx, x + i * step, a.y2 - 19, step, buf, th.dim, LV_TEXT_ALIGN_CENTER);
    }
  } else if (id == 1) {
    int rp = percent(pc.ramUsed, pc.ramTotal);
    int dp = percent(pc.diskUsed, pc.diskTotal);
    drawFontText(ctx, x, a.y1 + 8, w, &lv_font_montserrat_24, "MEM", th.title, LV_TEXT_ALIGN_LEFT);

    drawFontText(ctx, x, a.y1 + 42, 80, &fontTitle, "RAM", th.dim, LV_TEXT_ALIGN_LEFT);
    snprintf(buf, sizeof(buf), "%.1f/%.0fG  %d%%", pc.ramUsed / 10.0, pc.ramTotal / 10.0, rp);
    drawFontText(ctx, x, a.y1 + 42, w, &fontTitle, buf, th.text, LV_TEXT_ALIGN_RIGHT);
    drawMeter(ctx, x, a.y1 + 70, w, 18, rp);

    drawFontText(ctx, x, a.y1 + 102, 80, &fontTitle, "DISK", th.dim, LV_TEXT_ALIGN_LEFT);
    snprintf(buf, sizeof(buf), "%d/%dG  %d%%", pc.diskUsed, pc.diskTotal, dp);
    drawFontText(ctx, x, a.y1 + 102, w, &fontTitle, buf, th.text, LV_TEXT_ALIGN_RIGHT);
    drawMeter(ctx, x, a.y1 + 130, w, 18, dp);
  } else {
    drawFontText(ctx, x, a.y1 + 8, 90, &lv_font_montserrat_24, "GPU", th.title, LV_TEXT_ALIGN_LEFT);
    snprintf(buf, sizeof(buf), "%d%%  %d\xC2\xB0""C", pc.gpu, pc.gpuTemp);
    drawFontText(ctx, x, a.y1 + 8, w, &lv_font_montserrat_24, buf, loadColor(pc.gpu), LV_TEXT_ALIGN_RIGHT);
    drawGraph(ctx, x, a.y1 + 40, w, h - 92, gpuHist);
    drawFontText(ctx, x, a.y2 - 44, 90, &fontTitle, "VRAM", th.dim, LV_TEXT_ALIGN_LEFT);
    snprintf(buf, sizeof(buf), "%.1f/%.1fG", pc.vramUsed / 1024.0, pc.vramTotal / 1024.0);
    drawFontText(ctx, x, a.y2 - 44, w, &fontTitle, buf, th.text, LV_TEXT_ALIGN_RIGHT);
    drawMeter(ctx, x, a.y2 - 18, w, 10, percent(pc.vramUsed, pc.vramTotal));
  }
}

// Segmented meter
void drawMeter(lv_draw_ctx_t *ctx, int x, int y, int w, int h, int v) {
  const MonTheme &th = MON_THEMES[monCurIdx()];
  int n = w / 6;
  for (int i = 0; i < n; i++)
    fillRect(ctx, x + i * 6, y, 4, h, i < (v * n + 50) / 100 ? loadColor(i * 100 / n) : th.meterBg);
}

void drawMem(lv_draw_ctx_t *ctx, int x, int y, int w, int gap, int meterH) {
  const MonTheme &th = MON_THEMES[monCurIdx()];
  const char *names[] = {"ram", "disk"};
  int used[] = {pc.ramUsed, pc.diskUsed}, total[] = {pc.ramTotal, pc.diskTotal};
  char buf[32];
  for (int i = 0; i < 2; i++) {
    int top = y + i * gap;
    monoText(ctx, x, top, w, names[i], th.dim, LV_TEXT_ALIGN_LEFT);
    if (i == 0) snprintf(buf, sizeof(buf), "%.1f/%.0fG", used[i] / 10.0, total[i] / 10.0);
    else snprintf(buf, sizeof(buf), "%d/%dG", used[i], total[i]);
    monoText(ctx, x, top, w, buf, th.text, LV_TEXT_ALIGN_RIGHT);
    drawMeter(ctx, x, top + 16, w, meterH, percent(used[i], total[i]));
  }
}

// Panel ids: 0 cpu, 1 mem, 2 gpu
void drawPanel(lv_event_t *e) {
  lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
  lv_obj_t *obj = lv_event_get_target(e);
  int id = (intptr_t)lv_event_get_user_data(e);
  bool full = obj == fullPanel;
  if (full) id = fullMode;
  lv_area_t a;
  lv_obj_get_coords(obj, &a);
  int x = a.x1 + 6, w = lv_area_get_width(&a) - 12, h = lv_area_get_height(&a);
  if (full) { drawFullView(ctx, a, id); return; }
  if (monLayout == 2) { drawCardView(ctx, a, id); return; }
  const MonTheme &th = MON_THEMES[monCurIdx()];
  char info[24], buf[32];
  if (id == 0) {
    snprintf(info, sizeof(info), "%d%% %d\xC2\xB0", pc.cpu, pc.cpuTemp);
    drawBox(ctx, a, "cpu", info, th.cpuBox);
    if (!full) drawGraph(ctx, x, a.y1 + 15, w, h - 20, cpuHist);
    else {  // one bar per core
      int n = max(1, pc.cores), step = w / n;
      for (int i = 0; i < pc.cores; i++) {
        int bar = max(1, pc.core[i] * (h - 48) / 100);
        fillRect(ctx, x + i * step + 1, a.y2 - 20 - bar, max(2, step - 3), bar, loadColor(pc.core[i]));
        if (step >= 16) {
          snprintf(buf, sizeof(buf), "%d", i);
          monoText(ctx, x + i * step, a.y2 - 17, step, buf, th.dim, LV_TEXT_ALIGN_CENTER);
        }
      }
    }
  } else if (id == 1) {
    drawBox(ctx, a, "mem", "", th.memBox);
    if (full) drawMem(ctx, x + 6, a.y1 + 30, w - 12, 62, 18);
    else drawMem(ctx, x, a.y1 + 16, w, 28, 8);
  } else {
    snprintf(info, sizeof(info), "%d%% %d\xC2\xB0", pc.gpu, pc.gpuTemp);
    drawBox(ctx, a, "gpu", info, th.gpuBox);
    drawGraph(ctx, x, a.y1 + 15, w, h - (full ? 56 : 36), gpuHist);
    snprintf(buf, sizeof(buf), "vram %.1f/%.1fG", pc.vramUsed / 1024.0, pc.vramTotal / 1024.0);
    if (full) {
      monoText(ctx, x, a.y2 - 36, w, buf, th.text, LV_TEXT_ALIGN_LEFT);
      drawMeter(ctx, x, a.y2 - 17, w, 10, percent(pc.vramUsed, pc.vramTotal));
    } else monoText(ctx, x, a.y2 - 18, w, buf, th.text, LV_TEXT_ALIGN_LEFT);
  }
}

void onPanel(lv_event_t *e) {
  if (monSheet.open) return;
  fullMode = (intptr_t)lv_event_get_user_data(e);
  nav(fullScr);
}

lv_obj_t *makePanel(lv_obj_t *scr, int x, int y, int w, int h, int id) {
  lv_obj_t *panel = lv_obj_create(scr);
  lv_obj_remove_style_all(panel);
  lv_obj_set_pos(panel, x, y);
  lv_obj_set_size(panel, w, h);
  lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_event_cb(panel, drawPanel, LV_EVENT_DRAW_MAIN, (void *)(intptr_t)id);
  return panel;
}

#include "app_osu.h"

void buildPc() {
  lv_obj_t *title = pcText(pcScr, "PC", 0xFFFFFF);
  lv_obj_set_style_text_font(title, &lv_font_montserrat_24, 0);
  lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 8);
  pcState = pcText(pcScr, "No data", 0x8E8E93);
  lv_obj_align(pcState, LV_ALIGN_BOTTOM_MID, 0, -4);
  auto addPcTile = [&](int x, const char *sym, const char *name, lv_obj_t **target) {
    lv_obj_t *b = makeBox(pcScr, 96, 100);
    lv_obj_set_style_radius(b, 16, 0);
    lv_obj_set_pos(b, x, 42);
    lv_obj_add_event_cb(b, [](lv_event_t *e) {
      lv_obj_t **dst = (lv_obj_t **)lv_event_get_user_data(e);
      if (dst && *dst) nav(*dst);
    }, LV_EVENT_CLICKED, target);
    if (sym) {
      lv_obj_t *ico = lv_label_create(b);
      lv_obj_set_style_text_font(ico, &lv_font_montserrat_24, 0);
      lv_label_set_text(ico, sym);
      lv_obj_align(ico, LV_ALIGN_CENTER, 0, -14);
    } else {
      lv_obj_t *ring = lv_obj_create(b);
      lv_obj_remove_style_all(ring);
      lv_obj_set_size(ring, 26, 26);
      lv_obj_set_style_radius(ring, LV_RADIUS_CIRCLE, 0);
      lv_obj_set_style_border_width(ring, 3, 0);
      lv_obj_set_style_border_color(ring, lv_color_white(), 0);
      lv_obj_set_style_border_opa(ring, LV_OPA_COVER, 0);
      lv_obj_clear_flag(ring, LV_OBJ_FLAG_CLICKABLE);
      lv_obj_align(ring, LV_ALIGN_CENTER, 0, -14);
    }
    lv_obj_t *lbl = lv_label_create(b);
    lv_obj_set_style_text_font(lbl, &fontBody, 0);
    lv_obj_set_style_text_color(lbl, lv_color_white(), 0);
    lv_label_set_text(lbl, name);
    lv_obj_align(lbl, LV_ALIGN_CENTER, 0, 22);
  };
  addPcTile(10, LV_SYMBOL_CHARGE, "Monitor", &monScr);
  addPcTile(112, LV_SYMBOL_CALL, "Discord", &dcScr);
  addPcTile(214, nullptr, "osu!", &osuScr);

  int place[3][4] = {{4, 2, 312, 86}, {4, 92, 154, 78}, {162, 92, 154, 78}};
  for (int i = 0; i < 3; i++) {
    monPanels[i] = makePanel(monScr, place[i][0], place[i][1], place[i][2], place[i][3], i);
    lv_obj_add_event_cb(monPanels[i], onPanel, LV_EVENT_CLICKED, (void *)(intptr_t)i);
  }
  fullPanel = makePanel(fullScr, 4, 4, 312, 164, 0);

  monTheme = constrain(prefs.getInt("mtheme", 0), 0, MON_THEME_COUNT - 1);
  monGraphMode = constrain(prefs.getInt("mgr", 1), 0, 2);
  monLayout = constrain(prefs.getInt("mlay", 2), 0, 2);
  monBoxStyle = constrain(prefs.getInt("mbox", 1), 0, 2);
  sheetInit(monSheet, monScr, "Monitor Options", monSheetSync);
  monOptThemeVal = sheetAddTile(monSheet, 10, 40, 146, 54, "Theme", "Default", onMonTheme);
  monOptGraphVal = sheetAddTile(monSheet, 164, 40, 146, 54, "Graph", "Line", onMonGraph);
  monOptLayoutVal = sheetAddTile(monSheet, 10, 100, 146, 54, "Layout", "Cards", onMonLayout);
  monOptStyleVal = sheetAddTile(monSheet, 164, 100, 146, 54, "Style", "Filled", onMonStyle);
  monApplyTheme();
}

void showStats(const char *line) {
  if (strncmp(line, "PC2 ", 4)) return;
  int v[43], n = 0;
  for (const char *q = line + 4; n < 43;) {
    char *end;
    long x = strtol(q, &end, 10);
    if (end == q) break;
    v[n++] = x;
    q = end;
  }
  if (n < 11 || n < 11 + v[10] || v[10] < 0 || v[10] > 32) return;
  pc = {v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9], v[10], {0}};
  for (int i = 0; i < pc.cores; i++) pc.core[i] = constrain(v[11 + i], 0, 100);
  lastPc = millis();
  memmove(cpuHist, cpuHist + 1, 59);
  memmove(gpuHist, gpuHist + 1, 59);
  cpuHist[59] = constrain(pc.cpu, 0, 100);
  gpuHist[59] = constrain(pc.gpu, 0, 100);
  lv_obj_invalidate(monScr);
  lv_obj_invalidate(fullScr);
}

// Reads USB data and switches to PC mode when it starts
uint32_t lastPcMedia = 0;
String pcMediaTitle, pcMediaArtist, pcMediaStatus;

void applyMediaUi() {
  if (!titleLabel || !artistLabel || !statusLabel) return;
  bool showArt = mediaArtMode != 2 && artBuf && artGot > 0;
  if (artBgImg) {
    if (showArt) lv_obj_clear_flag(artBgImg, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(artBgImg, LV_OBJ_FLAG_HIDDEN);
  }
  if (artBgDim) {
    lv_obj_set_style_bg_opa(artBgDim, mediaArtMode == 1 ? LV_OPA_20 : LV_OPA_50, 0);
    if (showArt) lv_obj_clear_flag(artBgDim, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(artBgDim, LV_OBJ_FLAG_HIDDEN);
  }
  applyMediaPillColor();
  if (volLabel) lv_obj_add_flag(volLabel, LV_OBJ_FLAG_HIDDEN);
  bool fresh = lastPcMedia && (millis() - lastPcMedia < 12000);
  lv_label_set_text(titleLabel, fresh && pcMediaTitle.length() ? pcMediaTitle.c_str() : "No PC media");
  lv_label_set_text(artistLabel, fresh ? pcMediaArtist.c_str() : "");
  lv_label_set_text(statusLabel, "");
}

void pcMediaParse(const char *line) {
  if (strncmp(line, "META:", 5) != 0) return;
  String s(line + 5);
  int p1 = s.indexOf('\t');
  int p2 = p1 >= 0 ? s.indexOf('\t', p1 + 1) : -1;
  int p3 = p2 >= 0 ? s.indexOf('\t', p2 + 1) : -1;
  if (p1 < 0 || p2 < 0) return;

  pcMediaStatus = s.substring(0, p1);
  pcMediaTitle  = s.substring(p1 + 1, p2);
  pcMediaArtist = p3 >= 0 ? s.substring(p2 + 1, p3) : s.substring(p2 + 1);
  lastPcMedia = millis();
  if (millis() >= pcPlayHoldUntil) showPlaying(pcMediaStatus == "Playing");
  if (p3 >= 0) {
    String rest = s.substring(p3 + 1);
    int p4 = rest.indexOf('\t');
    if (p4 >= 0) {
      int posSec = rest.substring(0, p4).toInt();
      int durSec = rest.substring(p4 + 1).toInt();
      if (durSec > 0) {
        trackDur = durSec;
        trackPos = posSec;
        posStamp = millis();
      }
    }
  }
  if (lv_scr_act() == mediaScr) applyMediaUi();
}

void checkPc() {
  static char line[256];
  static int len = 0;
  if (artReading && millis() - artLastByteMs > 350) {
    artReading = false;
    artGot = 0;
    artChunk = 0;
    artHdrLen = 0;
    Serial.println("ART_TIMEOUT");
  }
  while (Serial.available()) {
    uint8_t c = (uint8_t)Serial.read();
    if (artFeedByte(c)) { len = 0; continue; }
    if (c == '\n') { line[len] = 0; len = 0; showStats(line); dcParse(line); pcMediaParse(line); osuParse(line); pcTimeParse(line); pcSleepParse(line); }
    else if (len < 255) line[len++] = (char)c;
  }
  bool now = lastPc && millis() - lastPc < 12000;
  lv_obj_t *scr = lv_scr_act();
  if (now && (scr == pcScr || scr == monScr || scr == fullScr || scr == dcScr || scr == osuScr)) lv_disp_trig_activity(NULL);  // stay awake
  static uint32_t lastAutoPc = 0;
  static uint32_t pcAutoCooldownUntil = 0;
  if (scr == pcScr) pcAutoCooldownUntil = millis() + 4000;
  if (now != pcActive) {
    pcActive = now;
    if (!now) playing = false;
    lv_label_set_text(pcState, now ? "" : "No data");
    if (scr == mediaScr) applyMediaUi();
    if (!now && (scr == pcScr || scr == monScr || scr == fullScr || scr == osuScr)) nav(homeScr);
  }
  static bool pcSessionEntered = false;
  if (!now) pcSessionEntered = false;
  if (now && !pcSessionEntered && millis() > pcAutoCooldownUntil) {
    pcSessionEntered = true;
    if (scr != pcScr && scr != monScr && scr != fullScr && scr != mediaScr && scr != osuScr) {
      if (!pcManualSleep) wake();
      nav(pcScr);
    }
  }
}

void buildUi() {
  fontJpBody = jp_16;
  fontJpBody.fallback = &lv_font_montserrat_16;
  fontBody = inter_16;
  fontBody.fallback = &fontJpBody;
  fontJpTitle = jp_20;
  fontJpTitle.fallback = &lv_font_montserrat_16;
  fontTitle = inter_20;
  fontTitle.fallback = &fontJpTitle;
  homeScr = makeScreen();
  mediaScr = makeScreen();
  settingsScr = makeScreen();
  drawerScr = makeScreen();
  lookScr = makeScreen();
  pcScr = makeScreen();
  monScr = makeScreen();
  fullScr = makeScreen();
  dcScr = makeScreen();
  timerScr = makeScreen();
  osuScr = makeScreen();
  lv_obj_t *screens[] = {homeScr, mediaScr, settingsScr, drawerScr, lookScr, pcScr, monScr, fullScr, dcScr, timerScr, osuScr, lv_layer_top()};
  for (lv_obj_t *scr : screens) lv_obj_set_style_text_font(scr, &fontBody, 0);
  buildSettings();
  buildDrawer();
  lv_obj_add_event_cb(homeScr, onHomeSwipe, LV_EVENT_GESTURE, NULL);
  buildMedia();

  lv_scr_load(homeScr);
  clockLabel = makeText(LV_ALIGN_TOP_MID, 0, 40, 200);
  lv_obj_set_style_text_font(clockLabel, &inter_48, 0);
  lv_label_set_text(clockLabel, "--:--");  // 48px font: digits, ":" and "-"
  dateLabel = makeText(LV_ALIGN_TOP_MID, 0, 92, 220);
  homeStatus = makeText(LV_ALIGN_TOP_MID, 0, 132, 280);
  lv_obj_t *backScreens[] = {settingsScr, lookScr, pcScr, monScr, fullScr, dcScr, timerScr, osuScr};
  for (lv_obj_t *scr : backScreens) lv_obj_add_event_cb(scr, onBackSwipe, LV_EVENT_GESTURE, NULL);
  lv_obj_add_event_cb(drawerScr, onBackSwipe, LV_EVENT_GESTURE, NULL);
  lv_label_set_long_mode(dateLabel, LV_LABEL_LONG_WRAP);
  dial = lv_obj_create(homeScr);
  lv_obj_remove_style_all(dial);
  lv_obj_set_size(dial, 150, 150);
  lv_obj_clear_flag(dial, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_event_cb(dial, drawDial, LV_EVENT_DRAW_MAIN, NULL);
  buildLook();
  buildPc();
  lv_obj_add_event_cb(pcScr, onPcSwipe, LV_EVENT_GESTURE, NULL);
  buildDiscord();
  buildTimer();
  buildOsu();
  applyFace();
  lv_timer_create(updateClock, 200, NULL);
}

void setup()
{
  pinMode(0, INPUT_PULLUP);  // BOOT button
#ifdef DEV_DEVICE_INIT
  DEV_DEVICE_INIT();
#endif

  Serial.setRxBufferSize(4096);
  Serial.begin(115200);
  // Serial.setDebugOutput(true);
  // while(!Serial);
  Serial.println("Arduino_GFX LVGL_Arduino_v8 example ");
  String LVGL_Arduino = String('V') + lv_version_major() + "." + lv_version_minor() + "." + lv_version_patch();
  Serial.println(LVGL_Arduino);

  // Init Display
  if (!gfx->begin(80000000))
  {
    Serial.println("gfx->begin() failed!");
  }
  lcd_reg_init();
  gfx->setRotation(ROTATION);
  gfx->fillScreen(RGB565_BLACK);

#ifdef GFX_BL
  prefs.begin("phone", false);
  brightness = constrain(prefs.getInt("bright", 160), 10, 255);
  ledcAttach(GFX_BL, 5000, 8);
  ledcWrite(GFX_BL, brightness);
#endif

  // Init touch device
  //touch_init(gfx->width(), gfx->height(), gfx->getRotation());
  Wire.begin(Touch_I2C_SDA, Touch_I2C_SCL);
  bsp_touch_init(&Wire, Touch_RST, Touch_INT, gfx->getRotation(), gfx->width(), gfx->height());
  lv_init();

#if LV_USE_LOG != 0
  lv_log_register_print_cb(my_print); /* register print function for debugging */
#endif

  screenWidth = gfx->width();
  screenHeight = gfx->height();

#ifdef DIRECT_RENDER_MODE
  bufSize = screenWidth * 40;
#else
  bufSize = screenWidth * 40;
#endif

#ifdef ESP32
#if defined(DIRECT_RENDER_MODE) && (defined(CANVAS) || defined(RGB_PANEL) || defined(DSI_PANEL))
  disp_draw_buf = (lv_color_t *)gfx->getFramebuffer();
#else  // !(defined(DIRECT_RENDER_MODE) && (defined(CANVAS) || defined(RGB_PANEL) || defined(DSI_PANEL)))
  disp_draw_buf = (lv_color_t *)heap_caps_malloc(bufSize * 2, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!disp_draw_buf)
  {
    // remove MALLOC_CAP_INTERNAL flag try again
    disp_draw_buf = (lv_color_t *)heap_caps_malloc(bufSize * 2, MALLOC_CAP_8BIT);
  }
#endif // !(defined(DIRECT_RENDER_MODE) && (defined(CANVAS) || defined(RGB_PANEL) || defined(DSI_PANEL)))
#else // !ESP32
  Serial.println("LVGL disp_draw_buf heap_caps_malloc failed! malloc again...");
  disp_draw_buf = (lv_color_t *)malloc(bufSize * 2);
#endif // !ESP32
  if (!disp_draw_buf)
  {
    Serial.println("LVGL disp_draw_buf allocate failed!");
  }
  else
  {
    lv_disp_draw_buf_init(&draw_buf, disp_draw_buf, NULL, bufSize);

    /* Initialize the display */
    lv_disp_drv_init(&disp_drv);
    /* Change the following line to your display resolution */
    disp_drv.hor_res = screenWidth;
    disp_drv.ver_res = screenHeight;
    disp_drv.flush_cb = my_disp_flush;
    disp_drv.draw_buf = &draw_buf;
#ifdef DIRECT_RENDER_MODE
    disp_drv.direct_mode = true;
#endif
    lv_disp_drv_register(&disp_drv);

    /* Initialize the (dummy) input device driver */
    static lv_indev_drv_t indev_drv;
    lv_indev_drv_init(&indev_drv);
    indev_drv.type = LV_INDEV_TYPE_POINTER;
    indev_drv.read_cb = touchpad_read_cb;
    lv_indev_drv_register(&indev_drv);
    
    buildUi();
  }

  artEnsureBuf(ART_W * ART_H * 2);
  Serial.println("Setup done");
}

void loop()
{
  handleBootButton();
  if (monScr) { checkPc(); checkSleep(); }
  if (timerScr) appTimerTick();
  if (artDirty) { artDirty = false; artApply(); }
  lv_timer_handler(); /* let the GUI do its work */

#ifdef DIRECT_RENDER_MODE
#if defined(CANVAS) || defined(RGB_PANEL) || defined(DSI_PANEL)
  gfx->flush();
#else // !(defined(CANVAS) || defined(RGB_PANEL) || defined(DSI_PANEL))
#if (LV_COLOR_16_SWAP != 0)
  gfx->draw16bitBeRGBBitmap(0, 0, (uint16_t *)disp_draw_buf, screenWidth, screenHeight);
#else
  gfx->draw16bitRGBBitmap(0, 0, (uint16_t *)disp_draw_buf, screenWidth, screenHeight);
#endif
#endif // !(defined(CANVAS) || defined(RGB_PANEL) || defined(DSI_PANEL))
#else  // !DIRECT_RENDER_MODE
#ifdef CANVAS
  gfx->flush();
#endif
#endif // !DIRECT_RENDER_MODE

  if (!artReading) delay(5);
}
