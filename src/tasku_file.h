#ifndef TASKU_FILE_H
#define TASKU_FILE_H

#include <stddef.h>

/* A file that has been read into a buffer in memory. */
struct tacc_file {
    /* The name of the file. */
    char *name;
    /* The length of the data in the file. */
    size_t len;
    /* A buffer containing the data rea dfrom the file. */
    char *src;
};

typedef struct tacc_file tacc_file_s;
typedef struct tacc_file *tacc_file_p;

/* Open a file in text mode and read its contents. */
tacc_file_p tacc_open(char *name);

#endif
