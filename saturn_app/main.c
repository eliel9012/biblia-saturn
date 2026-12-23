/* Bible for the Sega Saturn: the screens and the controller.
 *
 * Home, books, chapters, reading, search, results and bookmarks share one layout: a header, a body and a footer with
 * the buttons, all inside the CRT safe area. Drawing is in gfx.c, CD files in data.c, backup RAM in save.c. */
#include <stdio.h>
#include <string.h>

#include "app.h"

#define VERSION "2.0"

enum { PIC_COVER = 0, PIC_MENU_A = 1, PIC_MENU_B = 2, PIC_BOOKS = 3 };

static const rect_t _panels[] = {
        { SAFE_X0, SAFE_Y0, SAFE_X1 - SAFE_X0, 18 },            /* header */
        { SAFE_X0, 33, SAFE_X1 - SAFE_X0, 162 },                /* body */
        { SAFE_X0, 198, SAFE_X1 - SAFE_X0, 15 }                 /* footer */
};
#define BODY (_panels[1])
#define IN_X0 (SAFE_X0 + 10)            /* text inside a panel */
#define IN_X1 (SAFE_X1 - 10)
#define SHADE_MENU 7
#define SHADE_READ 4                    /* long text: almost no picture behind it */

typedef enum { S_HOME, S_BOOKS, S_CHAPTERS, S_READ, S_SEARCH, S_RESULTS, S_MARKS, S_ABOUT } screen_t;

static screen_t _screen;
static bool _dirty;                     /* the canvas must be drawn again */
static int _book, _chapter;             /* chosen in the lists or being read */
static int _variant;                    /* which of the two pictures; changes at each visit */

/* ---- controller ---- */

enum {
        B_RIGHT = 0x8000, B_LEFT = 0x4000, B_DOWN = 0x2000, B_UP = 0x1000, B_START = 0x0800, B_A = 0x0400,
        B_C = 0x0200, B_B = 0x0100, B_R = 0x0080, B_X = 0x0040, B_Y = 0x0020, B_Z = 0x0010, B_L = 0x0008
};
#define B_REPEAT (B_RIGHT | B_LEFT | B_DOWN | B_UP | B_L | B_R)
#define REPEAT_DELAY 20
#define REPEAT_EVERY 5

static volatile uint16_t _pad_held;
static smpc_peripheral_digital_t _pad;

static void
vblank_out(void *work __unused)
{
        smpc_peripheral_process();
        smpc_peripheral_digital_port(1, &_pad);
        _pad_held = _pad.connected ? _pad.held.raw & 0xFFF8 : 0;
        smpc_peripheral_intback_issue();
}

#ifdef SCRIPT
#include "script.h"                     /* tests: buttons from a list instead of the pad (tools/emu_test.py) */
#endif

/* the buttons that act on this frame: newly down, or a direction held long enough */
static uint16_t
buttons(void)
{
        static uint16_t was;
        static int frames;
#ifdef SCRIPT
        const uint16_t held = script_held();
#else
        const uint16_t held = _pad_held;
#endif
        uint16_t now = held & ~was;

        if (held != was) {
                frames = 0;
        } else if (++frames >= REPEAT_DELAY + REPEAT_EVERY) {
                frames = REPEAT_DELAY;
                now |= held & B_REPEAT;
        }
        was = held;
        return now;
}

/* ---- pieces every screen uses ---- */

static void
header(const char *title, const char *right)
{
        gfx_frame(&_panels[0]);
        gfx_text(IN_X0, SAFE_Y0 + 2, title, C_GOLD);
        gfx_right(IN_X1, SAFE_Y0 + 2, right, C_DIM);
        gfx_frame(&BODY);
}

/* pairs of button, what it does; NULL ends */
static void
footer(const char *const *hints)
{
        int x = IN_X0 - 4;

        for (; hints[0] != NULL; hints += 2) {
                const int w = gfx_width(hints[0]) + 8;

                gfx_box(x, 200, w, 11, C_LINE);
                gfx_text(x + 4, 198, hints[0], C_TEXT);
                x += w + (hints[1][0] == '\0' ? 2 : 4);
                x = hints[1][0] == '\0' ? x : gfx_text(x, 198, hints[1], C_DIM) + 6;
        }
}
#define FOOTER(...) footer((const char *const[]){ __VA_ARGS__, NULL })

static void
scrollbar(int first, int shown, int total)
{
        const int h = BODY.h - 16;

        if (total <= shown) {
                return;
        }

        int bar = h * shown / total;

        bar = bar < 10 ? 10 : bar;
        gfx_fill(SAFE_X1 - 8, BODY.y + 8, 2, h, C_KEY);
        gfx_fill(SAFE_X1 - 8, BODY.y + 8 + (h - bar) * first / (total - shown), 2, bar, C_GOLD);
}

static int
limit(int v, int lo, int hi)
{
        return v < lo ? lo : v > hi ? hi : v;
}

static void
ref_name(char *to, ref_t r)
{
        (void)sprintf(to, "%s %d:%d", book_names[r.book], r.chapter + 1, r.verse + 1);
}

