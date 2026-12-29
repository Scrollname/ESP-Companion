#pragma once

bool dcInVc = false, dcMuted = false, dcDeaf = false, dcReady = false;
String dcChan = "";
lv_obj_t *dcChanLbl, *dcTimeLbl = NULL, *dcMuteBtn, *dcDeafBtn, *dcLeaveBtn;
lv_obj_t *dcMuteLbl = NULL, *dcDeafLbl = NULL, *dcLeaveLbl = NULL;
AppSheet dcSheet;

void dcUpdateUi() {
  if (!dcChanLbl) return;  // serial line arrived before the UI was built
  if (!dcReady) {
    lv_label_set_text(dcChanLbl, "Waiting for PC...");
  } else if (!dcInVc) {
    lv_label_set_text(dcChanLbl, "Not in voice");
  } else {
    lv_label_set_text(dcChanLbl, dcChan.length() ? dcChan.c_str() : "Voice Call");
  }
  lv_obj_set_style_bg_color(dcMuteBtn, lv_color_hex(dcMuted ? (monoUi ? 0xFFFFFF : 0xD9383A) : 0x1C1C1E), 0);
  lv_obj_set_style_bg_color(dcDeafBtn, lv_color_hex(dcDeaf ? (monoUi ? 0xFFFFFF : 0xD9383A) : 0x1C1C1E), 0);
  lv_obj_set_style_bg_color(dcLeaveBtn, lv_color_hex(dcInVc ? (monoUi ? 0x48484A : 0x8E2426) : 0x1C1C1E), 0);
  if (dcMuteLbl) lv_obj_set_style_text_color(dcMuteLbl, lv_color_hex(dcMuted && monoUi ? 0x111111 : 0xFFFFFF), 0);
  if (dcDeafLbl) lv_obj_set_style_text_color(dcDeafLbl, lv_color_hex(dcDeaf && monoUi ? 0x111111 : 0xFFFFFF), 0);
  if (dcLeaveLbl) lv_obj_set_style_text_color(dcLeaveLbl, lv_color_white(), 0);
}

void dcParse(const char *line) {
  if (strncmp(line, "DC ", 3)) return;
  int inVc = 0, mut = 0, deaf = 0, n = 0;
  if (sscanf(line + 3, "%d %d %d%n", &inVc, &mut, &deaf, &n) < 3) return;
  const char *ch = line + 3 + n;
  while (*ch == ' ') ch++;
  dcReady = true;
  dcInVc = inVc != 0;
  dcMuted = mut != 0;
  dcDeaf = deaf != 0;
  dcChan = ch;
  dcUpdateUi();
}

void onDcBtn(lv_event_t *e) {
  Serial.println((const char *)lv_event_get_user_data(e));
}

void buildDiscord() {
  lv_obj_set_pos(uiText(dcScr, "Discord", 0xFFFFFF, false), 14, 8);
  dcTimeLbl = uiText(dcScr, "--:--", 0xFFFFFF, false);
  lv_obj_set_style_text_font(dcTimeLbl, &lv_font_montserrat_24, 0);
  lv_obj_align(dcTimeLbl, LV_ALIGN_TOP_RIGHT, -14, 6);

  dcChanLbl = lv_label_create(dcScr);
  lv_obj_set_style_text_font(dcChanLbl, &fontTitle, 0);
  lv_obj_set_style_text_color(dcChanLbl, lv_color_white(), 0);
  lv_label_set_long_mode(dcChanLbl, LV_LABEL_LONG_SCROLL_CIRCULAR);
  lv_obj_set_width(dcChanLbl, 292);
  lv_obj_set_style_text_align(dcChanLbl, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(dcChanLbl, LV_ALIGN_TOP_MID, 0, 36);

  dcMuteBtn = makeBox(dcScr, 98, 88);
  lv_obj_set_pos(dcMuteBtn, 6, 76);
  dcMuteLbl = boxLabel(dcMuteBtn, "Mute");
  lv_obj_set_style_text_font(dcMuteLbl, &fontTitle, 0);
  lv_obj_add_event_cb(dcMuteBtn, onDcBtn, LV_EVENT_CLICKED, (void *)"DC_MUTE");

  dcDeafBtn = makeBox(dcScr, 98, 88);
  lv_obj_set_pos(dcDeafBtn, 111, 76);
  dcDeafLbl = boxLabel(dcDeafBtn, "Deafen");
  lv_obj_set_style_text_font(dcDeafLbl, &fontTitle, 0);
  lv_obj_add_event_cb(dcDeafBtn, onDcBtn, LV_EVENT_CLICKED, (void *)"DC_DEAF");

  dcLeaveBtn = makeBox(dcScr, 98, 88);
  lv_obj_set_pos(dcLeaveBtn, 216, 76);
  dcLeaveLbl = boxLabel(dcLeaveBtn, "Leave");
  lv_obj_set_style_text_font(dcLeaveLbl, &fontTitle, 0);
  lv_obj_add_event_cb(dcLeaveBtn, onDcBtn, LV_EVENT_CLICKED, (void *)"DC_LEAVE");

  sheetInit(dcSheet, dcScr, "Discord Options");
  // TODO: add Discord options/actions here
  sheetAddTile(dcSheet, 10, 40, 146, 54, "Slot 1", "--", NULL);
  sheetAddTile(dcSheet, 164, 40, 146, 54, "Slot 2", "--", NULL);
  sheetAddTile(dcSheet, 10, 100, 146, 54, "Slot 3", "--", NULL);
  sheetAddTile(dcSheet, 164, 100, 146, 54, "Slot 4", "--", NULL);

  dcUpdateUi();
}

bool dcBack() {
  if (dcSheet.open) { sheetSet(dcSheet, false); return true; }
  return false;
}
