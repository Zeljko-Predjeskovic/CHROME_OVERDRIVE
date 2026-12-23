/* PSP side of the meta progression (R37; B21: H16-H20 in docs/HUB_SPEC.md): the save files next
 * to the EBOOT, read once at boot and written when a run / infiltration ends and after every
 * purchase in the hideout (a Memory Stick open costs 15-18 ms, so never in the fight). The order
 * of the writes (temp file, read back, backup, rename) is run/meta_store.c; here only sceIo. */
#ifndef CORE_META_FILE_H
#define CORE_META_FILE_H
#include "run/meta.h"
#include "run/meta_store.h"
#define META_FILE_PATH META_SAV
/* the EBOOT's folder ("ms0:/PSP/GAME/CHROME"): the files get full paths (rename needs them);
 * without it the names stay relative (main.c changes directory) */
void meta_file_set_dir(const char *dir);
/* META_FROM_* of meta_store.h; *migrated = 1 for a version 1 save */
int  meta_file_load(MetaState *m, int *migrated);
int  meta_file_save(const MetaState *m);   /* bytes written, or < 0 on error */
#endif