static void
background(int pic, int shade)
{
        gfx_background(pic, _panels, 3, shade);
}

static void
book_background(int shade)
{
        background(PIC_BOOKS + _book * 2 + _variant, shade);
}

/* a short notice at the foot of the screen */
static const char *_notice;
static int _notice_left;

static void
notice(const char *s)
{
        _notice = s;
        _notice_left = 120;
        _dirty = true;
}

static bool _unsaved;
static int _still;                      /* frames since the position last moved */

static void
save_now(bool tell)
{
        const save_status_t st = save_write();

        _unsaved = false;
        if (tell && st != SAVE_OK) {
                notice(st == SAVE_FULL ? "Memória do console cheia: não salvo" : "Sem memória de backup: não salvo");
        }
}

/* ---- home ---- */

static int _home_item;

static void
home_enter(void)
{
        static const rect_t menu = { 66, 91, 188, 90 };

        _screen = S_HOME;
        gfx_background(PIC_COVER, &menu, 1, 14);
        _dirty = true;
}

static void
home_draw(void)
{
        char last[48], marks[32];
        const char *const items[] = { last, "Livros", "Pesquisar", marks, "Sobre e controles" };

        if (save.last == VERSE_NONE) {
                (void)strcpy(last, "Começar: Gênesis 1");
        } else {
                (void)strcpy(last, "Continuar: ");
                ref_name(last + strlen(last), bible_ref(save.last));
                if (gfx_width(last) > 172) {
                        ref_name(last, bible_ref(save.last));
                }
        }
        (void)sprintf(marks, save.count > 0 ? "Marcadores (%d)" : "Marcadores", save.count);
        for (int i = 0; i < 5; i++) {
                const int y = 94 + i * 17;

                if (i == _home_item) {
                        gfx_box(70, y, 180, 16, C_FILL);
                }
                gfx_center(70, y + 1, 180, items[i], i == _home_item ? C_INK : C_TEXT);
        }
        gfx_center(0, 188, SCREEN_W, "© Eliel 2026", C_DIM);
}

static void books_enter(void);
static void read_enter(uint16_t id, screen_t back);
static void search_enter(void);
static void marks_enter(void);
static void about_enter(void);

static void
home_input(uint16_t b)
{
        if (b & B_UP) _home_item = (_home_item + 4) % 5;
        if (b & B_DOWN) _home_item = (_home_item + 1) % 5;
        if (b & (B_A | B_C | B_START)) {
                switch (_home_item) {
                case 0: read_enter(save.last == VERSE_NONE ? 0 : save.last, S_CHAPTERS); break;
                case 1: books_enter(); break;
                case 2: search_enter(); break;
                case 3: marks_enter(); break;
                default: about_enter(); break;
                }
        }
}

/* ---- books: two columns of ten, Old and New Testament never on the same page ---- */

#define BOOK_ROWS 10
#define NT_FIRST 39

static const struct {
        uint8_t first, count, rows;
} _book_pages[] = { { 0, 20, 10 }, { 20, 19, 10 }, { 39, 14, 7 }, { 53, 13, 7 } };

static int
book_page(void)
{
        int p = 0;

        while (p < 3 && _book >= _book_pages[p + 1].first) {
                p++;
        }
        return p;
}

static void
books_enter(void)
{
        _screen = S_BOOKS;
        _variant ^= 1;
        background(_variant ? PIC_MENU_B : PIC_MENU_A, SHADE_MENU);
        _dirty = true;
}

static void
books_draw(void)
{
        const int p = book_page(), rows = _book_pages[p].rows;
        const int pitch = rows == BOOK_ROWS ? 15 : 20, top = BODY.y + (BODY.h - rows * pitch) / 2;
        char right[8];

        (void)sprintf(right, "%d/4", p + 1);
        header(p < 2 ? "Antigo Testamento" : "Novo Testamento", right);
        for (int i = 0; i < _book_pages[p].count; i++) {
                const int x = SAFE_X0 + 6 + i / rows * 139, y = top + i % rows * pitch + (pitch - 15) / 2;
                const bool on = _book_pages[p].first + i == _book;

                if (on) {
                        gfx_box(x, y, 137, 15, C_FILL);
                }
                gfx_text(x + 7, y, book_names[_book_pages[p].first + i], on ? C_INK : C_TEXT);
        }
        FOOTER("A", "abrir", "B", "voltar", "L", "", "R", "página");
}

static void chapters_enter(void);

