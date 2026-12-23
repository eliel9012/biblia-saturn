/* The files on the CD: Bible text and index, word index, pictures. Formats in tools/gen_bible_assets.py,
 * tools/gen_search.py and tools/gen_pictures.py. */
#include <string.h>

#include "app.h"

#define SECTOR 2048
#define PIC_SECTORS 36
#define READ_TRIES 3

typedef enum { F_BIBLE_IDX, F_BIBLE_BIN, F_WORDS_IDX, F_WORDS_BIN, F_PICS, F_COUNT } file_t;

/* as in the ACF text; tools/latin1.py turns the strings into Latin-1 */
const char *const book_names[BOOKS] = {
	"Gênesis",
	"Êxodo",
	"Levítico",
	"Números",
	"Deuteronômio",
	"Josué",
	"Juízes",
	"Rute",
	"1 Samuel",
	"2 Samuel",
	"1 Reis",
	"2 Reis",
	"1 Crônicas",
	"2 Crônicas",
	"Esdras",
	"Neemias",
	"Ester",
	"Jó",
	"Salmos",
	"Provérbios",
	"Eclesiastes",
	"Cânticos",
	"Isaías",
	"Jeremias",
	"Lamentações",
	"Ezequiel",
	"Daniel",
	"Oséias",
	"Joel",
	"Amós",
	"Obadias",
	"Jonas",
	"Miquéias",
	"Naum",
	"Habacuque",
	"Sofonias",
	"Ageu",
	"Zacarias",
	"Malaquias",
	"Mateus",
	"Marcos",
	"Lucas",
	"João",
	"Atos",
	"Romanos",
	"1 Coríntios",
	"2 Coríntios",
	"Gálatas",
	"Efésios",
	"Filipenses",
	"Colossenses",
	"1 Tessalonicenses",
	"2 Tessalonicenses",
	"1 Timóteo",
	"2 Timóteo",
	"Tito",
	"Filemom",
	"Hebreus",
	"Tiago",
	"1 Pedro",
	"2 Pedro",
	"1 João",
	"2 João",
	"3 João",
	"Judas",
	"Apocalipse",
};

static const char *const _file_names[F_COUNT] = { "BIBLE.IDX", "BIBLE.BIN", "WORDS.IDX", "WORDS.BIN", "PICS.BIN" };
static struct {
        fad_t fad;
        uint32_t size;
} _files[F_COUNT];

static uint8_t _verse_sectors[2 * SECTOR] __aligned(4);

static bool
sectors_read(file_t f, uint32_t sector, uint32_t count, void *to)
{
        for (int i = 0; i < READ_TRIES; i++) {
                if (cd_block_sectors_read(_files[f].fad + sector, to, count * SECTOR) == 0) {
                        return true;
                }
        }
        return false;
}

/* bytes [at, at + len) of a file; they start somewhere in the first sector of buf. buf needs len + 4094 bytes */
static const uint8_t *
bytes_read(file_t f, uint32_t at, uint32_t len, void *buf)
{
        const uint32_t first = at / SECTOR, last = (at + len - 1) / SECTOR;

        return sectors_read(f, first, last - first + 1, buf) ? (const uint8_t *)buf + at % SECTOR : NULL;
}

/* ---- Bible ---- (BIBLE.IDX is little-endian) */

#define IDX ((const uint8_t *)LW_BIBLE)
#define IDX_BOOKS (IDX + 20)
#define IDX_CHAPTERS (IDX_BOOKS + BOOKS * 8)

static const uint8_t *_idx_verses;
static uint32_t _chapters, _verses;

static uint32_t
le16(const uint8_t *p)
{
        return p[0] | p[1] << 8;
}

static uint32_t
le32(const uint8_t *p)
{
        return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
}

static uint32_t
verse_at(uint32_t id)
{
        return id < _verses ? le32(_idx_verses + id * 4) : _files[F_BIBLE_BIN].size;
}

int
bible_chapters(int book)
{
        return le16(IDX_BOOKS + book * 8 + 4);
}

static const uint8_t *
chapter_entry(int book, int chapter)
{
        return IDX_CHAPTERS + (le32(IDX_BOOKS + book * 8) + chapter) * 8;
}

