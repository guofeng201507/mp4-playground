/* Minimal touch test app: registers FW_MENU_ITEM rows into the touch modal menu. */
#include "sdk.h"

static void popup_close_cb(lv_event_t *e)
{
	lv_obj_t *popup = lv_event_get_user_data(e);
	if (popup)
		lv_obj_del(popup);
}

static lv_obj_t *make_popup(const char *title)
{
	lv_coord_t w = lv_disp_get_hor_res(NULL);
	lv_obj_t *box = lv_obj_create(lv_layer_top());
	lv_obj_set_pos(box, 16, 84);
	lv_obj_set_size(box, w - 32, 160);
	lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
	lv_obj_add_flag(box, LV_OBJ_FLAG_CLICKABLE);
	lv_obj_set_style_radius(box, 10, 0);
	lv_obj_set_style_border_width(box, 2, 0);
	lv_obj_set_style_border_color(box, lv_rgb(0x40, 0xA0, 0xFF), 0);
	lv_obj_set_style_pad_top(box, 0, 0);
	lv_obj_set_style_pad_bottom(box, 0, 0);
	lv_obj_set_style_pad_left(box, 0, 0);
	lv_obj_set_style_pad_right(box, 0, 0);
	lv_obj_set_style_bg_color(box, lv_rgb(0x20, 0x28, 0x36), 0);
	lv_obj_set_style_bg_opa(box, 255, 0);

	lv_obj_t *t = fw_label(box, title, lv_rgb(0x60, 0xD0, 0xFF));
	lv_obj_set_pos(t, 14, 14);
	lv_obj_set_width(t, w - 60);

	lv_obj_t *btn = lv_obj_create(box);
	lv_obj_set_pos(btn, 14, 110);
	lv_obj_set_size(btn, w - 60, 38);
	lv_obj_clear_flag(btn, LV_OBJ_FLAG_SCROLLABLE);
	lv_obj_add_flag(btn, LV_OBJ_FLAG_CLICKABLE);
	lv_obj_set_style_radius(btn, 6, 0);
	lv_obj_set_style_border_width(btn, 0, 0);
	lv_obj_set_style_bg_color(btn, lv_rgb(0xA0, 0x30, 0x30), 0);
	lv_obj_set_style_bg_opa(btn, 255, 0);
	lv_obj_add_event_cb(btn, popup_close_cb, LV_EVENT_CLICKED, box);
	lv_obj_t *bl = fw_label(btn, "Close", lv_rgb(0xFF, 0xFF, 0xFF));
	lv_obj_set_pos(bl, 12, 10);
	return box;
}

static void hello_open(lv_obj_t *return_focus)
{
	(void)return_focus;
	lv_obj_t *box = make_popup("Hello from custom C!");
	char buf[48];
	char *p = fw_put_str(buf, "uptime ms: ");
	p = fw_put_dec(p, lv_tick_get());
	fw_put_str(p, "");
	lv_obj_t *l = fw_label(box, buf, lv_rgb(0xE0, 0xE0, 0xE0));
	lv_obj_set_pos(l, 14, 52);
	lv_obj_set_width(l, 180);
}

static void info_open(lv_obj_t *return_focus)
{
	(void)return_focus;
	lv_obj_t *box = make_popup("240x320 touch build");
	char buf[48];
	char *p = fw_put_str(buf, "core=");
	p = fw_put_dec(p, FW_CORE_ID);
	p = fw_put_str(p, " heap=");
	p = fw_put_dec(p, FW_HEAP_FREE);
	fw_put_str(p, "");
	lv_obj_t *l = fw_label(box, buf, lv_rgb(0xE0, 0xE0, 0xE0));
	lv_obj_set_pos(l, 14, 52);
	lv_obj_set_width(l, 180);
}

FW_MENU_ITEM(FW_SYMBOL_PLAY, "Hello custom C", hello_open);
FW_MENU_ITEM(FW_SYMBOL_BARS, "Build / heap info", info_open);