static void
books_input(uint16_t b)
{
        const int p = book_page(), rows = _book_pages[p].rows;
        const int at = _book - _book_pages[p].first;
        int to = _book;

        if (b & (B_A | B_C | B_START)) {
                _chapter = 0;
                chapters_enter();
                return;
        }
        if (b & B_B) {
                home_enter();
                return;
        }
        if (b & B_UP) to = _book - 1;
        if (b & B_DOWN) to = _book + 1;
        if (b & B_RIGHT) {
                to = at < rows ? _book + rows : p < 3 ? _book_pages[p + 1].first + at % rows : _book;
                to = at < rows ? limit(to, 0, _book_pages[p].first + _book_pages[p].count - 1) : to;
        }
        if (b & B_LEFT) {
                to = at >= rows ? _book - rows : _book;
                if (at < rows && p > 0) {
                        to = limit(_book_pages[p - 1].first + _book_pages[p - 1].rows + at % rows, 0, _book_pages[p].first - 1);
                }
        }
        if (b & B_R) to = _book_pages[(p + 1) % 4].first;
        if (b & B_L) to = _book_pages[(p + 3) % 4].first;
        _book = (to + BOOKS) % BOOKS;
}

/* ---- chapters: ten to a row, so the tens line up ---- */

#define CH_COLS 10
#define CH_ROWS 8
#define CH_PAGE (CH_COLS * CH_ROWS)

static void
chapters_enter(void)
{
        _screen = S_CHAPTERS;
        book_background(SHADE_MENU);
        _dirty = true;
}

static void
chapters_draw(void)
{
        const int total = bible_chapters(_book), first = _chapter / CH_PAGE * CH_PAGE;
        char s[24];

        (void)sprintf(s, total == 1 ? "%d capítulo" : "%d capítulos", total);
        header(book_names[_book], s);
        for (int i = first; i < total && i < first + CH_PAGE; i++) {
                const int x = SAFE_X0 + 9 + (i - first) % CH_COLS * 27, y = BODY.y + 5 + (i - first) / CH_COLS * 19;
                const bool on = i == _chapter;

                if (on) {
                        gfx_box(x, y + 1, 26, 17, C_FILL);
                }
                (void)sprintf(s, "%d", i + 1);
                gfx_center(x, y + 2, 27, s, on ? C_INK : C_TEXT);
        }
        if (total > CH_PAGE) {
                FOOTER("A", "ler", "B", "livros", "L", "", "R", "página");
        } else {
                FOOTER("A", "ler", "B", "livros");
        }
}

static void
chapters_input(uint16_t b)
{
        const int last = bible_chapters(_book) - 1;
        int to = _chapter;

        if (b & (B_A | B_C | B_START)) {
                read_enter(bible_verse_id(_book, _chapter, 0), S_CHAPTERS);
                return;
        }
        if (b & B_B) {
                books_enter();
                return;
        }
        if (b & B_LEFT) to--;
        if (b & B_RIGHT) to++;
        if ((b & B_UP) && to >= CH_COLS) to -= CH_COLS;
        if ((b & B_DOWN) && to / CH_COLS < last / CH_COLS) to += CH_COLS;
        if (b & B_L) to -= CH_PAGE;
        if (b & B_R) to += CH_PAGE;
        _chapter = limit(to, 0, last);
}

/* ---- reading ---- */

#define VIEW_ROWS 12
#define VIEW_Y (BODY.y + 2)
#define VIEW_X (SAFE_X0 + 13)
#define VIEW_W (SAFE_X1 - 12 - VIEW_X)
#define LINES_MAX 2000
#define VERSES_MAX 200

typedef struct {
        uint16_t start;                 /* in the chapter's text */
        uint8_t len, verse;
} line_t;

static line_t *const _lines = (line_t *)LW_LINES;
static int _line_count;
static uint16_t _verse_start[VERSES_MAX], _verse_line[VERSES_MAX + 1];
static const char *_text;
static int _verses, _verse;             /* in this chapter; the marked one */
static int _top;                        /* first line on screen */
static int _scroll;                     /* pixels on screen now, on its way to _top */
static screen_t _back;                  /* where B goes */

/* how much of s fits in w pixels, broken at a space when there is one */
static int
wrap(const char *s, int w)
{
        int len = 0, fit = 0;

        while (s[len] != '\0') {
                int word = len;

                while (s[word] != '\0' && s[word] != ' ') {
                        word++;
                }
                if (gfx_run_width(s, word) > w) {
                        break;
                }
                fit = word;
                while (s[word] == ' ') {
                        word++;
                }
                len = word;
        }
        if (fit == 0) {                 /* one word wider than the line */
                while (s[fit] != '\0' && gfx_run_width(s, fit + 1) <= w) {
                        fit++;
                }
        }
        return fit;
}

static int
number_width(int verse)
{
        char n[8];

        (void)sprintf(n, "%d", verse + 1);
        return gfx_width(n) + 5;
}

static void
read_load(int verse)
{
        _verses = bible_verses(_book, _chapter);
        _verse = limit(verse, 0, _verses - 1);
        _text = bible_chapter(_book, _chapter, _verse_start);
        _line_count = 0;
        for (int v = 0; v < _verses; v++) {
                _verse_line[v] = _line_count;
                if (_text == NULL) {
                        continue;
                }

                const char *s = _text + _verse_start[v];
                int w = VIEW_W - number_width(v);

                do {
                        const int len = wrap(s, w);

                        _lines[_line_count++] = (line_t){ .start = s - _text, .len = len, .verse = v };
                        s += len;
                        while (*s == ' ') {
                                s++;
                        }
                        w = VIEW_W;
                } while (*s != '\0' && _line_count < LINES_MAX);
        }
        _verse_line[_verses] = _line_count;
}

