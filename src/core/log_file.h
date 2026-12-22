/* PSP side of the RAM log: write the whole buffer to the Memory Stick in one
 * open-write-close (a Memory Stick open costs 15-18 ms, so never per frame). */
#ifndef CORE_LOG_FILE_H
#define CORE_LOG_FILE_H
#define LOG_FILE_PATH "log.txt"   /* relative: next to the EBOOT (main.c changes directory) */
int log_save_file(void);          /* bytes written, or < 0 on error */
#endif
