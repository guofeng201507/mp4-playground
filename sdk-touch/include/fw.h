/*
 * Firmware API for code injected into local yp3_2.0.43 build on the 240x320 touch SL6801 player
 * (backup sha256 6d7dbf4f...070895). Derived from dbrant/SL6801_player sdk/include/fw.h, with all
 * flash/RAM addresses re-relocated to this build. Addresses marked CPU0-only must never be called
 * from UI code on CPU1. lv_obj_align / LV_ALIGN_* are deliberately omitted: this vendor LVGL fork
 * uses non-stock LV_ALIGN_* enum values, so always position widgets with lv_obj_set_pos.
 *
 * Injected code executes XIP from flash at 0xC00000 + flash_offset and must not have writable
 * globals (.data/.bss rejected by app.ld).
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define FW_FN(addr, ret, args) ((ret(*) args)((uintptr_t)(addr) | 1u))

/* ---------------------------------------------------------------- LVGL types */

typedef struct _lv_obj_t lv_obj_t;
typedef struct _lv_font_t lv_font_t;
typedef int16_t lv_coord_t;
typedef uint32_t lv_style_selector_t;

typedef union {
	uint16_t full;
} lv_color_t;

typedef struct {
	uint32_t header; /* cf:5, always_zero:3, reserved:2, w:11, h:11 */
	uint32_t data_size;
	const uint8_t *data;
} lv_img_dsc_t;

#define LV_IMG_CF_TRUE_COLOR 4
#define LV_IMG_CF_TRUE_COLOR_CHROMA_KEYED 6
#define LV_IMG_CF_INDEXED_4BIT 9
#define LV_IMG_CF_INDEXED_2BIT 8
#define LV_IMG_CF_INDEXED_8BIT 10
#define LV_IMG_HEADER(cf, w, h) ((uint32_t)(cf) | ((uint32_t)(w) << 10) | ((uint32_t)(h) << 21))

typedef struct {
	uint8_t _ll[12];
	lv_obj_t **obj_focus;
	void *focus_cb;
	void *edge_cb;
	uint8_t flags;
} lv_group_t;

/* Verified on this build: lv_event_get_code = ldrb [r0,#8], param = ldr [r0,#0x10], user_data = +0xC. */
typedef struct {
	lv_obj_t *target;
	lv_obj_t *current_target;
	uint8_t code;
	void *user_data;
	void *param;
} lv_event_t;

typedef void (*lv_event_cb_t)(lv_event_t *e);

#define LV_EVENT_ALL 0
#define LV_EVENT_PRESSED 1
#define LV_EVENT_CLICKED 7
#define LV_EVENT_RELEASED 8
#define LV_EVENT_KEY 13
#define LV_EVENT_DELETE 33

#define LV_LABEL_LONG_WRAP 0
#define LV_LABEL_LONG_SCROLL_CIRCULAR 3
#define LV_LABEL_LONG_CLIP 4
#define LV_TEXT_ALIGN_LEFT 0
#define LV_TEXT_ALIGN_CENTER 2
#define LV_TEXT_ALIGN_RIGHT 3

#define LV_OBJ_FLAG_HIDDEN (1u << 0)
#define LV_OBJ_FLAG_CLICKABLE (1u << 1)
#define LV_OBJ_FLAG_SCROLLABLE (1u << 4)
#define LV_OBJ_FLAG_USER_1 (1u << 27)
#define LV_OBJ_FLAG_USER_2 (1u << 28)
#define lv_obj_flags(obj) (*(volatile const uint32_t *)((const uint8_t *)(obj) + 0x1C))