static int
top_max(void)
{
        return _line_count > VIEW_ROWS ? _line_count - VIEW_ROWS : 0;
}

/* bring the marked verse on screen, moving as little as possible */
static void
read_follow(void)
{
        const int first = _verse_line[_verse], end = _verse_line[_verse + 1];

        if (end > _top + VIEW_ROWS) _top = end - VIEW_ROWS;
        if (first < _top || end - first > VIEW_ROWS) _top = first;
        _top = limit(_top, 0, top_max());
}

static void
read_moved(void)
{
        save.last = bible_verse_id(_book, _chapter, _verse);
        _unsaved = true;
        _still = 0;
}

static void
read_enter(uint16_t id, screen_t back)
{
        const ref_t r = bible_ref(id);

        _screen = S_READ;
        _back = back;
        _book = r.book;
        _chapter = r.chapter;
        book_background(SHADE_READ);
        read_load(r.verse);
        _top = r.verse > 0 && _verse_line[r.verse] > 0 ? _verse_line[r.verse] - 1 : 0;
        read_follow();
        _scroll = _top * LINE_H;
        read_moved();
        _dirty = true;
}

/* to the next (+1) or previous (-1) chapter, across books; at_end: land on its last page */
static void
read_turn(int d, bool at_end)
{
        const int book = _book;
        int to = _chapter + d;

        if (to < 0) {
                if (_book == 0) {
                        return;
                }
                _book--;
                to = bible_chapters(_book) - 1;
        } else if (to >= bible_chapters(_book)) {
                if (_book == BOOKS - 1) {
                        return;
                }
                _book++;
                to = 0;
        }
        _chapter = to;
        if (_book != book) {
                book_background(SHADE_READ);
        }
        read_load(0);
        _top = at_end ? top_max() : 0;
        if (at_end) {
                while (_verse < _verses - 1 && _verse_line[_verse] < _top) {
                        _verse++;
                }
        }
        _scroll = _top * LINE_H;
        read_moved();
}

static void
read_draw(void)
{
        char title[40], right[24];

        (void)sprintf(title, "%s %d", book_names[_book], _chapter + 1);
        (void)sprintf(right, "versículo %d/%d", _verse + 1, _verses);
        header(title, right);
        if (_text == NULL) {
                gfx_center(0, BODY.y + 70, SCREEN_W, "Não foi possível ler o disco.", C_TEXT);
        }
        gfx_clip(VIEW_Y, VIEW_Y + VIEW_ROWS * LINE_H);
        for (int i = _scroll / LINE_H; i < _line_count && i <= _scroll / LINE_H + VIEW_ROWS; i++) {
                const line_t *l = &_lines[i];
                const int y = VIEW_Y + i * LINE_H - _scroll;
                const bool on = l->verse == _verse;
                int x = VIEW_X;

                if (on) {
                        gfx_fill(SAFE_X0 + 6, y, 3, LINE_H, C_GOLD);
                }
                if (i == _verse_line[l->verse]) {
                        char n[8];

                        (void)sprintf(n, "%d", l->verse + 1);
                        if (save_mark_find(bible_verse_id(_book, _chapter, l->verse)) >= 0) {
                                gfx_box(x - 2, y + 1, gfx_width(n) + 4, 12, C_FILL);
                                gfx_text(x, y, n, C_INK);
                        } else {
                                gfx_text(x, y, n, C_GOLD);
                        }
                        x += number_width(l->verse);
                }
                gfx_run(x, y, _text + l->start, l->len, C_TEXT);
        }
        gfx_clip(0, SCREEN_H);
        scrollbar(_scroll, VIEW_ROWS * LINE_H, _line_count * LINE_H);
        FOOTER("A", "marcar", "B", "voltar", GLYPH_LEFT, "", GLYPH_RIGHT, "página", "L", "", "R", "cap.");
}

