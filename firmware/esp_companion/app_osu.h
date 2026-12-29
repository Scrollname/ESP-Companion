#pragma once

extern "C" {
  LV_FONT_DECLARE(osu_bold_11);
  LV_FONT_DECLARE(osu_reg_16);
  LV_FONT_DECLARE(osu_reg_28);
}

// ---- osu!lazer Companion (slanted cards + streamer key overlay) ----
const int OSU_TRAIL_LEN = 64;

int osuState = -1;  // 2=play, 5=selectPlay, 7=results
int osuBpm = 0, osuPpCur = 0, osuPpFc = 0, osuPp100 = 0, osuPp98 = 0, osuPp95 = 0;
int osu300 = 0, osu100 = 0, osu50 = 0, osuMiss = 0, osuCombo = 0;
char osuAr[8] = "-", osuCs[8] = "-", osuOd[8] = "-", osuSr[8] = "-";
char osuAcc[10] = "0.00", osuMods[16] = "NM";
uint32_t osuLastRx = 0;

uint8_t osuKeyMask = 0, osuKeyLatch = 0;
int osuKeyCnt[4] = {0, 0, 0, 0};
int osuKps = 0, osuPeakKps = 0;
uint8_t osuTrail[OSU_TRAIL_LEN] = {0};
int osuTrailHead = 0, osuTrailActive = 0;

int osuLayout = 0;    // 0 Split, 1 Stats, 2 Keys
bool osu4k = false;   // false=2K (K1/K2), true=4K (K1/K2/M1/M2)
bool osuAuto = false; // auto-open on map start

lv_obj_t *osuPanel = nullptr;
AppSheet osuSheet;
lv_obj_t *osuOptLayVal = nullptr, *osuOptKeysBtn = nullptr, *osuOptKeysVal = nullptr;
lv_obj_t *osuOptAutoBtn = nullptr, *osuOptAutoVal = nullptr, *osuOptPeakVal = nullptr;

static bool osuNextField(const char *&p, char *out, size_t n) {
  if (!p) { out[0] = 0; return false; }
  const char *sep = strchr(p, '|');
  size_t len = sep ? (size_t)(sep - p) : strlen(p);
  if (len >= n) len = n - 1;
  memcpy(out, p, len);
  out[len] = 0;
  p = sep ? sep + 1 : nullptr;
  return true;
}

static uint32_t osuStarColor(float sr) {
  if (monoUi) return 0xFFFFFF;
  if (sr < 2.0f) return 0x4FC0FF;
  if (sr < 3.0f) return 0x66FF99;
  if (sr < 4.0f) return 0xF6F05C;
  if (sr < 5.0f) return 0xFF8068;
  if (sr < 6.0f) return 0xFF4E88;
  if (sr < 7.0f) return 0xC645B8;
  if (sr < 8.0f) return 0x6563DE;
  return 0x222040;
}

static void osuDrawSlant(lv_draw_ctx_t *ctx, int x, int y, int w, int h, int skew,
                         uint32_t fillCol, uint32_t borderCol = 0) {
  lv_point_t pts[4] = {
    {(lv_coord_t)(x + skew), (lv_coord_t)y},
    {(lv_coord_t)(x + w - 1), (lv_coord_t)y},
    {(lv_coord_t)(x + w - 1 - skew), (lv_coord_t)(y + h - 1)},
    {(lv_coord_t)x, (lv_coord_t)(y + h - 1)},
  };
  lv_draw_rect_dsc_t rd;
  lv_draw_rect_dsc_init(&rd);
  rd.bg_color = lv_color_hex(fillCol);
  rd.bg_opa = LV_OPA_COVER;
  lv_draw_polygon(ctx, &rd, pts, 4);

  if (borderCol) {
    lv_draw_line_dsc_t ld;
    lv_draw_line_dsc_init(&ld);
    ld.color = lv_color_hex(borderCol);
    ld.width = 1;
    ld.round_start = 1;
    ld.round_end = 1;
    for (int i = 0; i < 4; i++) {
      lv_draw_line(ctx, &ld, &pts[i], &pts[(i + 1) % 4]);
    }
  }
}

