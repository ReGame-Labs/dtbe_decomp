#ifndef DTBE_SYSTEM_LOAD_EXEC_H
#define DTBE_SYSTEM_LOAD_EXEC_H

/* Running another executable from the CD-ROM. */

#include "common.h"

EXTERN_C_BEGIN

/* runExecutable's path format and log */
extern const char STR_EXEC_PATH_FORMAT[];
extern const char STR_LOAD_EXEC_LOG[];

void runExecutable(char *path);

EXTERN_C_END

#endif /* DTBE_SYSTEM_LOAD_EXEC_H */