static void
read_input(uint16_t b)
{
        const int top = _top, verse = _verse;

        if (b & B_B) {
                save_now(false);
                switch (_back) {
                case S_RESULTS: _screen = S_RESULTS; background(PIC_MENU_B, SHADE_MENU); break;
                case S_MARKS: marks_enter(); break;
                default: chapters_enter(); break;
                }
                _dirty = true;
                return;
        }
        if (b & B_START) {
                save_now(false);
                home_enter();
                return;
        }
        if (_text == NULL) {
                return;
        }
        if (b & (B_A | B_C)) {
                const uint16_t id = bible_verse_id(_book, _chapter, _verse);

                if (!save_mark_toggle(id)) {
                        notice("Os 40 marcadores estão em uso");
                } else {
                        notice(save_mark_find(id) >= 0 ? "Versículo marcado" : "Marcador removido");
                        save_now(true);
                }
                return;
        }
        if (b & B_L) {
                read_turn(-1, false);
                return;
        }
        if (b & B_R) {
                read_turn(1, false);
                return;
        }
        if (b & B_DOWN) {
                if (_verse_line[_verse + 1] > _top + VIEW_ROWS) {       /* longer than the screen: go through it */
                        _top = limit(_top + 3, 0, top_max());
                } else if (_verse < _verses - 1) {
                        _verse++;
                        read_follow();
                }
        }
        if (b & B_UP) {
                if (_verse_line[_verse] < _top) {
                        _top = limit(_top - 3, _verse_line[_verse], top_max());
                } else if (_verse > 0) {
                        _verse--;
                        read_follow();
                }
        }
        if (b & B_RIGHT) {
                if (_top >= top_max()) {
                        read_turn(1, false);
                        return;
                }
                _top = limit(_top + VIEW_ROWS - 1, 0, top_max());
                while (_verse < _verses - 1 && _verse_line[_verse] < _top) {
                        _verse++;
                }
        }
        if (b & B_LEFT) {
                if (_top == 0) {
                        read_turn(-1, true);
                        return;
                }
                _top = limit(_top - VIEW_ROWS + 1, 0, top_max());
                while (_verse > 0 && _verse_line[_verse - 1] >= _top) {
                        _verse--;
                }
        }
        if (_top != top || _verse != verse) {
                read_moved();
        }
}

static void
read_tick(void)
{
        const int d = _top * LINE_H - _scroll;

        if (d != 0) {
                _scroll += d / 3 != 0 ? d / 3 : d > 0 ? 1 : -1;
                _dirty = true;
        }
        if (_unsaved && ++_still > 180) {       /* stopped to read: keep the place */
                save_now(false);
        }
}

/* ---- search ---- */

#define KEY_COLS 7
#define KEYS 28
#define SPACE_KEY 26
#define ERASE_KEY 27
#define SUGGEST_MAX 6

static char _query[QUERY_MAX + 1];
static int _query_len;
static int _key;
static uint16_t _suggest[SUGGEST_MAX];
static int _suggest_count;
static int _suggest_at = -1;            /* the chosen one, -1: on the keyboard */

static int
query_word(void)                        /* where the last word starts */
{
        int i = _query_len;

        while (i > 0 && _query[i - 1] != ' ') {
                i--;
        }
        return i;
}

static void
query_changed(void)
{
        const int w = query_word();

        _query[_query_len] = '\0';
        _suggest_count = search_suggest(_query + w, _query_len - w, _suggest, SUGGEST_MAX);
        _suggest_at = -1;
}

static void
query_add(char c)
{
        if (_query_len < QUERY_MAX && (c != ' ' || (_query_len > 0 && _query[_query_len - 1] != ' '))) {
                _query[_query_len++] = c;
                query_changed();
        }
}

static void
query_erase(void)
{
        if (_query_len > 0) {
                _query_len--;
                query_changed();
        }
}

static void
query_take(int suggestion)
{
        const char *s = search_word(_suggest[suggestion]);
        const int w = query_word();

        if (w + (int)strlen(s) > QUERY_MAX) {
                return;
        }
        _query_len = w;
        for (; *s != '\0'; s++) {
                _query[_query_len++] = upper(*s);
        }
        query_changed();
}

static void
search_enter(void)
{
        _screen = S_SEARCH;
        background(PIC_MENU_B, SHADE_MENU);
        _suggest_at = -1;
        _dirty = true;
}

static void
word_upper(char *to, const char *s)
{
        do {
                *to++ = upper(*s);
        } while (*s++ != '\0');
}

static void
search_draw(void)
{
        const int kx = SAFE_X0 + 9, ky = BODY.y + 34;
        char s[48];

        header("Pesquisar", "palavras do texto");
        gfx_box(kx, BODY.y + 8, SAFE_X1 - SAFE_X0 - 18, 18, C_KEY);
        gfx_fill(gfx_text(kx + 7, BODY.y + 10, _query, C_TEXT) + 1, BODY.y + 12, 2, 11, C_GOLD);
        for (int i = 0; i < KEYS; i++) {
                const int x = kx + i % KEY_COLS * 23, y = ky + i / KEY_COLS * 22;
                const bool on = i == _key && _suggest_at < 0;
                const color_t c = on ? C_INK : C_TEXT;

                gfx_box(x, y, 21, 20, on ? C_FILL : C_KEY);
                if (i == SPACE_KEY) {
                        gfx_fill(x + 5, y + 13, 11, 2, c);
                        gfx_fill(x + 5, y + 10, 2, 3, c);
                        gfx_fill(x + 14, y + 10, 2, 3, c);
                } else if (i == ERASE_KEY) {
                        gfx_center(x, y + 4, 22, GLYPH_LEFT, c);
                } else {
                        s[0] = 'A' + i;
                        s[1] = '\0';
                        gfx_center(x, y + 3, 21, s, c);
                }
        }
        for (int i = 0; i < _suggest_count; i++) {
                const int x = kx + 166, y = ky + i * 15;
                const bool on = i == _suggest_at;

                if (on) {
                        gfx_box(x, y, 104, 15, C_FILL);
                }
                word_upper(s, search_word(_suggest[i]));

                int len = strlen(s);

                while (gfx_run_width(s, len) > 96) {
                        len--;
                }
                gfx_run(x + 4, y, s, len, on ? C_INK : C_TEXT);
        }

        const int w = query_word(), word = search_find(_query + w, _query_len - w);

        if (_query_len == 0) {
                (void)strcpy(s, "Escreva uma ou mais palavras.");
        } else if (_query_len == w) {
                (void)strcpy(s, "Outra palavra, ou START para buscar.");
        } else if (word >= 0) {
                const int n = search_word_count(word);

                (void)sprintf(s, n == 1 ? "Está em %d versículo." : "Está em %d versículos.", n);
        } else {
                (void)strcpy(s, _suggest_count > 0 ? "Complete ou escolha na lista." : "Essa palavra não está na Bíblia.");
        }
        gfx_text(kx + 2, BODY.y + BODY.h - 34, s, C_GOLD);
        gfx_text(kx + 2, BODY.y + BODY.h - 19, "Acentos não fazem diferença.", C_DIM);
        FOOTER("A", "letra", "B", _query_len > 0 ? "apaga" : "volta", "C", "espaço", "START", "busca");
}