int
bible_verses(int book, int chapter)
{
        return le16(chapter_entry(book, chapter) + 4);
}

uint16_t
bible_verse_id(int book, int chapter, int verse)
{
        return le32(chapter_entry(book, chapter)) + verse;
}

ref_t
bible_ref(uint16_t id)
{
        ref_t r = { BOOKS - 1, 0, 0 };

        while (r.book > 0 && bible_verse_id(r.book, 0, 0) > id) {
                r.book--;
        }
        r.chapter = bible_chapters(r.book) - 1;
        while (r.chapter > 0 && bible_verse_id(r.book, r.chapter, 0) > id) {
                r.chapter--;
        }
        r.verse = id - bible_verse_id(r.book, r.chapter, 0);
        return r;
}

const char *
bible_chapter(int book, int chapter, uint16_t *starts)
{
        const uint32_t first = bible_verse_id(book, chapter, 0);
        const int verses = bible_verses(book, chapter);
        const uint32_t at = verse_at(first);

        for (int v = 0; v < verses; v++) {
                starts[v] = verse_at(first + v) - at;
        }
        return (const char *)bytes_read(F_BIBLE_BIN, at, verse_at(first + verses) - at, (void *)LW_CHAPTER);
}

bool
bible_verse(uint16_t id, char *to, int size)
{
        const uint32_t at = verse_at(id);
        const uint8_t *s = bytes_read(F_BIBLE_BIN, at, verse_at(id + 1) - at, _verse_sectors);

        if (s == NULL) {
                return false;
        }
        (void)strncpy(to, (const char *)s, size - 1);
        to[size - 1] = '\0';
        return true;
}

/* ---- words ---- (WORDS.IDX is big-endian: read in place) */

#define WORDS ((const uint32_t *)LW_WORDS)
#define WORD_COUNT ((int)WORDS[1])
#define WORD_ENTRY(w) (WORDS + 3 + (w) * 2)

static const uint16_t *_word_verses;
static const char *_word_text;

char
upper(char c)
{
        const uint8_t u = (uint8_t)c;

        return (u >= 'a' && u <= 'z') || (u >= 0xE0 && u != 0xF7 && u != 0xFF) ? c - 0x20 : c;
}

char
fold(char c)
{
        static const char plain[] = "AAAAAA\0CEEEEIIII\0NOOOOO\0\0UUUUY\0\0";     /* from 0xC0 */
        const uint8_t u = (uint8_t)upper(c);

        if (u >= 0xC0 && u < 0xE0) {
                return plain[u - 0xC0];
        }
        return u >= 'A' && u <= 'Z' ? u : 0;
}

const char *
search_word(int word)
{
        return _word_text + WORD_ENTRY(word)[0];
}

int
search_word_count(int word)
{
        return _word_verses[word];
}

/* like strncmp(word, key, len), both folded */
static int
word_compare(int word, const char *key, int len)
{
        const char *w = search_word(word);

        for (int i = 0; i < len; i++) {
                const int d = fold(w[i]) - fold(key[i]);

                if (d != 0) {
                        return d;       /* the end of the word folds to 0, so it never runs past it */
                }
        }
        return 0;
}

static int
word_lower_bound(const char *key, int len)
{
        int lo = 0, hi = WORD_COUNT;

        while (lo < hi) {
                const int mid = (lo + hi) / 2;

                if (word_compare(mid, key, len) < 0) {
                        lo = mid + 1;
                } else {
                        hi = mid;
                }
        }
        return lo;
}

int
search_find(const char *word, int len)
{
        const int w = word_lower_bound(word, len);

        return len > 0 && w < WORD_COUNT && word_compare(w, word, len) == 0 && search_word(w)[len] == '\0' ? w : -1;
}

