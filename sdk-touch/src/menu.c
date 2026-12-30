/* Touch launcher menu for local 240x320 CST726 build (replaces dbrant's keypad APP-page menu).
 *
 * Patched at view_page_create page-1 BL (0xD7D566 -> page_home_create 0xD89AE0). On success it
 * places a small "MENU" button on lv_scr_act(). The firmware's pre-switch cleanup (0xD7D3BC, which
 * cleans lv_scr_act()/lv_layer_top()) runs BEFORE the TBB dispatch, so this button is destroyed
 * naturally whenever the firmware switches pages and recreated on the next home entry.
 *
 * Pure CPU1 LVGL: no lv_group_*, no OS/FatFs/dev calls, no lv_obj_align (vendor enum differs).
 */
#include "sdk.h"

extern const fw_menu_item_t __fw_menu_start[];
extern const fw_menu_item_t __fw_menu_end[];

static void close_modal_cb(lv_event_t *e)
{
	lv_obj_t *root = lv_event_get_user_data(e);
	if (root)
		lv_obj_del(root);
}

static void menu_row_cb(lv_event_t *e)
{
	const fw_menu_item_t *item = lv_event_get_user_data(e);
	if (item && item->open)
		item->open(lv_disp_get_scr_act(NULL));
}

static void style_box(lv_obj_t *o, lv_coord_t x, lv_coord_t y, lv_coord_t w, lv_coord_t h,
                      lv_color_t bg, bool clickable)
{
	lv_obj_set_pos(o, x, y);
	lv_obj_set_size(o, w, h);
	lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
	if (clickable)
		lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
	else
		lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE);
	lv_obj_set_style_radius(o, 6, 0);
	lv_obj_set_style_border_width(o, 0, 0);
	lv_obj_set_style_pad_top(o, 0, 0);
	lv_obj_set_style_pad_bottom(o, 0, 0);
	lv_obj_set_style_pad_left(o, 0, 0);
	lv_obj_set_style_pad_right(o, 0, 0);
	lv_obj_set_style_bg_color(o, bg, 0);
	lv_obj_set_style_bg_opa(o, 255, 0);
}

static void open_menu_cb(lv_event_t *e)
{
	(void)e;
	lv_coord_t w = lv_disp_get_hor_res(NULL);
	lv_coord_t h = lv_disp_get_ver_res(NULL);
	lv_obj_t *root = lv_obj_create(lv_layer_top());
	style_box(root, 0, 0, w, h, lv_rgb(0x14, 0x1A, 0x26), true);

	lv_obj_t *title = fw_label(root, "Custom Menu", lv_rgb(0xFF, 0xFF, 0xFF));
	lv_obj_set_pos(title, 14, 12);

	lv_coord_t y = 44;
	const fw_menu_item_t *end = __fw_menu_end;
	for (const fw_menu_item_t *it = __fw_menu_start; it < end && y + 44 <= h - 62; it++) {
		lv_obj_t *row = lv_obj_create(root);
		style_box(row, 12, y, w - 24, 44, lv_rgb(0x26, 0x32, 0x44), true);
		lv_obj_add_event_cb(row, menu_row_cb, LV_EVENT_CLICKED, (void *)it);
		lv_obj_t *lbl = fw_label(row, it->text ? it->text : "?", lv_rgb(0xFF, 0xFF, 0xFF));
		lv_obj_set_pos(lbl, 10, 13);
		lv_obj_set_width(lbl, w - 48);
		lv_label_set_long_mode(lbl, LV_LABEL_LONG_CLIP);
		y += 50;
	}

	lv_obj_t *close_btn = lv_obj_create(root);
	style_box(close_btn, 12, h - 54, w - 24, 42, lv_rgb(0xA0, 0x30, 0x30), true);
	lv_obj_add_event_cb(close_btn, close_modal_cb, LV_EVENT_CLICKED, root);
	lv_obj_t *cl = fw_label(close_btn, "Close", lv_rgb(0xFF, 0xFF, 0xFF));
	lv_obj_set_pos(cl, 12, 12);
}

__attribute__((used, section(".text.entry")))
int hook_home_create(void)
{
	int ret = page_home_create();
	if (ret == 0) {
		lv_obj_t *scr = lv_disp_get_scr_act(NULL);
		lv_coord_t w = lv_disp_get_hor_res(NULL);
		lv_coord_t h = lv_disp_get_ver_res(NULL);
		if (scr) {
			lv_obj_t *btn = lv_obj_create(scr);
			style_box(btn, w - 84, h - 44, 78, 36, lv_rgb(0x1F, 0x6F, 0xEB), true);
			lv_obj_add_event_cb(btn, open_menu_cb, LV_EVENT_CLICKED, NULL);
			lv_obj_t *lbl = fw_label(btn, "MENU", lv_rgb(0xFF, 0xFF, 0xFF));
			lv_obj_set_pos(lbl, 16, 9);
		}
	}
	return ret;
}