static void results_enter(void);

static void
search_input(uint16_t b)
{
        if (b & B_START) {
                results_enter();
                return;
        }
        if (b & B_B) {
                if (_query_len == 0) {
                        home_enter();
                } else {
                        query_erase();
                }
                return;
        }
        if (b & B_C) {
                query_add(' ');
                return;
        }
        if (_suggest_at >= 0) {
                if (b & B_A) query_take(_suggest_at);
                else if (b & B_LEFT) _suggest_at = -1;
                else if (b & B_UP) _suggest_at = (_suggest_at + _suggest_count - 1) % _suggest_count;
                else if (b & B_DOWN) _suggest_at = (_suggest_at + 1) % _suggest_count;
                return;
        }
        if (b & B_A) {
                if (_key == ERASE_KEY) {
                        query_erase();
                } else {
                        query_add(_key == SPACE_KEY ? ' ' : 'A' + _key);
                }
                return;
        }
        if (b & B_UP) _key = (_key + KEYS - KEY_COLS) % KEYS;
        if (b & B_DOWN) _key = (_key + KEY_COLS) % KEYS;
        if (b & B_LEFT) _key += _key % KEY_COLS == 0 ? KEY_COLS - 1 : -1;
        if (b & B_RIGHT) {
                if (_key % KEY_COLS < KEY_COLS - 1) {
                        _key++;
                } else if (_suggest_count > 0) {
                        _suggest_at = limit(_key / KEY_COLS, 0, _suggest_count - 1);
                } else {
                        _key -= KEY_COLS - 1;
                }
        }
}

/* ---- lists of verses: search results and bookmarks ---- */

#define LIST_ROWS 4
#define ROW_H 39

static const uint16_t *_list;
static int _list_count, _list_at;
static struct {
        uint16_t id;
        bool loaded;
        char text[640];
} _rows[LIST_ROWS];

static void
list_show(const uint16_t *list, int count, int at)
{
        _list = list;
        _list_count = count;
        _list_at = limit(at, 0, count > 0 ? count - 1 : 0);
        for (int i = 0; i < LIST_ROWS; i++) {
                _rows[i].loaded = false;
        }
}

/* one verse from the CD per frame, so the list answers while it fills */
static void
list_tick(void)
{
        const int first = _list_at / LIST_ROWS * LIST_ROWS;

        for (int i = 0; i < LIST_ROWS && first + i < _list_count; i++) {
                if (!_rows[i].loaded || _rows[i].id != _list[first + i]) {
                        _rows[i].id = _list[first + i];
                        if (!bible_verse(_rows[i].id, _rows[i].text, sizeof(_rows[i].text))) {
                                (void)strcpy(_rows[i].text, "Não foi possível ler o disco.");
                        }
                        _rows[i].loaded = true;
                        _dirty = true;
                        return;
                }
        }
}

/* is the word s[0..len) one of the query's? */
static bool
in_query(const char *s, int len)
{
        for (const char *q = _query; *q != '\0';) {
                int n = 0;

                while (q[n] != '\0' && q[n] != ' ') {
                        n++;
                }
                if (n == len) {
                        int i = 0;

                        while (i < n && fold(q[i]) == fold(s[i])) {
                                i++;
                        }
                        if (i == n) {
                                return true;
                        }
                }
                q += n;
                while (*q == ' ') {
                        q++;
                }
        }
        return false;
}

static int
word_len(const char *s)
{
        int n = 0;

        while (fold(s[n]) != 0) {
                n++;
        }
        return n;
}

