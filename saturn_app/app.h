/* Saturn Bible: what the four source files share. */
#ifndef APP_H
#define APP_H

#include <stdbool.h>
#include <stdint.h>

#include <yaul.h>

#define SCREEN_W 320
#define SCREEN_H 224

/* Nothing that must be read goes outside this box: a CRT hides or bends the rest. */
#define SAFE_X0 16
#define SAFE_X1 304
#define SAFE_Y0 12
#define SAFE_Y1 212

/* ---- gfx.c: a background picture (NBG1) under a text layer (NBG0), both 256 colours ---- */

typedef enum {
        C_CLEAR = 0,                    /* the background shows through */
        C_SHADOW,
        C_TEXT,                         /* cream */
        C_DIM,                          /* text that is not the point */
        C_GOLD,
        C_LINE,                         /* frames and rules */
        C_INK,                          /* text on gold */
        C_FILL,                         /* the selected thing */
        C_KEY,                          /* the resting key */
        C_COUNT
} color_t;

typedef struct {
        int16_t x, y, w, h;
} rect_t;

#define LINE_H 13                       /* a line of text, accents and descenders included */

#define GLYPH_LEFT  "\x01"
#define GLYPH_RIGHT "\x02"
#define GLYPH_UP    "\x03"
#define GLYPH_DOWN  "\x04"

void gfx_init(void);
/* fade out, load picture pic, darken it under the panels (shade 0-32: how much light is left), ready to fade in */
void gfx_background(int pic, const rect_t *panels, int count, int shade);
void gfx_clear(void);
void gfx_clip(int y0, int y1);          /* rows [y0, y1) can be drawn on */
void gfx_fill(int x, int y, int w, int h, color_t c);
void gfx_box(int x, int y, int w, int h, color_t c);            /* filled, rounded */
void gfx_frame(const rect_t *r);
int gfx_text(int x, int y, const char *s, color_t c);           /* returns the x after it */
int gfx_run(int x, int y, const char *s, int len, color_t c);
int gfx_width(const char *s);
int gfx_run_width(const char *s, int len);
void gfx_center(int x, int y, int w, const char *s, color_t c);
void gfx_right(int x, int y, const char *s, color_t c);
void gfx_present(void);                 /* show what was drawn; waits for the vertical blank */
void gfx_wait(void);

/* ---- data.c: the files on the CD ---- */

#define BOOKS 66
#define VERSE_NONE 0xFFFF
#define QUERY_MAX 28

typedef struct {
        int book, chapter, verse;       /* all from 0 */
} ref_t;

extern const char *const book_names[BOOKS];

bool data_init(void);
bool data_picture(int pic, uint8_t *to);                /* PIC_BYTES, see gfx.c */
int bible_chapters(int book);
int bible_verses(int book, int chapter);
uint16_t bible_verse_id(int book, int chapter, int verse);
ref_t bible_ref(uint16_t id);
/* the chapter's text: verse v starts at text + starts[v]; NULL when the CD cannot be read */
const char *bible_chapter(int book, int chapter, uint16_t *starts);
bool bible_verse(uint16_t id, char *to, int size);
char fold(char c);                      /* Latin-1 letter -> plain capital, anything else -> 0 */
char upper(char c);

/* the words that start with prefix, the most used first; returns how many were put in out */
int search_suggest(const char *prefix, int len, uint16_t *out, int max);
const char *search_word(int word);
int search_word_count(int word);
int search_find(const char *word, int len);             /* -1: not in the Bible */
/* the verses that have every word of the query; -1: the CD cannot be read */
int search_run(const char *query, const uint16_t **out);

/* ---- save.c: last position and bookmarks in the backup RAM ---- */

#define MARKS_MAX 40

typedef struct {
        char magic[4];
        uint16_t version;
        uint16_t last;                  /* verse id or VERSE_NONE */
        uint16_t count;
        uint16_t reserved;
        uint16_t marks[MARKS_MAX];      /* in Bible order */
} save_t;

typedef enum {
        SAVE_OK = 0,
        SAVE_NONE,                      /* no backup RAM, or it is not formatted */
        SAVE_FULL
} save_status_t;

extern save_t save;

void save_init(void);
save_status_t save_write(void);
int save_mark_find(uint16_t id);        /* index or -1 */
bool save_mark_toggle(uint16_t id);     /* false: the list is full */

/* ---- low work RAM (1 MB). SCU DMA cannot reach it: only the CPU reads and writes here. ---- */

#define LW_BIBLE    LWRAM(0x00000)      /* BIBLE.IDX   134484 bytes */
#define LW_WORDS    LWRAM(0x22000)      /* WORDS.IDX   454863 bytes */
#define LW_BUP      LWRAM(0x94000)      /* BIOS backup library, 24 KB: must not move */
#define LW_RESULTS  LWRAM(0x9A000)      /* one uint16_t for each verse of the Bible */
#define LW_POSTINGS LWRAM(0xAC000)      /* the verses of one word */
#define LW_CHAPTER  LWRAM(0xC0000)
#define LW_LINES    LWRAM(0xD0000)

#endif
