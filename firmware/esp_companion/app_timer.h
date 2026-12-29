#pragma once

// ---- Desk Timer / Pomodoro ----
const int TMR_PRESETS[] = {25 * 60, 5 * 60, 15 * 60, 10 * 60};
const char *TMR_NAMES[] = {"FOCUS", "BREAK", "LONG", "TIMER"};
int tmrMode = 0;
int tmrTotalSec = 25 * 60;
int tmrRemSec = 25 * 60;
int tmrRounds = 0;
bool tmrRunning = false, tmrDone = false, tmrStayAwake = true;
uint32_t tmrEndMs = 0, tmrLastDraw = 0;

lv_obj_t *tmrModeLbl = nullptr, *tmrRoundLbl = nullptr, *tmrDigits = nullptr;
lv_obj_t *tmrBarFill = nullptr, *tmrPlayBtn = nullptr, *tmrPlayIco = nullptr;
AppSheet tmrSheet;
lv_obj_t *tmrOptModeBtn = nullptr, *tmrOptModeVal = nullptr;
lv_obj_t *tmrOptWakeBtn = nullptr, *tmrOptWakeVal = nullptr;

bool timerKeepAwake() {
  return lv_scr_act() == timerScr && tmrStayAwake && (tmrRunning || tmrDone);
}

void tmrSheetSync() {
  if (tmrOptModeVal) lv_label_set_text(tmrOptModeVal, TMR_NAMES[tmrMode]);
  if (tmrOptWakeVal && tmrOptWakeBtn) {
    lv_label_set_text(tmrOptWakeVal, tmrStayAwake ? "On" : "Off");
    lv_obj_set_style_bg_color(tmrOptWakeBtn, lv_color_hex(tmrStayAwake ? 0xFFFFFF : 0x1C1C1E), 0);
    lv_obj_set_style_text_color(tmrOptWakeVal, lv_color_hex(tmrStayAwake ? 0x111111 : 0x8E8E93), 0);
  }
}

void tmrDraw() {
  if (!tmrDigits) return;
  char buf[16];
  int s = max(0, tmrRemSec);
  snprintf(buf, sizeof(buf), "%02d:%02d", s / 60, s % 60);
  lv_label_set_text(tmrDigits, buf);
  lv_label_set_text(tmrModeLbl, tmrDone ? "DONE" : TMR_NAMES[tmrMode]);
  lv_label_set_text_fmt(tmrRoundLbl, "#%d", tmrRounds);

  bool flash = tmrDone && ((millis() / 450) % 2 == 0);
  uint32_t digCol = flash ? (monoUi ? 0x6E6E73 : 0x50FA7B) : 0xFFFFFF;
  lv_obj_set_style_text_color(tmrDigits, lv_color_hex(digCol), 0);
  lv_obj_set_style_text_color(tmrModeLbl, lv_color_hex(tmrDone ? (monoUi ? 0xFFFFFF : 0x50FA7B) : 0x8E8E93), 0);

  int w = tmrTotalSec > 0 ? (int)((int64_t)(tmrTotalSec - s) * 292 / tmrTotalSec) : 0;
  lv_obj_set_width(tmrBarFill, constrain(w, 0, 292));

  lv_obj_set_style_bg_color(tmrPlayBtn, lv_color_hex(tmrRunning ? 0xFFFFFF : 0x1C1C1E), 0);
  lv_label_set_text(tmrPlayIco, tmrRunning ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY);
  lv_obj_set_style_text_color(tmrPlayIco, lv_color_hex(tmrRunning ? 0x111111 : 0xFFFFFF), 0);
}

void tmrSetMode(int m) {
  tmrMode = m % 4;
  tmrRunning = false;
  tmrDone = false;
  tmrTotalSec = tmrRemSec = TMR_PRESETS[tmrMode];
  tmrDraw();
  tmrSheetSync();
}

void onTmrPlay(lv_event_t *) {
  if (tmrDone) {
    tmrDone = false;
    if (tmrMode == 0) {
      tmrRounds++;
      tmrSetMode(tmrRounds % 4 == 0 ? 2 : 1);
    } else {
      tmrSetMode(0);
    }
    return;
  }
  if (tmrRunning) {
    tmrRemSec = max(0, (int)((int32_t)(tmrEndMs - millis()) + 999) / 1000);
    tmrRunning = false;
  } else {
    if (tmrRemSec <= 0) tmrRemSec = tmrTotalSec;
    tmrEndMs = millis() + (uint32_t)tmrRemSec * 1000UL;
    tmrRunning = true;
  }
  tmrDraw();
}

void onTmrReset(lv_event_t *) {
  tmrRunning = false;
  tmrDone = false;
  tmrRemSec = tmrTotalSec;
  tmrDraw();
}