static void
row_line(int x, int y, const char *s, int len, bool search, color_t c)
{
        while (len > 0) {
                int n = word_len(s);
                const bool hit = search && n > 0 && in_query(s, n);

                n = n > 0 ? n : 1;
                n = n < len ? n : len;
                x = gfx_run(x, y, s, n, hit ? C_GOLD : c);
                s += n;
                len -= n;
        }
}

static void
list_draw(bool search)
{
        const int first = _list_at / LIST_ROWS * LIST_ROWS;

        for (int i = 0; i < LIST_ROWS && first + i < _list_count; i++) {
                const int x = SAFE_X0 + 15, y = BODY.y + 2 + i * ROW_H, w = SAFE_X1 - 14 - x;
                const bool on = first + i == _list_at;
                char name[40];

                ref_name(name, bible_ref(_list[first + i]));
                if (on) {
                        gfx_box(SAFE_X0 + 7, y + 1, gfx_width(name) + 16, 12, C_FILL);
                }
                gfx_text(x, y, name, on ? C_INK : C_GOLD);
                if (!_rows[i].loaded || _rows[i].id != _list[first + i]) {
                        continue;
                }

                const color_t c = on ? C_TEXT : C_DIM;
                const char *s = _rows[i].text;
                int cut = 0;            /* pixels taken by "..." when the start is left out */

                if (search) {           /* start near the first word found, if it would not show */
                        const int one = wrap(s, w), two = one + wrap(s + one + (s[one] == ' '), w);
                        int hit = 0;

                        while (s[hit] != '\0') {
                                const int n = word_len(s + hit);

                                if (n > 0 && in_query(s + hit, n)) {
                                        break;
                                }
                                hit += n > 0 ? n : 1;
                        }
                        if (s[hit] != '\0' && hit + 8 > two && two < (int)strlen(s) - 1) {
                                hit -= 30;
                                while (s[hit] != ' ') {
                                        hit++;
                                }
                                s += hit + 1;
                                cut = gfx_text(x, y + 13, "...", c) + 1 - x;
                        }
                }

                int n = wrap(s, w - cut);

                row_line(x + cut, y + 13, s, n, search, c);
                s += n;
                while (*s == ' ') {
                        s++;
                }
                n = wrap(s, w);
                if (s[n] != '\0') {
                        n = wrap(s, w - 14);
                        gfx_text(x + gfx_run_width(s, n) + 3, y + 26, "...", c);
                }
                row_line(x, y + 26, s, n, search, c);
        }
        scrollbar(first, LIST_ROWS, (_list_count + LIST_ROWS - 1) / LIST_ROWS * LIST_ROWS);
}

static void
list_move(uint16_t b)
{
        int to = _list_at;

        if (_list_count == 0) {
                return;
        }
        if (b & B_UP) to--;
        if (b & B_DOWN) to++;
        if (b & (B_LEFT | B_L)) to -= LIST_ROWS;
        if (b & (B_RIGHT | B_R)) to += LIST_ROWS;
        _list_at = limit(to, 0, _list_count - 1);
}

static bool _search_failed;

static void
results_enter(void)
{
        const uint16_t *found;

        if (_query_len == 0) {
                notice("Escreva uma palavra primeiro");
                return;
        }

        const int n = search_run(_query, &found);

        _search_failed = n < 0;
        list_show(found, n < 0 ? 0 : n, 0);
        _screen = S_RESULTS;
        _dirty = true;
}

static void
results_draw(void)
{
        char s[32];

        (void)sprintf(s, _list_count == 0 ? "nenhum" : "%d de %d", _list_at + 1, _list_count);
        header(_query, s);
        if (_list_count == 0) {
                gfx_center(0, BODY.y + 62, SCREEN_W, _search_failed ? "Não foi possível ler o disco." :
                           "Nenhum versículo tem", C_TEXT);
                gfx_center(0, BODY.y + 78, SCREEN_W, _search_failed ? "" : "todas essas palavras.", C_TEXT);
                FOOTER("B", "voltar");
                return;
        }
        list_draw(true);
        FOOTER("A", "ler", "B", "voltar", GLYPH_LEFT, "", GLYPH_RIGHT, "página");
}

static void
results_input(uint16_t b)
{
        if (b & (B_B | B_START)) {
                _screen = S_SEARCH;
                return;
        }
        if ((b & (B_A | B_C)) && _list_count > 0) {
                read_enter(_list[_list_at], S_RESULTS);
                return;
        }
        list_move(b);
}

static void
marks_enter(void)
{
        _screen = S_MARKS;
        background(PIC_MENU_B, SHADE_MENU);
        list_show(save.marks, save.count, _list == save.marks ? _list_at : 0);
        _dirty = true;
}

static void
marks_draw(void)
{
        char s[24];

        (void)sprintf(s, "%d de %d", save.count, MARKS_MAX);
        header("Marcadores", s);
        if (save.count == 0) {
                gfx_center(0, BODY.y + 62, SCREEN_W, "Nenhum marcador ainda.", C_TEXT);
                gfx_center(0, BODY.y + 78, SCREEN_W, "Na leitura, o botão A marca o versículo.", C_DIM);
                FOOTER("B", "voltar");
                return;
        }
        list_draw(false);
        FOOTER("A", "ler", "B", "voltar", "X", "remover");
}