static void osuDrawPill(lv_draw_ctx_t *ctx, int x, int y, int w, int h, uint32_t bg,
                        const char *txt, uint32_t fg, bool star = false) {
  lv_draw_rect_dsc_t rd;
  lv_draw_rect_dsc_init(&rd);
  rd.radius = h / 2;
  rd.bg_color = lv_color_hex(bg);
  rd.bg_opa = LV_OPA_COVER;
  lv_area_t a = {(lv_coord_t)x, (lv_coord_t)y, (lv_coord_t)(x + w - 1), (lv_coord_t)(y + h - 1)};
  lv_draw_rect(ctx, &rd, &a);

  if (star) {
    int cx = x + 10, cy = y + h / 2;
    lv_draw_line_dsc_t ld;
    lv_draw_line_dsc_init(&ld);
    ld.color = lv_color_hex(fg);
    ld.width = 2;
    ld.round_start = ld.round_end = 1;
    static const int8_t dx[5] = {0, 4, 2, -2, -4};
    static const int8_t dy[5] = {-4, -1, 3, 3, -1};
    lv_point_t c = {(lv_coord_t)cx, (lv_coord_t)cy};
    for (int i = 0; i < 5; i++) {
      lv_point_t tip = {(lv_coord_t)(cx + dx[i]), (lv_coord_t)(cy + dy[i])};
      lv_draw_line(ctx, &ld, &c, &tip);
    }
    drawFontText(ctx, x + 16, y + (h - osu_bold_11.line_height) / 2, w - 18,
                 &osu_bold_11, txt, fg, LV_TEXT_ALIGN_CENTER);
  } else {
    drawFontText(ctx, x, y + (h - osu_bold_11.line_height) / 2, w,
                 &osu_bold_11, txt, fg, LV_TEXT_ALIGN_CENTER);
  }
}

bool osuBack() {
  if (osuSheet.open) { sheetSet(osuSheet, false); return true; }
  return false;
}

void osuCloseSheet() {
  if (osuSheet.open) sheetSet(osuSheet, false);
}

bool osuHandleSwipe(lv_dir_t dir) {
  return sheetHandleGesture(osuSheet, dir);
}

void osuSheetSync() {
  static const char *LAYS[] = {"Split", "Stats", "Keys"};
  if (osuOptLayVal) lv_label_set_text(osuOptLayVal, LAYS[constrain(osuLayout, 0, 2)]);
  if (osuOptKeysBtn && osuOptKeysVal) {
    lv_obj_set_style_bg_color(osuOptKeysBtn, lv_color_hex(osu4k ? 0xFFFFFF : 0x1C1C1E), 0);
    lv_label_set_text(osuOptKeysVal, osu4k ? "4K" : "2K");
    lv_obj_set_style_text_color(osuOptKeysVal, lv_color_hex(osu4k ? 0x111111 : 0xFFFFFF), 0);
  }
  if (osuOptAutoBtn && osuOptAutoVal) {
    lv_obj_set_style_bg_color(osuOptAutoBtn, lv_color_hex(osuAuto ? 0xFFFFFF : 0x1C1C1E), 0);
    lv_label_set_text(osuOptAutoVal, osuAuto ? "On" : "Off");
    lv_obj_set_style_text_color(osuOptAutoVal, lv_color_hex(osuAuto ? 0x111111 : 0x8E8E93), 0);
  }
  if (osuOptPeakVal) lv_label_set_text_fmt(osuOptPeakVal, "%d KPS", osuPeakKps);
}

void osuRefresh() {
  uint32_t bg = monoUi ? 0x000000 : 0x14171F;
  if (osuScr) {
    lv_obj_set_style_bg_color(osuScr, lv_color_hex(bg), 0);
    lv_obj_invalidate(osuScr);
  }
  if (osuPanel) lv_obj_invalidate(osuPanel);
}

void onOsuLay(lv_event_t *) {
  osuLayout = (osuLayout + 1) % 3;
  prefs.putInt("osulay", osuLayout);
  osuSheetSync();
  osuRefresh();
}

void onOsuKeys(lv_event_t *) {
  osu4k = !osu4k;
  prefs.putBool("osu4k", osu4k);
  osuSheetSync();
  osuRefresh();
}

void onOsuAuto(lv_event_t *) {
  osuAuto = !osuAuto;
  prefs.putBool("osuauto", osuAuto);
  osuSheetSync();
}

void onOsuResetPeak(lv_event_t *) {
  osuPeakKps = 0;
  osuSheetSync();
  osuRefresh();
}

