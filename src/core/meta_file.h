/* PSP side of the meta progression (R37): one small file next to the EBOOT, read once at boot
 * and written in one open-write-close when a run ends (a Memory Stick open costs 15-18 ms, so
 * only on the death / results screen, never in the fight). Missing or corrupt = fresh state. */
#ifndef CORE_META_FILE_H
#define CORE_META_FILE_H
#include "run/meta.h"
#define META_FILE_PATH "meta.sav"   /* relative: next to the EBOOT (main.c changes directory) */
int meta_file_load(MetaState *m);         /* 1 = a valid save was read, 0 = fresh state */
int meta_file_save(const MetaState *m);   /* bytes written, or < 0 on error */
#endif