static void
marks_input(uint16_t b)
{
        if (b & (B_B | B_START)) {
                home_enter();
                return;
        }
        if (save.count == 0) {
                return;
        }
        if (b & (B_A | B_C)) {
                read_enter(save.marks[_list_at], S_MARKS);
                return;
        }
        if (b & B_X) {
                (void)save_mark_toggle(save.marks[_list_at]);
                list_show(save.marks, save.count, _list_at);
                notice("Marcador removido");
                save_now(true);
                return;
        }
        list_move(b);
}

/* ---- about ---- */

static void
about_enter(void)
{
        _screen = S_ABOUT;
        background(PIC_MENU_B, SHADE_MENU);
        _dirty = true;
}

static void
about_draw(void)
{
        static const char *const keys[][2] = {
                { GLYPH_UP " " GLYPH_DOWN, "versículo anterior ou seguinte" },
                { GLYPH_LEFT " " GLYPH_RIGHT, "página; no fim, muda de capítulo" },
                { "L R", "capítulo anterior ou seguinte" },
                { "A", "marca ou desmarca o versículo" },
                { "START", "volta ao início" }
        };

        header("Sobre", "versão " VERSION);
        gfx_text(IN_X0 + 2, BODY.y + 7, "Bíblia Sagrada para Sega Saturn", C_TEXT);
        gfx_text(IN_X0 + 2, BODY.y + 21, "Almeida Corrigida Fiel (ACF)", C_DIM);
        gfx_text(IN_X0 + 2, BODY.y + 35, "© Eliel 2026", C_DIM);
        gfx_text(IN_X0 + 2, BODY.y + 57, "Na leitura:", C_GOLD);
        for (int i = 0; i < 5; i++) {
                const int y = BODY.y + 73 + i * 16;

                gfx_box(IN_X0 + 2, y, 46, 14, C_LINE);
                gfx_center(IN_X0 + 2, y, 46, keys[i][0], C_TEXT);
                gfx_text(IN_X0 + 55, y, keys[i][1], C_TEXT);
        }
        FOOTER("B", "voltar");
}

/* ---- start ---- */

int
main(void)
{
        if (!data_init()) {
                gfx_clear();
                gfx_center(0, 96, SCREEN_W, "Não foi possível ler o disco.", C_TEXT);
                gfx_center(0, 114, SCREEN_W, "Confira o CD ou a imagem e reinicie.", C_DIM);
                gfx_present();
                while (true) {
                        gfx_wait();
                }
        }
        save_init();
        if (save.last != VERSE_NONE) {
                const ref_t r = bible_ref(save.last);

                _book = r.book;
                _chapter = r.chapter;
        }
        home_enter();

        while (true) {
                const uint16_t b = buttons();

                if (b != 0) {
                        _dirty = true;
                        _notice_left = 0;
                        switch (_screen) {
                        case S_HOME: home_input(b); break;
                        case S_BOOKS: books_input(b); break;
                        case S_CHAPTERS: chapters_input(b); break;
                        case S_READ: read_input(b); break;
                        case S_SEARCH: search_input(b); break;
                        case S_RESULTS: results_input(b); break;
                        case S_MARKS: marks_input(b); break;
                        case S_ABOUT:
                                if (b & (B_A | B_B | B_C | B_START)) home_enter();
                                break;
                        }
                } else if (_screen == S_RESULTS || _screen == S_MARKS) {
                        list_tick();
                }
                if (_screen == S_READ) {
                        read_tick();
                }
                if (_notice_left > 0 && --_notice_left == 0) {
                        _dirty = true;
                }
                if (!_dirty) {
                        gfx_wait();
                        continue;
                }
                _dirty = false;
                gfx_clear();
                switch (_screen) {
                case S_HOME: home_draw(); break;
                case S_BOOKS: books_draw(); break;
                case S_CHAPTERS: chapters_draw(); break;
                case S_READ: read_draw(); break;
                case S_SEARCH: search_draw(); break;
                case S_RESULTS: results_draw(); break;
                case S_MARKS: marks_draw(); break;
                case S_ABOUT: about_draw(); break;
                }
                if (_notice_left > 0) {
                        gfx_box(_panels[2].x, _panels[2].y, _panels[2].w, _panels[2].h, C_FILL);
                        gfx_center(0, 199, SCREEN_W, _notice, C_INK);
                }
                gfx_present();
        }
}

void
user_init(void)
{
        smpc_peripheral_init();
        vdp2_tvmd_display_res_set(VDP2_TVMD_INTERLACE_NONE, VDP2_TVMD_HORZ_NORMAL_A, VDP2_TVMD_VERT_224);
        gfx_init();
        vdp_sync_vblank_out_set(vblank_out, NULL);
        vdp2_tvmd_display_set();
        vdp2_sync();
        vdp2_sync_wait();
}