int
search_suggest(const char *prefix, int len, uint16_t *out, int max)
{
        int n = 0;

        if (len == 0) {
                return 0;
        }
        for (int w = word_lower_bound(prefix, len); w < WORD_COUNT && word_compare(w, prefix, len) == 0; w++) {
                const int c = search_word_count(w);
                int i = n;

                if (n == max && c <= search_word_count(out[n - 1])) {
                        continue;
                }
                if (n < max) {
                        n++;
                } else {
                        i = n - 1;
                }
                for (; i > 0 && search_word_count(out[i - 1]) < c; i--) {
                        out[i] = out[i - 1];
                }
                out[i] = w;
        }
        return n;
}

int
search_run(const char *query, const uint16_t **out)
{
        uint16_t *const found = (uint16_t *)LW_RESULTS;
        int n = -1;

        *out = found;
        while (*query != '\0') {
                int len = 0;

                while (query[len] != '\0' && query[len] != ' ') {
                        len++;
                }
                if (len > 0) {
                        const int w = search_find(query, len);

                        if (w < 0) {
                                return 0;
                        }

                        const uint32_t at = WORD_ENTRY(w)[1];
                        const uint8_t *p = bytes_read(F_WORDS_BIN, at, WORD_ENTRY(w + 1)[1] - at, (void *)LW_POSTINGS);

                        if (p == NULL) {
                                return -1;
                        }

                        /* walk the word's verses; keep them all (first word) or only the ones already found */
                        int verse = -1, kept = 0, old = 0;

                        for (int i = search_word_count(w); i > 0; i--) {
                                int gap = 0, shift = 0;

                                do {
                                        gap |= (*p & 0x7F) << shift;
                                        shift += 7;
                                } while (*p++ & 0x80);
                                verse += gap;
                                if (n >= 0) {
                                        while (old < n && found[old] < verse) {
                                                old++;
                                        }
                                        if (old == n) {
                                                break;
                                        }
                                        if (found[old] != verse) {
                                                continue;
                                        }
                                }
                                found[kept++] = verse;
                        }
                        n = kept;
                }
                query += len;
                while (*query == ' ') {
                        query++;
                }
        }
        return n < 0 ? 0 : n;
}

/* ---- start ---- */

bool
data_picture(int pic, uint8_t *to)
{
        return sectors_read(F_PICS, pic * PIC_SECTORS, PIC_SECTORS, to);
}

static bool
whole_read(file_t f, uint32_t to)
{
        return sectors_read(f, 0, (_files[f].size + SECTOR - 1) / SECTOR, (void *)to);
}

bool
data_init(void)
{
        cdfs_filelist_t list;
        cdfs_filelist_entry_t *const entries = cdfs_entries_alloc(-1);

        for (int t = 0; t < READ_TRIES && cd_block_init() != 0; t++) {
        }
        cdfs_config_default_set();
        cdfs_filelist_init(&list, entries, -1);
        cdfs_filelist_root_read(&list);
        for (uint32_t i = 0; i < list.entries_count; i++) {
                for (int f = 0; f < F_COUNT; f++) {
                        if (strncmp(list.entries[i].name, _file_names[f], strlen(_file_names[f])) == 0) {
                                _files[f].fad = list.entries[i].starting_fad;
                                _files[f].size = list.entries[i].size;
                        }
                }
        }
        cdfs_entries_free(entries);
        for (int f = 0; f < F_COUNT; f++) {
                if (_files[f].size == 0) {
                        return false;
                }
        }
        if (_files[F_BIBLE_IDX].size > LW_WORDS - LW_BIBLE || _files[F_WORDS_IDX].size > LW_BUP - LW_WORDS ||
            !whole_read(F_BIBLE_IDX, LW_BIBLE) || !whole_read(F_WORDS_IDX, LW_WORDS)) {
                return false;
        }
        if (memcmp(IDX, "BIB1", 4) != 0 || le16(IDX + 6) != BOOKS || memcmp((void *)LW_WORDS, "WRD1", 4) != 0) {
                return false;
        }
        _chapters = le32(IDX + 8);
        _verses = le32(IDX + 12);
        _idx_verses = IDX_CHAPTERS + _chapters * 8;
        _word_verses = (const uint16_t *)WORD_ENTRY(WORD_COUNT + 1);
        _word_text = (const char *)WORDS + ((12 + (WORD_COUNT + 1) * 8 + WORD_COUNT * 2 + 3) & ~3);
        return true;
}
