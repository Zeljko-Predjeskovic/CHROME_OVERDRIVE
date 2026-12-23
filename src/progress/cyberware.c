/* Cyberware: 3 slots, capacity, 6 implants (docs/PROGRESSION_SPEC.md R14-R17). Pure C.
 * Effects are applied in progress_mods(). */
#include "progress/progress.h"

const ImplantDef g_implants[IMP_COUNT] = {
    [IMP_WEAKSPOT_OPTIK] = {"Schwachstellen-Optik", "Zeigt Schwachstellen (Treffer dort immer kritisch), +10 % Krit", SLOT_OPTIK,   3, 140},
    [IMP_DATA_OPTIK]     = {"Daten-Optik",          "+4 max. RAM, RAM laedt 50 % schneller",                         SLOT_OPTIK,   3, 120},
    [IMP_SCYTHE_ARMS]    = {"Scythe-Arme",          "Armklingen als Faehigkeit, +15 % Haltungsschaden",              SLOT_KOERPER, 5, 200},
    [IMP_SUBDERMAL]      = {"Subdermal-Panzerung",  "+20 Panzerung, +10 max. HP, 5 % langsamer",                     SLOT_KOERPER, 4, 160},
    [IMP_OD_PHANTOM]     = {"Overdrive-Kern Phantom", "Welt im Overdrive 0,15 statt 0,25; Verbrauch +25 %",         SLOT_NERVEN,  6, 220},
    [IMP_REFLEX_TUNER]   = {"Reflex-Tuner",         "Parier-Fenster je 1 Frame laenger",                             SLOT_NERVEN,  4, 160},
};

int progress_capacity_used(const Progress *p) {
    int used = 0;
    for (int s = 0; s < SLOT_COUNT; s++)
        if (p->installed[s] >= 0 && p->installed[s] < IMP_COUNT) used += g_implants[p->installed[s]].cost;
    return used;
}

CwResult progress_install(Progress *p, ImplantId id) {
    if ((int)id < 0 || id >= IMP_COUNT) return CW_BAD_ID;
    if (!(p->implants_owned & (1u << id))) return CW_NOT_OWNED;
    CyberSlot s = g_implants[id].slot;
    if (p->installed[s] != IMP_NONE) return CW_SLOT_TAKEN;   /* remove first: no silent swap */
    if (progress_capacity_used(p) + g_implants[id].cost > progress_capacity(p)) return CW_NO_CAPACITY;   /* B21: + clinic */
    p->installed[s] = (int8_t)id;
    return CW_OK;
}

CwResult progress_remove(Progress *p, CyberSlot slot) {
    if ((int)slot < 0 || slot >= SLOT_COUNT) return CW_BAD_ID;
    if (p->installed[slot] == IMP_NONE) return CW_EMPTY;
    p->installed[slot] = IMP_NONE;   /* stays in implants_owned */
    return CW_OK;
}

int progress_has_implant(const Progress *p, ImplantId id) {
    if ((int)id < 0 || id >= IMP_COUNT) return 0;
    return p->installed[g_implants[id].slot] == (int8_t)id;
}