static void osuDrawKeysPane(lv_draw_ctx_t *ctx, int x, int y, int w, int h, bool wide) {
  uint32_t cardBg = monoUi ? 0x141416 : 0x1B202A;
  uint32_t border = monoUi ? 0x3A3A3C : 0x2B3344;
  uint32_t laneBg = monoUi ? 0x262628 : 0x252D3D;
  uint32_t dim    = monoUi ? 0x8E8E93 : 0x8B96A8;
  uint32_t pink   = monoUi ? 0xFFFFFF : 0xFF66AA;

  lv_draw_rect_dsc_t fd;
  lv_draw_rect_dsc_init(&fd);
  fd.radius = 12;
  fd.bg_color = lv_color_hex(cardBg);
  fd.bg_opa = LV_OPA_COVER;
  fd.border_color = lv_color_hex(border);
  fd.border_width = 1;
  lv_area_t fa = {(lv_coord_t)x, (lv_coord_t)y, (lv_coord_t)(x + w - 1), (lv_coord_t)(y + h - 1)};
  lv_draw_rect(ctx, &fd, &fa);

  char buf[32];
  if (wide) {
    osuDrawSlant(ctx, x + 8, y + 6, 118, 24, 5, monoUi ? 0x222224 : 0x242B38, pink);
    snprintf(buf, sizeof(buf), "%d KPS", osuKps);
    drawFontText(ctx, x + 12, y + 10, 110, &osu_reg_16, buf, 0xFFFFFF, LV_TEXT_ALIGN_CENTER);

    osuDrawSlant(ctx, x + w - 118, y + 6, 110, 24, 5, monoUi ? 0x222224 : 0x242B38, 0);
    snprintf(buf, sizeof(buf), "PEAK %d", osuPeakKps);
    drawFontText(ctx, x + w - 114, y + 13, 102, &osu_bold_11, buf, dim, LV_TEXT_ALIGN_CENTER);
  } else {
    snprintf(buf, sizeof(buf), "%d", osuKps);
    drawFontText(ctx, x + 8, y + 6, 36, &osu_reg_16, buf, osuKps > 0 ? 0xFFFFFF : dim, LV_TEXT_ALIGN_RIGHT);
    drawFontText(ctx, x + 48, y + 10, 40, &osu_bold_11, "KPS", pink, LV_TEXT_ALIGN_LEFT);
  }

  int nKeys = osu4k ? 4 : 2;
  int pad = wide ? 10 : 5;
  int gap = wide ? 8 : (osu4k ? 3 : 5);
  int keyH = wide ? 44 : 36;
  int wfTop = y + (wide ? 35 : 26);
  int wfBot = y + h - keyH - 6;
  int laneW = (w - pad * 2 - gap * (nKeys - 1)) / nKeys;
  const int pxPerTick = 3;
  static const char *KNAME[4] = {"K1", "K2", "M1", "M2"};
  uint32_t kCols[4] = {0x66CCFF, 0xFF66AA, 0xFFCC22, 0x88DA20};

  lv_draw_rect_dsc_t barDsc;
  lv_draw_rect_dsc_init(&barDsc);
  barDsc.radius = 4;
  barDsc.bg_opa = LV_OPA_COVER;

  for (int k = 0; k < nKeys; k++) {
    int lx = x + pad + k * (laneW + gap);
    uint8_t bit = 1 << k;
    uint32_t col = monoUi ? 0xFFFFFF : kCols[k];

    fillRect(ctx, lx + laneW / 2, wfTop, 1, max(1, wfBot - wfTop), laneBg);

    int maxTicks = min(OSU_TRAIL_LEN, (wfBot - wfTop) / pxPerTick + 1);
    barDsc.bg_color = lv_color_hex(col);
    int i = 0;
    while (i < maxTicks) {
      int idx = (osuTrailHead - i + OSU_TRAIL_LEN) % OSU_TRAIL_LEN;
      if (!(osuTrail[idx] & bit)) { i++; continue; }
      int sI = i;
      while (i < maxTicks) {
        int jdx = (osuTrailHead - i + OSU_TRAIL_LEN) % OSU_TRAIL_LEN;
        if (!(osuTrail[jdx] & bit)) break;
        i++;
      }
      int y2 = wfBot - sI * pxPerTick;
      int y1 = max(wfTop, wfBot - i * pxPerTick);
      if (y2 > y1) {
        lv_area_t r = {(lv_coord_t)(lx + 2), (lv_coord_t)y1, (lv_coord_t)(lx + laneW - 3), (lv_coord_t)(y2 - 1)};
        lv_draw_rect(ctx, &barDsc, &r);
      }
    }

    bool down = (osuKeyMask & bit) != 0;
    lv_draw_rect_dsc_t kd;
    lv_draw_rect_dsc_init(&kd);
    kd.radius = 8;
    kd.bg_color = lv_color_hex(down ? col : (monoUi ? 0x222224 : 0x242B38));
    kd.bg_opa = LV_OPA_COVER;
    kd.border_color = lv_color_hex(down ? col : (monoUi ? 0x6E6E73 : col));
    kd.border_width = down ? 2 : 1;
    lv_area_t kb = {(lv_coord_t)lx, (lv_coord_t)(wfBot + 2), (lv_coord_t)(lx + laneW - 1), (lv_coord_t)(wfBot + 2 + keyH - 1)};
    lv_draw_rect(ctx, &kd, &kb);

    uint32_t fg = down ? 0x11141B : 0xFFFFFF;
    uint32_t subFg = down ? 0x1C222B : col;
    drawFontText(ctx, lx, wfBot + (wide ? 6 : 5), laneW, &osu_bold_11, KNAME[k], down ? 0x11141B : subFg, LV_TEXT_ALIGN_CENTER);
    snprintf(buf, sizeof(buf), "%d", (wide || !osu4k) ? osuKeyCnt[k] : (osuKeyCnt[k] % 1000));
    drawFontText(ctx, lx, wfBot + (wide ? 21 : 19), laneW, wide ? &osu_reg_16 : &osu_bold_11, buf, fg, LV_TEXT_ALIGN_CENTER);
  }
}