void onTmrStep(lv_event_t *e) {
  if (tmrRunning) return;
  int delta = (intptr_t)lv_event_get_user_data(e);
  tmrDone = false;
  tmrTotalSec = constrain(tmrTotalSec + delta, 60, 99 * 60);
  tmrRemSec = tmrTotalSec;
  tmrDraw();
}

void onTmrMode(lv_event_t *) { tmrSetMode(tmrMode + 1); }

void onTmrWake(lv_event_t *) {
  tmrStayAwake = !tmrStayAwake;
  prefs.putBool("twake", tmrStayAwake);
  tmrSheetSync();
}

bool tmrBack() {
  if (tmrSheet.open) { sheetSet(tmrSheet, false); return true; }
  return false;
}

void buildTimer() {
  tmrStayAwake = prefs.getBool("twake", true);
  tmrModeLbl = uiText(timerScr, "FOCUS", 0x8E8E93, true);
  lv_obj_set_pos(tmrModeLbl, 14, 10);
  lv_obj_add_flag(tmrModeLbl, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(tmrModeLbl, onTmrMode, LV_EVENT_CLICKED, NULL);

  tmrRoundLbl = uiText(timerScr, "#0", 0x8E8E93, true);
  lv_obj_align(tmrRoundLbl, LV_ALIGN_TOP_RIGHT, -14, 10);

  tmrDigits = lv_label_create(timerScr);
  lv_obj_set_style_text_font(tmrDigits, &inter_48, 0);
  lv_obj_set_style_text_color(tmrDigits, lv_color_white(), 0);
  lv_obj_align(tmrDigits, LV_ALIGN_TOP_MID, 0, 32);

  lv_obj_t *barBg = lv_obj_create(timerScr);
  lv_obj_remove_style_all(barBg);
  lv_obj_set_size(barBg, 292, 4);
  lv_obj_set_pos(barBg, 14, 92);
  lv_obj_set_style_bg_color(barBg, lv_color_hex(0x2C2C2E), 0);
  lv_obj_set_style_bg_opa(barBg, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(barBg, 2, 0);

  tmrBarFill = lv_obj_create(barBg);
  lv_obj_remove_style_all(tmrBarFill);
  lv_obj_set_size(tmrBarFill, 0, 4);
  lv_obj_set_style_bg_color(tmrBarFill, lv_color_white(), 0);
  lv_obj_set_style_bg_opa(tmrBarFill, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(tmrBarFill, 2, 0);

  auto addBtn = [&](int x, int w, const char *sym, lv_event_cb_t cb, int data) {
    lv_obj_t *b = makeBox(timerScr, w, 56);
    lv_obj_set_style_radius(b, 16, 0);
    lv_obj_set_pos(b, x, 106);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, (void *)(intptr_t)data);
    lv_obj_t *l = lv_label_create(b);
    lv_obj_set_style_text_font(l, &lv_font_montserrat_24, 0);
    lv_label_set_text(l, sym);
    lv_obj_center(l);
    return b;
  };
  addBtn(10, 56, LV_SYMBOL_MINUS, onTmrStep, -60);
  tmrPlayBtn = makeBox(timerScr, 116, 56);
  lv_obj_set_style_radius(tmrPlayBtn, 16, 0);
  lv_obj_set_pos(tmrPlayBtn, 72, 106);
  lv_obj_add_event_cb(tmrPlayBtn, onTmrPlay, LV_EVENT_CLICKED, NULL);
  tmrPlayIco = lv_label_create(tmrPlayBtn);
  lv_obj_set_style_text_font(tmrPlayIco, &lv_font_montserrat_24, 0);
  lv_obj_center(tmrPlayIco);
  addBtn(194, 56, LV_SYMBOL_PLUS, onTmrStep, 60);
  addBtn(256, 54, LV_SYMBOL_REFRESH, onTmrReset, 0);

  sheetInit(tmrSheet, timerScr, "Timer", tmrSheetSync);
  tmrOptModeVal = sheetAddTile(tmrSheet, 10, 40, 146, 58, "Preset", "FOCUS", onTmrMode, &tmrOptModeBtn);
  tmrOptWakeVal = sheetAddTile(tmrSheet, 164, 40, 146, 58, "Stay awake", "On", onTmrWake, &tmrOptWakeBtn);
  tmrDraw();
}

void appTimerTick() {
  if (tmrRunning) {
    int32_t left = (int32_t)(tmrEndMs - millis());
    if (left <= 0) {
      tmrRunning = false;
      tmrDone = true;
      tmrRemSec = 0;
      wake();
      tmrDraw();
      return;
    }
    int sec = (left + 999) / 1000;
    if (sec != tmrRemSec) {
      tmrRemSec = sec;
      tmrDraw();
    }
  } else if (tmrDone && lv_scr_act() == timerScr && millis() - tmrLastDraw > 450) {
    tmrLastDraw = millis();
    tmrDraw();
  }
}
