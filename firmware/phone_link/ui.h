#pragma once
// Shared UI helpers used by every app header

lv_obj_t *hdrButton(lv_obj_t *scr, const char *text, int x, int w, lv_event_cb_t cb, int data) {
  lv_obj_t *b = makeBox(scr, w, 30);
  lv_obj_set_style_radius(b, 10, 0);
  lv_obj_set_pos(b, x, 2);
  lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, (void *)(intptr_t)data);
  return boxLabel(b, text);
}

lv_obj_t *uiText(lv_obj_t *parent, const String &text, uint32_t color, bool mono) {
  lv_obj_t *l = lv_label_create(parent);
  if (mono) lv_obj_set_style_text_font(l, &mono_12, 0);
  lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
  lv_label_set_text(l, text.c_str());
  return l;
}

// Reusable swipe-down-from-top options sheet for apps
struct AppSheet {
  lv_obj_t *panel = nullptr;
  bool open = false;
  void (*onOpen)() = nullptr;
};

void sheetGone(lv_anim_t *a) {
  lv_obj_t *p = (lv_obj_t *)a->var;
  if (lv_obj_get_y(p) < -10) lv_obj_add_flag(p, LV_OBJ_FLAG_HIDDEN);
}

void sheetInit(AppSheet &sh, lv_obj_t *scr, const char *title, void (*onOpen)() = nullptr) {
  sh.onOpen = onOpen;
  sh.panel = lv_obj_create(scr);
  lv_obj_remove_style_all(sh.panel);
  lv_obj_set_size(sh.panel, 320, 172);
  lv_obj_set_pos(sh.panel, 0, -172);
  lv_obj_set_style_bg_color(sh.panel, lv_color_hex(0x0E0E12), 0);
  lv_obj_set_style_bg_opa(sh.panel, LV_OPA_COVER, 0);
  lv_obj_clear_flag(sh.panel, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(sh.panel, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(sh.panel, LV_OBJ_FLAG_GESTURE_BUBBLE);
  lv_obj_add_flag(sh.panel, LV_OBJ_FLAG_HIDDEN);

  lv_obj_t *t = lv_label_create(sh.panel);
  lv_obj_set_style_text_font(t, &fontTitle, 0);
  lv_obj_set_style_text_color(t, lv_color_white(), 0);
  lv_label_set_text(t, title);
  lv_obj_set_pos(t, 14, 8);

  lv_obj_t *bar = makeBox(sh.panel, 90, 5);
  lv_obj_set_style_bg_color(bar, lv_color_hex(0x8E8E93), 0);
  lv_obj_clear_flag(bar, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_align(bar, LV_ALIGN_BOTTOM_MID, 0, -6);
}

void sheetSet(AppSheet &sh, bool open) {
  if (!sh.panel || open == sh.open) return;
  sh.open = open;
  lv_anim_del(sh.panel, NULL);
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, sh.panel);
  lv_anim_set_exec_cb(&a, (lv_anim_exec_xcb_t)lv_obj_set_y);
  if (open) {
    if (sh.onOpen) sh.onOpen();
    lv_obj_clear_flag(sh.panel, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(sh.panel);
    lv_anim_set_values(&a, -172, 0);
    lv_anim_set_time(&a, 220);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
  } else {
    lv_anim_set_values(&a, lv_obj_get_y(sh.panel), -172);
    lv_anim_set_time(&a, 180);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in);
    lv_anim_set_ready_cb(&a, sheetGone);
  }
  lv_anim_start(&a);
}

// Helper to add a monochrome tile inside an AppSheet (returns value label)
lv_obj_t *sheetAddTile(AppSheet &sh, int x, int y, int w, int h, const char *name,
                       const char *val, lv_event_cb_t cb, lv_obj_t **outBtn = nullptr) {
  lv_obj_t *b = makeBox(sh.panel, w, h);
  lv_obj_set_style_radius(b, 14, 0);
  lv_obj_set_pos(b, x, y);
  if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);
  if (outBtn) *outBtn = b;
  lv_obj_t *n = lv_label_create(b);
  lv_obj_set_style_text_font(n, &fontBody, 0);
  lv_obj_set_style_text_color(n, lv_color_hex(0x8E8E93), 0);
  lv_label_set_text(n, name);
  lv_obj_align(n, LV_ALIGN_CENTER, 0, -12);
  lv_obj_t *v = lv_label_create(b);
  lv_obj_set_style_text_font(v, &fontTitle, 0);
  lv_obj_set_style_text_color(v, lv_color_white(), 0);
  lv_label_set_text(v, val);
  lv_obj_align(v, LV_ALIGN_CENTER, 0, 12);
  return v;
}

bool sheetHandleGesture(AppSheet &sh, lv_dir_t dir) {
  if (sh.open) {
    if (dir == LV_DIR_TOP || isBackSwipe(dir)) {
      lv_indev_wait_release(lv_indev_get_act());
      sheetSet(sh, false);
    }
    return true;
  }
  if (dir == LV_DIR_BOTTOM && pressStartY < 35) {
    lv_indev_wait_release(lv_indev_get_act());
    sheetSet(sh, true);
    return true;
  }
  return false;
}