static void osuDrawStatsPane(lv_draw_ctx_t *ctx, int x, int y, int w, int h, bool wide) {
  uint32_t cardBg  = monoUi ? 0x18181A : 0x202530;
  uint32_t subBg   = monoUi ? 0x141416 : 0x1A1F29;
  uint32_t dim     = monoUi ? 0x8E8E93 : 0x94A0B4;
  uint32_t cCyan   = monoUi ? 0xFFFFFF : 0x66CCFF;
  uint32_t cGreen  = monoUi ? 0xD1D1D6 : 0x88DA20;
  uint32_t cYellow = monoUi ? 0xAEAEB2 : 0xFFCC22;
  uint32_t cRed    = monoUi ? 0x8E8E93 : 0xFF5A6E;
  uint32_t cPink   = monoUi ? 0xFFFFFF : 0xFF66AA;

  bool live = osuLastRx && (millis() - osuLastRx < 10000);
  if (!live) {
    osuDrawSlant(ctx, x + 6, y + 28, w - 12, 108, 10, cardBg, cPink);
    drawFontText(ctx, x, y + 54, w, &osu_reg_28, "osu!", cPink, LV_TEXT_ALIGN_CENTER);
    drawFontText(ctx, x, y + 92, w, &osu_bold_11, "WAITING FOR TOSU...", dim, LV_TEXT_ALIGN_CENTER);
    return;
  }

  bool inPlay = (osuState == 2 || osuState == 7);
  const char *stTxt = osuState == 2 ? "PLAY" : osuState == 5 ? "SELECT" : osuState == 7 ? "RESULT" : "MENU";
  uint32_t stCol = osuState == 2 ? cPink : osuState == 5 ? (monoUi ? 0xFFFFFF : 0xB3FF66) : cCyan;
  float srVal = atof(osuSr);
  uint32_t srBg = osuStarColor(srVal);
  uint32_t srFg = (srVal >= 8.0f && !monoUi) ? 0xFFD966 : 0x11141B;

  // Row 1: osu!lazer top pills (State | ★ Star | Mods)
  osuDrawPill(ctx, x + 2, y + 2, 54, 18, stCol, stTxt, 0x11141B, false);
  osuDrawPill(ctx, x + 60, y + 2, 58, 18, srBg, osuSr, srFg, true);
  const char *modTxt = osuMods[0] ? osuMods : "NM";
  bool hasMods = strcmp(modTxt, "NM") != 0;
  if (wide) {
    osuDrawPill(ctx, x + 122, y + 2, 74, 18, hasMods ? cPink : cardBg, modTxt, hasMods ? 0x11141B : dim, false);
    char bbuf[16];
    snprintf(bbuf, sizeof(bbuf), "%d BPM", osuBpm);
    osuDrawPill(ctx, x + w - 76, y + 2, 74, 18, cardBg, bbuf, cCyan, false);
  } else {
    int mw = w - 124;
    osuDrawPill(ctx, x + 122, y + 2, mw, 18, hasMods ? cPink : cardBg, modTxt, hasMods ? 0x11141B : dim, false);
  }

  char buf[32], buf2[32];

  if (wide) {
    // Row 2: 3 slanted hero cards (ACCURACY | COMBO | PERFORMANCE)
    if (inPlay) {
      osuDrawSlant(ctx, x + 2, y + 25, 98, 50, 6, cardBg);
      drawFontText(ctx, x + 11, y + 31, 80, &osu_bold_11, "ACCURACY", dim, LV_TEXT_ALIGN_LEFT);
      snprintf(buf, sizeof(buf), "%s%%", osuAcc);
      drawFontText(ctx, x + 9, y + 48, 84, &osu_reg_16, buf, 0xFFFFFF, LV_TEXT_ALIGN_LEFT);

      osuDrawSlant(ctx, x + 98, y + 25, 86, 50, 6, cardBg);
      drawFontText(ctx, x + 107, y + 31, 70, &osu_bold_11, "COMBO", dim, LV_TEXT_ALIGN_LEFT);
      snprintf(buf, sizeof(buf), "%dx", osuCombo);
      drawFontText(ctx, x + 105, y + 48, 72, &osu_reg_16, buf, cCyan, LV_TEXT_ALIGN_LEFT);

      osuDrawSlant(ctx, x + 182, y + 25, 128, 50, 6, cardBg);
      drawFontText(ctx, x + 191, y + 31, 110, &osu_bold_11, "PERFORMANCE", dim, LV_TEXT_ALIGN_LEFT);
      snprintf(buf, sizeof(buf), "%d", osuPpCur);
      drawFontText(ctx, x + 189, y + 44, 70, &osu_reg_28, buf, 0xFFFFFF, LV_TEXT_ALIGN_LEFT);
      snprintf(buf2, sizeof(buf2), "/ %dpp", osuPpFc);
      drawFontText(ctx, x + 240, y + 54, 62, &osu_bold_11, buf2, dim, LV_TEXT_ALIGN_RIGHT);
    } else {
      const char *ppLbls[3] = {"100% SS", "98% FC", "95% FC"};
      int ppVals[3] = {osuPp100, osuPp98, osuPp95};
      uint32_t ppCols[3] = {cCyan, cGreen, cYellow};
      for (int i = 0; i < 3; i++) {
        int cx = x + 2 + i * 102;
        osuDrawSlant(ctx, cx, y + 25, 104, 50, 6, cardBg, i == 0 ? cPink : 0);
        drawFontText(ctx, cx + 10, y + 31, 84, &osu_bold_11, ppLbls[i], ppCols[i], LV_TEXT_ALIGN_LEFT);
        snprintf(buf, sizeof(buf), "%d", ppVals[i]);
        drawFontText(ctx, cx + 9, y + 44, 66, &osu_reg_28, buf, 0xFFFFFF, LV_TEXT_ALIGN_LEFT);
        drawFontText(ctx, cx + 68, y + 55, 26, &osu_bold_11, "pp", dim, LV_TEXT_ALIGN_RIGHT);
      }
    }

    // Row 3: 4 slanted outlined cards (GREAT | OK | MEH | MISS) or (AR | CS | OD | BPM)
    const char *jLbl[4] = {"GREAT", "OK", "MEH", "MISS"};
    int jVal[4] = {osu300, osu100, osu50, osuMiss};
    uint32_t jCol[4] = {cCyan, cGreen, cYellow, cRed};
    const char *sLbl[4] = {"AR", "CS", "OD", "BPM"};
    char bpmS[12]; snprintf(bpmS, sizeof(bpmS), "%d", osuBpm);
    const char *sVal[4] = {osuAr, osuCs, osuOd, bpmS};

    for (int i = 0; i < 4; i++) {
      int cx = x + 2 + i * 76;
      osuDrawSlant(ctx, cx, y + 81, 78, 44, 5, subBg, jCol[i]);
      drawFontText(ctx, cx + 9, y + 87, 60, &osu_bold_11, inPlay ? jLbl[i] : sLbl[i], jCol[i], LV_TEXT_ALIGN_LEFT);
      if (inPlay) snprintf(buf, sizeof(buf), "%d", jVal[i]);
      else snprintf(buf, sizeof(buf), "%s", sVal[i]);
      drawFontText(ctx, cx + 8, y + 102, 62, &osu_reg_16, buf, inPlay ? jCol[i] : 0xFFFFFF, LV_TEXT_ALIGN_LEFT);
    }

    // Row 4: 4 subtle slanted stat chips
    const char *bLbl[4] = {"BPM", "AR", "CS", "OD"};
    const char *bVal[4] = {bpmS, osuAr, osuCs, osuOd};
    for (int i = 0; i < 4; i++) {
      int cx = x + 2 + i * 76;
      osuDrawSlant(ctx, cx, y + 130, 78, 32, 5, cardBg);
      drawFontText(ctx, cx + 9, y + 135, 60, &osu_bold_11, bLbl[i], dim, LV_TEXT_ALIGN_LEFT);
      drawFontText(ctx, cx + 8, y + 147, 62, &osu_bold_11, bVal[i], 0xFFFFFF, LV_TEXT_ALIGN_LEFT);
    }
    return;
  }

  // ---- Split Left Pane (w = 212) ----
  // Row 2: 2 slanted hero cards (PERFORMANCE | ACC+COMBO)
  if (inPlay) {
    osuDrawSlant(ctx, x + 2, y + 25, 122, 50, 6, cardBg);
    drawFontText(ctx, x + 10, y + 30, 104, &osu_bold_11, "PERFORMANCE", dim, LV_TEXT_ALIGN_LEFT);
    snprintf(buf, sizeof(buf), "%d", osuPpCur);
    drawFontText(ctx, x + 8, y + 43, 66, &osu_reg_28, buf, 0xFFFFFF, LV_TEXT_ALIGN_LEFT);
    snprintf(buf2, sizeof(buf2), "/%d", osuPpFc);
    drawFontText(ctx, x + 68, y + 54, 46, &osu_bold_11, buf2, dim, LV_TEXT_ALIGN_RIGHT);

    osuDrawSlant(ctx, x + 122, y + 25, 88, 50, 6, cardBg);
    drawFontText(ctx, x + 130, y + 30, 72, &osu_bold_11, "ACCURACY", dim, LV_TEXT_ALIGN_LEFT);
    snprintf(buf, sizeof(buf), "%s%%", osuAcc);
    drawFontText(ctx, x + 129, y + 43, 74, &osu_reg_16, buf, 0xFFFFFF, LV_TEXT_ALIGN_LEFT);
    snprintf(buf2, sizeof(buf2), "%dx", osuCombo);
    drawFontText(ctx, x + 127, y + 60, 74, &osu_bold_11, buf2, cCyan, LV_TEXT_ALIGN_LEFT);
  } else {
    osuDrawSlant(ctx, x + 2, y + 25, 122, 50, 6, cardBg, cPink);
    drawFontText(ctx, x + 10, y + 30, 104, &osu_bold_11, "SS / 100%", cPink, LV_TEXT_ALIGN_LEFT);
    snprintf(buf, sizeof(buf), "%d", osuPp100);
    drawFontText(ctx, x + 8, y + 43, 76, &osu_reg_28, buf, 0xFFFFFF, LV_TEXT_ALIGN_LEFT);
    drawFontText(ctx, x + 86, y + 54, 26, &osu_bold_11, "pp", dim, LV_TEXT_ALIGN_RIGHT);

    osuDrawSlant(ctx, x + 122, y + 25, 88, 50, 6, cardBg);
    drawFontText(ctx, x + 130, y + 30, 72, &osu_bold_11, "BPM", dim, LV_TEXT_ALIGN_LEFT);
    snprintf(buf, sizeof(buf), "%d", osuBpm);
    drawFontText(ctx, x + 128, y + 43, 74, &osu_reg_28, buf, cCyan, LV_TEXT_ALIGN_LEFT);
  }

  // Row 3: 4 slanted outlined cards
  const char *jLbl[4] = {"GRT", "OK", "MEH", "MISS"};
  int jVal[4] = {osu300, osu100, osu50, osuMiss};
  uint32_t jCol[4] = {cCyan, cGreen, cYellow, cRed};
  const char *sLbl[4] = {"AR", "CS", "OD", "SR"};
  const char *sVal[4] = {osuAr, osuCs, osuOd, osuSr};

  for (int i = 0; i < 4; i++) {
    int cx = x + 2 + i * 51;
    osuDrawSlant(ctx, cx, y + 81, 54, 42, 5, subBg, jCol[i]);
    drawFontText(ctx, cx + 7, y + 86, 40, &osu_bold_11, inPlay ? jLbl[i] : sLbl[i], jCol[i], LV_TEXT_ALIGN_LEFT);
    if (inPlay) snprintf(buf, sizeof(buf), "%d", jVal[i]);
    else snprintf(buf, sizeof(buf), "%s", sVal[i]);
    drawFontText(ctx, cx + 6, y + 101, 42, &osu_reg_16, buf, inPlay ? jCol[i] : 0xFFFFFF, LV_TEXT_ALIGN_LEFT);
  }

  // Row 4: Bottom slanted strip
  if (inPlay) {
    char bpmS[12]; snprintf(bpmS, sizeof(bpmS), "%d", osuBpm);
    const char *bLbl[4] = {"BPM", "AR", "CS", "OD"};
    const char *bVal[4] = {bpmS, osuAr, osuCs, osuOd};
    for (int i = 0; i < 4; i++) {
      int cx = x + 2 + i * 51;
      osuDrawSlant(ctx, cx, y + 129, 54, 33, 5, cardBg);
      drawFontText(ctx, cx + 7, y + 134, 40, &osu_bold_11, bLbl[i], dim, LV_TEXT_ALIGN_LEFT);
      drawFontText(ctx, cx + 6, y + 147, 42, &osu_bold_11, bVal[i], 0xFFFFFF, LV_TEXT_ALIGN_LEFT);
    }
  } else {
    const char *pLbl[3] = {"100%", "98%", "95%"};
    int pVal[3] = {osuPp100, osuPp98, osuPp95};
    uint32_t pCol[3] = {cCyan, cGreen, cYellow};
    for (int i = 0; i < 3; i++) {
      int cx = x + 2 + i * 68;
      osuDrawSlant(ctx, cx, y + 129, 71, 33, 5, cardBg);
      drawFontText(ctx, cx + 8, y + 134, 54, &osu_bold_11, pLbl[i], pCol[i], LV_TEXT_ALIGN_LEFT);
      snprintf(buf, sizeof(buf), "%dpp", pVal[i]);
      drawFontText(ctx, cx + 7, y + 147, 56, &osu_bold_11, buf, 0xFFFFFF, LV_TEXT_ALIGN_LEFT);
    }
  }
}

