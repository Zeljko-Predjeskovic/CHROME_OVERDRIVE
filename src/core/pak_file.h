/* PSP side of chrome.pak (B18): read once at boot, next to the EBOOT, in ONE open-read-close
 * (a Memory Stick open costs 15-18 ms). The buffer is allocated once and kept for the whole run:
 * the textures and CLUTs the GE reads stay in it. Missing or corrupt = graybox, never a crash. */
#ifndef CORE_PAK_FILE_H
#define CORE_PAK_FILE_H
#include "core/pak.h"
#define PAK_FILE_PATH "chrome.pak"          /* relative: main.c changes to the EBOOT's folder */
#define PAK_FILE_MAX  (16u * 1024 * 1024)   /* refuse anything bigger than this */
#define PAK_ERR_OPEN  (-100)
#define PAK_ERR_NOMEM (-101)
#define PAK_ERR_READ  (-102)
/* PAK_OK and *p filled, or an error (the buffer is freed then); *bytes = file size */
int pak_file_load(Pak *p, uint32_t *bytes);
#endif
