/* B23 polish: the UI language is English. Names and descriptions the vendor screens show (implants,
 * upgrades, weapon mods, curses, the clinic's and black market's own rows) are plain ASCII and
 * carry no German words, umlauts or their ae/oe/ue spellings. */
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "test.h"
#include "game/game.h"

/* German words the old texts used, matched as whole words (case ignored) */
static const char *const k_words[] = {
    "und", "oder", "je", "statt", "mit", "fuer", "aber", "mehr", "weniger", "immer", "dort", "im", "der", "die",
    "das", "eine", "einmal", "pro", "nichts", "zufall", "volle", "schaden", "schuss", "klinge", "kugel",
    "panzerung", "welt", "verbrauch", "verbraucht", "langsam", "langsamer", "schneller", "zeigt", "treffer",
    "kritisch", "krit", "tempo", "fehlt", "zahlt", "ersetzt", "waffe", "schrot", "kurze", "distanz",
    "besuch", "mindestens", "optik", "koerper", "nerven", "arme",
};
/* umlaut spellings, matched anywhere in a word (case ignored) */
static const char *const k_parts[] = {
    "laedt", "laenger", "kuerzer", "faehig", "zurueck", "hinterlaesst", "kuehl", "kapazitaet", "haendler",
    "fuer", "koerper", "schwer", "haltung", "schliff", "wucht", "spitz", "blut", "brecher", "spur",
    "ernte", "trommel", "spiegel", "notfall", "ausbau", "pumpe", "adrenalin-", "-kern", "-arme",
};

static int word_eq(const char *w, int n, const char *k) {
    if ((int)strlen(k) != n) return 0;
    for (int i = 0; i < n; i++) if (tolower((unsigned char)w[i]) != k[i]) return 0;
    return 1;
}

static int contains_ci(const char *s, const char *k) {
    size_t n = strlen(k);
    for (; *s; s++) {
        size_t i = 0;
        while (i < n && s[i] && tolower((unsigned char)s[i]) == k[i]) i++;
        if (i == n) return 1;
    }
    return 0;
}

/* 1 = the text is English as far as this check can tell; prints why not */
static int english(const char *s) {
    if (!s) return 1;
    for (const char *p = s; *p; p++)
        if ((unsigned char)*p > 126 || (unsigned char)*p < 32) { printf("  not ASCII: \"%s\"\n", s); return 0; }
    for (unsigned k = 0; k < sizeof(k_parts) / sizeof(k_parts[0]); k++)
        if (contains_ci(s, k_parts[k])) { printf("  German (%s): \"%s\"\n", k_parts[k], s); return 0; }
    for (const char *p = s; *p;) {
        while (*p && !isalpha((unsigned char)*p)) p++;
        const char *w = p;
        while (*p && isalpha((unsigned char)*p)) p++;
        for (unsigned k = 0; p > w && k < sizeof(k_words) / sizeof(k_words[0]); k++)
            if (word_eq(w, (int)(p - w), k_words[k])) { printf("  German (%s): \"%s\"\n", k_words[k], s); return 0; }
    }
    return 1;
}

TEST(ui_english_check_catches_german) {
    EXPECT(!english("Schwachstellen-Optik"));
    EXPECT(!english("RAM laedt 50 % schneller"));
    EXPECT(!english("Daten-Optik"));
    EXPECT(!english("Kapazit\xc3\xa4t"));
    EXPECT(english("Reflex Tuner"));
    EXPECT(english("Parried bullets fly back"));
}

TEST(ui_cyberware_and_vendor_names_are_english) {
    for (int i = 0; i < IMP_COUNT; i++) { EXPECT(english(g_implants[i].name)); EXPECT(english(g_implants[i].desc)); }
    for (int i = 0; i < UP_COUNT; i++) { EXPECT(english(g_upgrades[i].name)); EXPECT(english(g_upgrades[i].desc)); }
    for (int i = 0; i < WM_COUNT; i++) { EXPECT(english(g_wmods[i].name)); EXPECT(english(g_wmods[i].desc)); }
    for (int i = 0; i < CU_COUNT; i++) { EXPECT(english(g_curses[i].name)); EXPECT(english(g_curses[i].desc)); }
    static const VendorRow k_rows[] = { { VR_HEAL, 0 }, { VR_CAPACITY, 0 }, { VR_BOX, 0 },
                                        { VR_WEAPON, 0 }, { VR_WEAPON, 1 }, { VR_WEAPON, 2 }, { VR_WEAPON, 3 } };
    for (unsigned k = 0; k < sizeof(k_rows) / sizeof(k_rows[0]); k++) {
        EXPECT(english(pf_vendor_row_name(k_rows[k])));
        EXPECT(english(pf_vendor_row_desc(k_rows[k])));
    }
}