void drawOsu(lv_event_t *e) {
  lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target(e), &a);
  int x = a.x1, y = a.y1;
  if (osuLayout == 0) {
    osuDrawStatsPane(ctx, x + 2, y + 4, 212, 164, false);
    osuDrawKeysPane(ctx, x + 219, y + 4, 97, 164, false);
  } else if (osuLayout == 1) {
    osuDrawStatsPane(ctx, x + 4, y + 4, 312, 164, true);
  } else {
    osuDrawKeysPane(ctx, x + 4, y + 4, 312, 164, true);
  }
}

void osuParse(const char *line) {
  if (!strncmp(line, "OSUAUTO:", 8)) {
    bool en = (line[8] == '1');
    if (en != osuAuto) {
      osuAuto = en;
      prefs.putBool("osuauto", osuAuto);
    }
    return;
  }
  if (!strncmp(line, "OSUK:", 5)) {
    int m = 0, k1 = 0, k2 = 0, m1 = 0, m2 = 0, kps = 0;
    if (sscanf(line + 5, "%d|%d|%d|%d|%d|%d", &m, &k1, &k2, &m1, &m2, &kps) == 6) {
      osuKeyMask = (uint8_t)(m & 0x0F);
      osuKeyLatch |= osuKeyMask;
      osuKeyCnt[0] = k1; osuKeyCnt[1] = k2; osuKeyCnt[2] = m1; osuKeyCnt[3] = m2;
      osuKps = kps;
      if (kps > osuPeakKps) osuPeakKps = kps;
      if (osuKeyMask) osuTrailActive = OSU_TRAIL_LEN + 2;
      osuLastRx = millis();
      if (osuPanel && lv_scr_act() == osuScr) lv_obj_invalidate(osuPanel);
    }
    return;
  }
  if (strncmp(line, "OSU:", 4)) return;
  const char *p = line + 4;
  char f[20];
  int prevState = osuState;
  if (!osuNextField(p, f, sizeof(f))) return; osuState = atoi(f);
  if (!osuNextField(p, f, sizeof(f))) return; osuBpm = atoi(f);
  if (!osuNextField(p, osuAr, sizeof(osuAr))) return;
  if (!osuNextField(p, osuCs, sizeof(osuCs))) return;
  if (!osuNextField(p, osuOd, sizeof(osuOd))) return;
  if (!osuNextField(p, osuSr, sizeof(osuSr))) return;
  if (!osuNextField(p, f, sizeof(f))) return; osuPpCur = atoi(f);
  if (!osuNextField(p, f, sizeof(f))) return; osuPpFc = atoi(f);
  if (!osuNextField(p, f, sizeof(f))) return; osuPp100 = atoi(f);
  if (!osuNextField(p, f, sizeof(f))) return; osuPp98 = atoi(f);
  if (!osuNextField(p, f, sizeof(f))) return; osuPp95 = atoi(f);
  if (!osuNextField(p, osuAcc, sizeof(osuAcc))) return;
  if (!osuNextField(p, f, sizeof(f))) return; osu100 = atoi(f);
  if (!osuNextField(p, f, sizeof(f))) return; osu50 = atoi(f);
  if (!osuNextField(p, f, sizeof(f))) return; osuMiss = atoi(f);
  if (!osuNextField(p, f, sizeof(f))) return; osuCombo = atoi(f);
  osuNextField(p, osuMods, sizeof(osuMods));
  if (osuNextField(p, f, sizeof(f)) && f[0]) osu300 = atoi(f);
  osuLastRx = millis();

  if (osuAuto && osuState == 2 && prevState != 2 && pcActive && lv_scr_act() != osuScr) {
    wake();
    nav(osuScr);
  }
  if (osuPanel && lv_scr_act() == osuScr) lv_obj_invalidate(osuPanel);
}

