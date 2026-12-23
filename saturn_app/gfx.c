/* The two layers and the text. Everything is drawn on a canvas in work RAM and copied by DMA to the hidden page. */
#include <string.h>

#include "app.h"
#include "font.h"

#define PITCH 512
#define PIC_BYTES (36 * 2048)
#define PIC_PIXELS 2048
#define BG_ADDR VDP2_VRAM_ADDR(0, 0)
#define PAGE_ADDR(i) VDP2_VRAM_ADDR(1 + (i), 0)
#define BG_PAL ((volatile uint16_t *)VDP2_CRAM_MODE_1_OFFSET(0, 0, 0))
#define UI_PAL ((volatile uint16_t *)VDP2_CRAM_MODE_1_OFFSET(1, 0, 0))
#define DARK 0x80                       /* colours 128-255 are 0-127 with less light */

#define RGB5(r, g, b) (0x8000 | (b) << 10 | (g) << 5 | (r))

static const uint16_t _ui_colors[C_COUNT] = {
        [C_CLEAR] = 0,
        [C_SHADOW] = RGB5(0, 0, 2),
        [C_TEXT] = RGB5(30, 28, 24),
        [C_DIM] = RGB5(21, 20, 19),
        [C_GOLD] = RGB5(31, 24, 9),
        [C_LINE] = RGB5(20, 15, 6),
        [C_INK] = RGB5(1, 2, 8),
        [C_FILL] = RGB5(30, 23, 10),
        [C_KEY] = RGB5(4, 6, 14)
};

static uint8_t _canvas[SCREEN_H][SCREEN_W] __aligned(16);
static uint8_t _pic[PIC_BYTES] __aligned(16);
static uint16_t _bg_colors[256];
static int _page;
static int _light;                      /* 0 black .. 8 full */
static int _loaded = -1;
static int _clip0, _clip1 = SCREEN_H;

static uint16_t
scale(uint16_t c, int k, int of)
{
        return 0x8000 | ((c >> 10 & 31) * k / of) << 10 | ((c >> 5 & 31) * k / of) << 5 | (c & 31) * k / of;
}

void
gfx_wait(void)
{
        vdp2_sync();
        vdp2_sync_wait();
}

static void
light_set(int light)
{
        gfx_wait();                     /* colour RAM is only touched in the vertical blank */
        for (int i = 0; i < 256; i++) {
                BG_PAL[i] = scale(_bg_colors[i], light, 8);
        }
        for (int i = 0; i < C_COUNT; i++) {
                UI_PAL[i] = scale(_ui_colors[i], light, 8);
        }
        _light = light;
}

static void
copy(uint32_t to, const uint8_t *from)
{
        for (int y = 0; y < SCREEN_H; y++, to += PITCH, from += SCREEN_W) {
                scu_dma_transfer(0, (void *)to, from, SCREEN_W);
                scu_dma_transfer_wait(0);
        }
}

static void
page_set(int page)
{
        const vdp2_scrn_bitmap_format_t format = {
                .scroll_screen = VDP2_SCRN_NBG0,
                .ccc = VDP2_SCRN_CCC_PALETTE_256,
                .bitmap_size = VDP2_SCRN_BITMAP_SIZE_512X256,
                .palette_base = (vdp2_cram_t)UI_PAL,
                .bitmap_base = PAGE_ADDR(page)
        };

        vdp2_scrn_bitmap_format_set(&format);
        _page = page;
}

void
gfx_init(void)
{
        const vdp2_scrn_bitmap_format_t bg = {
                .scroll_screen = VDP2_SCRN_NBG1,
                .ccc = VDP2_SCRN_CCC_PALETTE_256,
                .bitmap_size = VDP2_SCRN_BITMAP_SIZE_512X256,
                .palette_base = (vdp2_cram_t)BG_PAL,
                .bitmap_base = BG_ADDR
        };
        vdp2_vram_cycp_t cycp;

        for (int bank = 0; bank < 4; bank++) {
                cycp.pt[bank].raw = 0xEEEEEEEE; /* CPU and DMA */
        }
        cycp.pt[0].t0 = cycp.pt[0].t1 = VDP2_VRAM_CYCP_CHPNDR_NBG1;
        cycp.pt[1].t0 = cycp.pt[1].t1 = VDP2_VRAM_CYCP_CHPNDR_NBG0;
        cycp.pt[2].t0 = cycp.pt[2].t1 = VDP2_VRAM_CYCP_CHPNDR_NBG0;
        vdp2_cram_mode_set(1);
        vdp2_vram_cycp_set(&cycp);
        vdp2_scrn_bitmap_format_set(&bg);
        (void)memset(_canvas, C_CLEAR, sizeof(_canvas));
        copy(PAGE_ADDR(0), _canvas[0]);
        copy(PAGE_ADDR(1), _canvas[0]);
        copy(BG_ADDR, _canvas[0]);
        page_set(0);
        vdp2_scrn_priority_set(VDP2_SCRN_NBG0, 7);
        vdp2_scrn_priority_set(VDP2_SCRN_NBG1, 5);
        vdp2_scrn_display_set(VDP2_SCRN_DISPTP_NBG0 | VDP2_SCRN_DISP_NBG1);
        vdp2_scrn_back_color_set(VDP2_VRAM_ADDR(3, 0x1FFFE), RGB1555(1, 0, 0, 0));
}

