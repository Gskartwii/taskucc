#ifndef TACC_FILE_ITER_H
#define TACC_FILE_ITER_H

#include "tasku_file.h"
#include "util.h"

/*
 * Iterator over the characters of a string, with some utility functionality for
 * parsing C and assembly.
 */
struct tacc_file_iter {
    /* The start of the entire string. Must be freeable. */
    char *orig;
    /* Pointer to the current iterator location within the string. Borrowed. */
    char *src;
    /* Pointer to the current NULL terminator of the string. Borrowed. */
    char *end;
    /*
     * File name associated with this string, or NULL if the string does not
     * represent the full contents of any file.
     */
    char *filename;
    /* If true, the previous character was a newline. */
    tacc_bool is_bol;
    /*
     * If true, the previous character was white space (or a comment) or
     * no characters have been consumed yet.
     */
    tacc_bool is_ws;
    /*
     * If true: when the iterator encounters a backslash immediately followed by
     * a new line character, backslash and the new line character are skipped
     * silently. If false, such characters are produced from the API as normal.
     */
    tacc_bool permit_splice;
    /*
     * If true, an '@' symbol is considered to start a comment until the end of
     * the line, for the purposes of eating whitespace. If false, the '@' symbol
     * is not special.
     */
    tacc_bool at_comments;
    /*
     * If true, a '#' symbol is considered to start a comment until the end of
     * the line, for the purposes of eating whitespace. If false, the '#' symbol
     * is not special.
     */
    tacc_bool hash_comments;
    /*
     * If true, a '#' symbol is considered to start a comment when it appears
     * as the first non-whitespace character on a line, for the purposes of
     * eating whitespace. If false, a '#' at the beginning of a line is not
     * considered special, even if hash_comments is true.
     */
    tacc_bool hash_comments_bol;
    /*
     * If true, two '/' symbols are considered to start a comment when they
     * appears back-to-back, for the purposes of eating whitespace. If false,
     * such a pair of symbols is not special.
     */
    tacc_bool slash_2_comments;

    /*
     * 1-based line counter, incremented whenever a newline character is
     * consumed.
     */
    int line;
};

/* Create a new string iterator from the contents of a file. */
struct tacc_file_iter *tacc_file_iter_new_file(struct tacc_file *file);
/*
 * Create a new string iterator from a string, taking ownership of the string.
 */
struct tacc_file_iter *tacc_file_iter_new_str(char *start, char *end);
/*
 * Consume the next character, returning that character. Splices are skipped
 * first, but plain white space is not skipped.
 */
char tacc_file_iter_consume_ch(struct tacc_file_iter *iter);
/*
 * If the next character equals `accept`, consume it and return true. Otherwise
 * return false.
 */
tacc_bool tacc_file_iter_accept_ch(struct tacc_file_iter *iter, char accept);
/*
 * Return the next character without consuming it. Splices may be skipped,
 * consuming them.
 */
char tacc_file_iter_peek_ch(struct tacc_file_iter *iter);
/* If src == end, return true. Splices may be skipped first, consuming them. */
tacc_bool tacc_file_iter_is_eof(struct tacc_file_iter *iter);
void tacc_file_iter_free(struct tacc_file_iter *iter);
/*
 * Consume all white space starting at the next character. The classes of white
 * space consumed here are configured by the flags on the struct.
 */
void tacc_file_iter_eat_ws_no_newlines(struct tacc_file_iter *iter);

#endif