void osuTick(lv_timer_t *) {
  if (!osuPanel || asleep || osuSheet.open || lv_scr_act() != osuScr) return;
  if (osuLayout == 1) return;
  uint8_t sample = osuKeyMask | osuKeyLatch;
  osuKeyLatch = 0;
  if (sample) osuTrailActive = OSU_TRAIL_LEN + 2;
  if (osuTrailActive > 0) {
    osuTrailHead = (osuTrailHead + 1) % OSU_TRAIL_LEN;
    osuTrail[osuTrailHead] = sample;
    osuTrailActive--;
    lv_obj_invalidate(osuPanel);
  }
}

void buildOsu() {
  osuLayout = constrain(prefs.getInt("osulay", 0), 0, 2);
  osu4k = prefs.getBool("osu4k", false);
  osuAuto = prefs.getBool("osuauto", false);

  osuPanel = lv_obj_create(osuScr);
  lv_obj_remove_style_all(osuPanel);
  lv_obj_set_size(osuPanel, 320, 172);
  lv_obj_set_pos(osuPanel, 0, 0);
  lv_obj_clear_flag(osuPanel, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(osuPanel, LV_OBJ_FLAG_GESTURE_BUBBLE);
  lv_obj_add_event_cb(osuPanel, drawOsu, LV_EVENT_DRAW_MAIN, NULL);

  sheetInit(osuSheet, osuScr, "osu! Options", osuSheetSync);
  osuOptLayVal = sheetAddTile(osuSheet, 10, 40, 146, 54, "Layout", "Split", onOsuLay);
  osuOptKeysVal = sheetAddTile(osuSheet, 164, 40, 146, 54, "Keys", "2K", onOsuKeys, &osuOptKeysBtn);
  osuOptAutoVal = sheetAddTile(osuSheet, 10, 100, 146, 54, "Auto-open", "Off", onOsuAuto, &osuOptAutoBtn);
  osuOptPeakVal = sheetAddTile(osuSheet, 164, 100, 146, 54, "Reset Peak", "0 KPS", onOsuResetPeak);

  lv_timer_create(osuTick, 25, NULL);
  osuRefresh();
}