/* rounded corners: how many pixels a row this far from the edge loses on each side */
static int
round_cut(int row, int h)
{
        static const uint8_t cut[] = { 4, 2, 1, 1 };
        const int d = row < h - 1 - row ? row : h - 1 - row;

        return d < 4 ? cut[d] : 0;
}

void
gfx_background(int pic, const rect_t *panels, int count, int shade)
{
        while (_light > 0) {
                light_set(_light - 2);
        }
        if (pic != _loaded) {
                _loaded = data_picture(pic, _pic) ? pic : -1;
                if (_loaded < 0) {
                        (void)memset(_pic, 0, sizeof(_pic));
                }
        }

        uint8_t *px = _pic + PIC_PIXELS;
        uint32_t *w = (uint32_t *)px;

        for (int i = 0; i < SCREEN_W * SCREEN_H / 4; i++) {
                w[i] &= 0x7F7F7F7F;
        }
        for (int p = 0; p < count; p++) {
                const rect_t *r = &panels[p];

                for (int y = 0; y < r->h; y++) {
                        const int cut = round_cut(y, r->h);
                        uint8_t *d = px + (r->y + y) * SCREEN_W + r->x;

                        for (int x = cut; x < r->w - cut; x++) {
                                d[x] |= DARK;
                        }
                }
        }

        const uint16_t *pal = (const uint16_t *)_pic;

        for (int i = 0; i < DARK; i++) {
                const uint16_t c = pal[i];
                const int r = (c & 31) * shade / 32, g = (c >> 5 & 31) * shade / 32, b = (c >> 10 & 31) * shade / 32;

                _bg_colors[i] = c;
                _bg_colors[i + DARK] = RGB5(r, g + 1, b + 4);   /* a touch of the cover's navy */
        }
        copy(BG_ADDR, px);
}

void
gfx_clear(void)
{
        (void)memset(_canvas, C_CLEAR, sizeof(_canvas));
        gfx_clip(0, SCREEN_H);
}

void
gfx_clip(int y0, int y1)
{
        _clip0 = y0;
        _clip1 = y1;
}

void
gfx_fill(int x, int y, int w, int h, color_t c)
{
        for (int j = y < _clip0 ? _clip0 : y; j < y + h && j < _clip1; j++) {
                (void)memset(&_canvas[j][x], c, w);
        }
}

void
gfx_box(int x, int y, int w, int h, color_t c)
{
        for (int j = 0; j < h; j++) {
                const int d = j < h - 1 - j ? j : h - 1 - j;
                const int cut = d == 0 ? 2 : d == 1 ? 1 : 0;

                gfx_fill(x + cut, y + j, w - 2 * cut, 1, c);
        }
}

/* two pixels thick, so an interlaced or composite picture does not lose it */
void
gfx_frame(const rect_t *r)
{
        for (int j = 0; j < r->h; j++) {
                const int cut = round_cut(j, r->h);
                const int thick = j < 2 || j >= r->h - 2 ? r->w - 2 * cut : cut + 2;

                gfx_fill(r->x + cut, r->y + j, thick, 1, C_LINE);
                gfx_fill(r->x + r->w - cut - thick, r->y + j, thick, 1, C_LINE);
        }
}

int
gfx_run(int x, int y, const char *s, int len, color_t c)
{
        for (; len > 0; len--, s++) {
                const uint8_t ch = (uint8_t)*s;
                const int w = font_width[ch];

                if (w == 0 || x + w > SCREEN_W) {
                        continue;
                }
                for (int j = 0; j < FONT_ROWS; j++) {
                        uint32_t bits = font_bits[ch][j];

                        if (y + j < _clip0 || y + j >= _clip1) {
                                continue;
                        }
                        for (uint8_t *d = &_canvas[y + j][x]; bits != 0; d++, bits = bits << 1 & 0xFFFF) {
                                if (bits & 0x8000) {
                                        *d = c;
                                }
                        }
                }
                x += w + 1;
        }
        return x;
}

int
gfx_text(int x, int y, const char *s, color_t c)
{
        return gfx_run(x, y, s, strlen(s), c);
}

int
gfx_run_width(const char *s, int len)
{
        int w = 0;

        for (; len > 0; len--, s++) {
                const int g = font_width[(uint8_t)*s];

                w += g > 0 ? g + 1 : 0;
        }
        return w > 0 ? w - 1 : 0;
}

int
gfx_width(const char *s)
{
        return gfx_run_width(s, strlen(s));
}

void
gfx_center(int x, int y, int w, const char *s, color_t c)
{
        gfx_text(x + (w - gfx_width(s) + 1) / 2, y, s, c);
}

void
gfx_right(int x, int y, const char *s, color_t c)
{
        gfx_text(x - gfx_width(s), y, s, c);
}

void
gfx_present(void)
{
        copy(PAGE_ADDR(_page ^ 1), _canvas[0]);
        page_set(_page ^ 1);
        gfx_wait();
        while (_light < 8) {
                light_set(_light + 2);
        }
}
