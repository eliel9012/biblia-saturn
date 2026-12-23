/* Last position and bookmarks in the console's backup RAM, through the BIOS library. One 92-byte file. Nothing here
 * stops the reading: without backup RAM, or with it full or not formatted, the marks just last until power off. */
#include <string.h>

#include "app.h"

#define SAVE_NAME "BIBLIA_ACF1"

save_t save;

static bool _ready;
static bup_devices_t _devices;

static void
save_reset(void)
{
        (void)memset(&save, 0, sizeof(save));
        (void)memcpy(save.magic, "BIBS", 4);
        save.version = 1;
        save.last = VERSE_NONE;
}

void
save_init(void)
{
        bup_stat_t st;
        bup_directory_t dir;

        save_reset();
        bup_init((bup_t *)LW_BUP, &_devices);
        if ((int)_devices.internal.device < 0 ||
            bup_status(BUP_DEVICE_INTERNAL, sizeof(save), &st) != BUP_OK) {
                return;                 /* never format it: other games' saves are not ours to lose */
        }
        _ready = true;
        if (bup_dir(BUP_DEVICE_INTERNAL, SAVE_NAME, 1, &dir) < 1 || dir.data_size != sizeof(save)) {
                return;
        }

        const uint16_t verses = bible_verse_id(BOOKS - 1, bible_chapters(BOOKS - 1) - 1, 0) +
            bible_verses(BOOKS - 1, bible_chapters(BOOKS - 1) - 1);
        bool good = bup_read(BUP_DEVICE_INTERNAL, SAVE_NAME, &save) == BUP_OK && memcmp(save.magic, "BIBS", 4) == 0 &&
            save.version == 1 && save.count <= MARKS_MAX && (save.last == VERSE_NONE || save.last < verses);

        for (int i = 0; good && i < save.count; i++) {
                good = save.marks[i] < verses && (i == 0 || save.marks[i] > save.marks[i - 1]);
        }
        if (!good) {
                save_reset();
        }
}

save_status_t
save_write(void)
{
        bup_stat_t st;
        bup_directory_t dir;

        if (!_ready) {
                return SAVE_NONE;
        }
        if (bup_dir(BUP_DEVICE_INTERNAL, SAVE_NAME, 1, &dir) < 1 &&
            (bup_status(BUP_DEVICE_INTERNAL, sizeof(save), &st) != BUP_OK || st.data_num < 1)) {
                return SAVE_FULL;
        }
        (void)memset(&dir, 0, sizeof(dir));
        (void)strcpy(dir.filename, SAVE_NAME);
        (void)strcpy(dir.comment, "BIBLIA");
        dir.language = BUP_LANG_ENGLISH;
        dir.data_size = sizeof(save);
        return bup_write(BUP_DEVICE_INTERNAL, &dir, &save, BUP_WRITE_MODE_OVERWRITE) == BUP_OK ? SAVE_OK : SAVE_FULL;
}

int
save_mark_find(uint16_t id)
{
        for (int i = 0; i < save.count; i++) {
                if (save.marks[i] == id) {
                        return i;
                }
        }
        return -1;
}

bool
save_mark_toggle(uint16_t id)
{
        int i = save_mark_find(id);

        if (i >= 0) {
                save.count--;
                (void)memmove(&save.marks[i], &save.marks[i + 1], (save.count - i) * sizeof(save.marks[0]));
                save.marks[save.count] = 0;
                return true;
        }
        if (save.count >= MARKS_MAX) {
                return false;
        }
        for (i = save.count++; i > 0 && save.marks[i - 1] > id; i--) {
                save.marks[i] = save.marks[i - 1];
        }
        save.marks[i] = id;
        return true;
}