static inline lv_color_t lv_rgb(uint8_t r, uint8_t g, uint8_t b)
{
	uint16_t v = (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
	lv_color_t c = {(uint16_t)((v >> 8) | (v << 8))}; /* LV_COLOR_16_SWAP */
	return c;
}

/* ---------------------------------------------------------------- LVGL functions (verified local) */

#define lv_mem_alloc FW_FN(0x00DAF4D0, void *, (size_t size))
#define lv_mem_free FW_FN(0x00DAF464, void, (void *p))
typedef struct {
	uint32_t total_size, free_cnt, free_size, free_biggest_size, used_cnt, max_used;
	uint8_t used_pct, frag_pct;
} lv_mem_monitor_t;
#define lv_mem_monitor FW_FN(0x00DAF480, void, (lv_mem_monitor_t * mon))

#define lv_disp_get_default FW_FN(0x00DADBE0, void *, (void))
#define lv_disp_get_layer_top FW_FN(0x00D9E110, lv_obj_t *, (void *disp))
#define lv_disp_get_scr_act FW_FN(0x00D9E0A8, lv_obj_t *, (void *disp))
#define lv_disp_get_hor_res FW_FN(0x00DADBEC, lv_coord_t, (void *disp))
#define lv_disp_get_ver_res FW_FN(0x00DADC14, lv_coord_t, (void *disp))
#define lv_layer_top() lv_disp_get_layer_top(NULL)
#define lv_scr_act() lv_disp_get_scr_act(NULL)

#define lv_obj_create FW_FN(0x00DA0474, lv_obj_t *, (lv_obj_t * parent))
#define lv_obj_del FW_FN(0x00DA4610, void, (lv_obj_t * obj))
#define lv_obj_clean FW_FN(0x00DA4688, void, (lv_obj_t * obj))
#define lv_obj_set_size FW_FN(0x00DA14A2, void, (lv_obj_t * obj, lv_coord_t w, lv_coord_t h))
#define lv_obj_set_width FW_FN(0x00DA1442, void, (lv_obj_t * obj, lv_coord_t w))
#define lv_obj_set_height FW_FN(0x00DA1472, void, (lv_obj_t * obj, lv_coord_t h))
#define lv_obj_set_pos FW_FN(0x00DA155C, void, (lv_obj_t * obj, lv_coord_t x, lv_coord_t y))
#define lv_obj_add_flag FW_FN(0x00DA048C, void, (lv_obj_t * obj, uint32_t f))
#define lv_obj_clear_flag FW_FN(0x00DA04D2, void, (lv_obj_t * obj, uint32_t f))
#define lv_obj_invalidate FW_FN(0x00DA1994, void, (lv_obj_t * obj))
#define lv_obj_get_width FW_FN(0x00DA16E6, lv_coord_t, (lv_obj_t * obj))
#define lv_obj_get_parent(obj) (*(lv_obj_t **)((uint8_t *)(obj) + 4))

#define lv_tick_get FW_FN(0x00DADDB4, uint32_t, (void))
static inline uint32_t lv_tick_elaps(uint32_t prev) { return lv_tick_get() - prev; }

#define lv_obj_add_event_cb \
	FW_FN(0x00D9E2EC, void *, (lv_obj_t * obj, lv_event_cb_t cb, uint8_t filter, void *user_data))
#define lv_obj_remove_event_cb FW_FN(0x00D9E36C, bool, (lv_obj_t * obj, lv_event_cb_t cb))

#define lv_obj_set_style_align FW_FN(0x00DA4298, void, (lv_obj_t * obj, uint32_t v, lv_style_selector_t s))
#define lv_obj_set_style_pad_top FW_FN(0x00DA42A4, void, (lv_obj_t * obj, lv_coord_t v, lv_style_selector_t s))
#define lv_obj_set_style_pad_bottom FW_FN(0x00DA42B0, void, (lv_obj_t * obj, lv_coord_t v, lv_style_selector_t s))
#define lv_obj_set_style_pad_left FW_FN(0x00DA42BC, void, (lv_obj_t * obj, lv_coord_t v, lv_style_selector_t s))
#define lv_obj_set_style_pad_right FW_FN(0x00DA42C8, void, (lv_obj_t * obj, lv_coord_t v, lv_style_selector_t s))
#define lv_obj_set_style_radius FW_FN(0x00DA42EC, void, (lv_obj_t * obj, lv_coord_t v, lv_style_selector_t s))
#define lv_obj_set_style_bg_color FW_FN(0x00DA431A, void, (lv_obj_t * obj, lv_color_t v, lv_style_selector_t s))
#define lv_obj_set_style_bg_opa FW_FN(0x00DA433C, void, (lv_obj_t * obj, uint8_t v, lv_style_selector_t s))
#define lv_obj_set_style_bg_img_src FW_FN(0x00DA4386, void, (lv_obj_t * obj, const void *src, lv_style_selector_t s))
#define lv_obj_set_style_border_color FW_FN(0x00DA4390, void, (lv_obj_t * obj, lv_color_t v, lv_style_selector_t s))
#define lv_obj_set_style_border_width FW_FN(0x00DA43B2, void, (lv_obj_t * obj, lv_coord_t v, lv_style_selector_t s))
#define lv_obj_set_style_border_side FW_FN(0x00DA43BE, void, (lv_obj_t * obj, uint8_t v, lv_style_selector_t s))
#define lv_obj_set_style_text_color FW_FN(0x00DA43C8, void, (lv_obj_t * obj, lv_color_t v, lv_style_selector_t s))
#define lv_obj_set_style_text_font \
	FW_FN(0x00DA43EC, void, (lv_obj_t * obj, const lv_font_t *v, lv_style_selector_t s))
#define lv_obj_set_style_text_align FW_FN(0x00DA43F8, void, (lv_obj_t * obj, uint8_t v, lv_style_selector_t s))

#define lv_label_create FW_FN(0x00DB5610, lv_obj_t *, (lv_obj_t * parent))
#define lv_label_set_text FW_FN(0x00DB60BC, void, (lv_obj_t * obj, const char *text))
#define lv_label_set_long_mode FW_FN(0x00DB622C, void, (lv_obj_t * obj, uint8_t mode))
#define lv_img_create FW_FN(0x00DB4B78, lv_obj_t *, (lv_obj_t * parent))
#define lv_img_set_src FW_FN(0x00DB4B90, void, (lv_obj_t * obj, const void *src))

#define lv_event_get_code FW_FN(0x00D9E2BC, uint8_t, (lv_event_t * e))
#define lv_event_get_param FW_FN(0x00D9E2C0, void *, (lv_event_t * e))
static inline void *lv_event_get_user_data(lv_event_t *e) { return e->user_data; }

#define lv_group_set_default FW_FN(0x00D9E6E8, void, (lv_group_t * g))
#define lv_group_get_default FW_FN(0x00D9E6F4, lv_group_t *, (void))
#define lv_group_add_obj FW_FN(0x00D9E7A4, void, (lv_group_t * g, lv_obj_t * obj))
#define lv_group_focus_obj FW_FN(0x00D9E938, void, (lv_obj_t * obj))
#define lv_group_get_focused FW_FN(0x00D9E8D0, lv_obj_t *, (lv_group_t * g))
static inline void lv_group_focus_freeze(lv_group_t *g, bool en)
{
	g->flags = (uint8_t)((g->flags & ~1u) | (en ? 1u : 0u));
}

#define lv_obj_set_local_style_prop \
	FW_FN(0x00DA3D4C, void, (lv_obj_t * obj, uint32_t prop, uint32_t value, lv_style_selector_t s))
#define lv_obj_get_style_prop FW_FN(0x00DA3B74, uint32_t, (lv_obj_t * obj, uint32_t part, uint32_t prop))
#define LV_STYLE_BG_OPA 0x21
#define LV_STYLE_BG_IMG_SRC 0x26
#define LV_BORDER_SIDE_BOTTOM 1
#define LV_BORDER_SIDE_TOP 2

/* ---------------------------------------------------------------- ROM (<0x60000, unchanged across builds) */

#define fw_log FW_FN(0x000002B0, int, (const char *fmt, ...))
#define rom_memcpy FW_FN(0x00000B2A, void *, (void *dst, const void *src, size_t n))
#define rom_memset FW_FN(0x00000BAA, void *, (void *dst, int c, size_t n))
#define rom_memmove FW_FN(0x00000C1E, void *, (void *dst, const void *src, size_t n))
#define rom_memcmp FW_FN(0x00000C54, int, (const void *a, const void *b, size_t n))
#define rom_strlen FW_FN(0x00000AA2, size_t, (const char *s))
#define rom_strcmp FW_FN(0x00000AB2, int, (const char *a, const char *b))
#define rom_strcpy FW_FN(0x00000A32, char *, (char *dst, const char *src))
#define rom_atoi FW_FN(0x00000D1E, int, (const char *s))
#define rom_qsort \
	FW_FN(0x00000C90, void, (void *base, size_t n, size_t size, int (*cmp)(const void *, const void *)))
#define rom_pcm_mono_to_stereo FW_FN(0x000013EA, void, (int16_t *dst, const int16_t *src, uint32_t n))
#define rom_sinf FW_FN(0x00048488, float, (float x))
#define rom_cosf FW_FN(0x0004840C, float, (float x))
#define rom_log2f FW_FN(0x00048228, float, (float x))
#define rom_exp2f FW_FN(0x00048268, float, (float x))
#define rom_tick_count FW_FN(0x0000A2B4, uint32_t, (void))
enum { FW_TASK_READY = 1, FW_TASK_BLOCKED, FW_TASK_SUSPENDED, FW_TASK_DELETED };
typedef struct {
	void *handle;
	const char *name;
	uint32_t number;
	uint8_t state;
	uint32_t priority, base_priority;
	uint32_t run_time;
	uint16_t stack_free;
} fw_task_status_t;
#define rom_task_states FW_FN(0x0000A564, uint32_t, (fw_task_status_t * out, uint32_t max, uint32_t *total))
#define rom_task_count FW_FN(0x0000A2CC, uint32_t, (void))
#define FW_HEAP_SIZE (*(volatile const uint32_t *)0x00800C74u)
#define FW_HEAP_FREE (*(volatile const uint32_t *)0x00800C64u)
#define FW_HEAP_MIN_FREE (*(volatile const uint32_t *)0x00800C68u)
#define rom_timer_read64 FW_FN(0x0000B6D8, uint64_t, (void))
#define FW_TIMER_HZ (*(volatile const uint32_t *)0x00801374u)
#define rom_delay_us FW_FN(0x0000B73E, void, (uint32_t us))
#define rom_delay_ms FW_FN(0x0000B764, void, (uint32_t ms))
#define rom_enter_critical FW_FN(0x0000B514, void, (void))
#define rom_exit_critical FW_FN(0x0000B534, void, (void))
#define rom_suspend_all FW_FN(0x0000A2A4, void, (void))
#define rom_resume_all FW_FN(0x0000A428, int, (void))
#define rom_clk_enable FW_FN(0x00002564, void, (uint32_t id))
#define rom_clk_disable FW_FN(0x00002570, void, (uint32_t id))
#define rom_clk_is_enabled FW_FN(0x00002518, bool, (uint32_t id))
#define rom_gpio_get FW_FN(0x000007EC, bool, (uint32_t pin))
#define rom_flash_read FW_FN(0x000083B4, int, (uint32_t flash_off, void *dst, uint32_t len))

/* ---------------------------------------------------------------- vendor UI (local verified) */

#define FW_FLASH_BASE 0x00C00000u
#define FW_FLASH_SIZE 0x00200000u
#define FW_FLASH_SECTOR 4096

#define get_lang_str FW_FN(0x00D7B104, const char *, (int id))
#define FW_FONT_UI ((const lv_font_t *)0x00819D70u)      /* lh=18 bpp=2 CJK+ASCII */
#define FW_FONT_ICONS ((const lv_font_t *)0x00819DC0u)    /* lh=16 bpp=8 FontAwesome */
#define FW_FONT_DIGITS ((const lv_font_t *)0x00CB2978u)   /* lh=32 digits + colon */

#define FW_SYSTICK_VAL (*(volatile uint32_t *)0xE000E018)

/* On this build FW_VIEW_CTX+0x30 is the current page object; the lv_group_t* is at +0x34. */
#define FW_VIEW_CTX (*(uint8_t **)0x0081D008u)
#define fw_view_group() (*(lv_group_t **)(FW_VIEW_CTX + 0x34))

#define fw_list_item_create FW_FN(0x00D7B66C, lv_obj_t *, (lv_obj_t * list))
#define fw_list_item_layout FW_FN(0x00DA89BC, void, (lv_obj_t * obj, int main, int cross, int track))
#define fw_key_ready FW_FN(0x00D69344, uint8_t, (void))
#define FW_KEY_STATE (*(volatile const uint8_t *)0x0081BDD0u)
#define view_page_create FW_FN(0x00D7D4E8, int, (int page_id))
#define page_home_create FW_FN(0x00D89AE0, int, (void))

/* ---------------------------------------------------------------- CPU0-only APIs (NEVER call from CPU1 UI) */

#define FW_DEV_LIST ((void *)0x0081D5E4)
#define fw_dev_open FW_FN(0x00DBAA14, void *, (const char *name, int flags, const void *params))
#define fw_dev_close FW_FN(0x00DBAA84, int, (void **node))
#define fw_dev_write FW_FN(0x00DBAACE, int, (void *node, const void *buf, uint32_t count, const void *arg))
#define fw_dev_read FW_FN(0x00DBAAAC, int, (void *node, void *buf, uint32_t count, const void *arg))
#define fw_sd_ioctl FW_FN(0x00816810, int, (int cmd, uint32_t *out))
#define FW_FATFS_FS (*(void *volatile const *)0x0081DE54u)

enum {
	FR_OK = 0, FR_DISK_ERR = 1, FR_NO_FILE = 4, FR_NO_PATH = 5, FR_INVALID_OBJECT = 9,
	FR_NOT_ENABLED = 12, FR_NO_FILESYSTEM = 13, FR_NOT_ENOUGH_CORE = 17,
};
#define FA_READ 0x01
#define FA_WRITE 0x02
#define FA_CREATE_NEW 0x04
#define FA_CREATE_ALWAYS 0x08
#define FA_OPEN_ALWAYS 0x10
#define AM_DIR 0x10
typedef struct { uint64_t opaque[600 / 8]; } fw_file_t;
typedef struct { uint64_t opaque[88 / 8]; } fw_dir_t;
typedef struct {
	uint64_t size;
	uint16_t date, time;
	uint8_t attrib;
	char altname[13];
	char name[256];
} fw_fileinfo_t;
#define f_open FW_FN(0x00DCEEF8, int, (fw_file_t * fp, const char *path, uint8_t mode))
#define f_close FW_FN(0x00DCF3C8, int, (fw_file_t * fp))
#define f_read FW_FN(0x00DCDF80, int, (fw_file_t * fp, void *buf, uint32_t n, uint32_t *done))
#define f_write FW_FN(0x00DCE13E, int, (fw_file_t * fp, const void *buf, uint32_t n, uint32_t *done))
#define f_lseek FW_FN(0x00DCE336, int, (fw_file_t * fp, uint64_t ofs))
#define f_sync FW_FN(0x00DCF21C, int, (fw_file_t * fp))
#define f_opendir FW_FN(0x00DCE6EE, int, (fw_dir_t * dp, const char *path))
#define f_readdir FW_FN(0x00DCE7F8, int, (fw_dir_t * dp, fw_fileinfo_t *fno))
#define f_closedir FW_FN(0x00DCE7CA, int, (fw_dir_t * dp))
#define f_stat FW_FN(0x00DCE8C6, int, (const char *path, fw_fileinfo_t *fno))
#define f_getfree FW_FN(0x00DCE934, int, (const char *path, uint32_t *free_clusters, void **fs))
#define f_unlink FW_FN(0x00DCEA52, int, (const char *path))
#define f_rename FW_FN(0x00DCEB5C, int, (const char *old_path, const char *new_path))
#define f_mkdir FW_FN(0x00DCF3FA, int, (const char *path))

#define FW_AUDIO_HW (*(const uint8_t *volatile *)(uintptr_t)0x0081E4F4u)
#define FW_AUDIO_HW_STATE 0x21
#define FW_AUDIO_PA_CB 0x00D6BE99u

#define fw_is_ram(p) ((uintptr_t)(p) >= 0x00800000u && (uintptr_t)(p) < 0x00900000u)
#define fw_os_calloc FW_FN(0x00D4E200, void *, (uint32_t n, uint32_t size))
#define fw_os_free FW_FN(0x00D4E244, void, (void *p))
#define fw_os_heap_free FW_FN(0x00D4E250, uint32_t, (void))
#define fw_os_sleep FW_FN(0x00D4E2A4, void, (uint32_t ms))
#define fw_task_create \
	FW_FN(0x00D4E494, void *, (void (*entry)(void *), void *arg, const char *name, int priority, uint32_t stack))
#define fw_task_join FW_FN(0x00D4E550, void, (void *task))
#define fw_sem_create FW_FN(0x00D4E2CE, void *, (void))
#define fw_sem_take FW_FN(0x00D4E33C, int, (void **sem, int timeout_ms))
#define fw_sem_give FW_FN(0x00D4E35E, void, (void **sem))
#define fw_sem_delete FW_FN(0x00D4E2D8, int, (void **sem))
#define fw_watch_checkin FW_FN(0x00D9DE40, int, (void *watch_task))
#define fw_watchdog_setup FW_FN(0x00D9DD10, void, (uint32_t a, uint32_t b, uint32_t c, uint32_t d))
#define FW_CURRENT_TCB (*(const uint8_t *volatile *)0x00800A28u)
#define fw_audio_volume FW_FN(0x00D5546C, uint32_t, (void))
#define fw_volume_save FW_FN(0x00D55240, int, (void))
#define fw_gain_create FW_FN(0x00DBE244, void *, (int type, uint32_t rate, int channels, int bytes))
#define fw_gain_apply FW_FN(0x00DBE278, void, (void *gain, uint32_t volume, void *buf, uint32_t frames))
#define fw_gain_free FW_FN(0x00DBE320, void, (void *gain))
#define fw_media_start FW_FN(0x00D97BFC, int, (const char *path, uint32_t type))
#define fw_jd_prepare \
	FW_FN(0x00D6A3F4, int, (void *jd, void *in, void *pool, uint32_t pool_size, void *dev, int skip_exif))
#define fw_jd_decomp FW_FN(0x00D6A964, int, (void *jd, void *out, uint8_t scale))
