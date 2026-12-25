#include <limits.h>
#include <stdbool.h>
#include <stdio.h>

extern int add_global(int x);
extern int pre_incr_global(void);
extern int post_incr_global(void);
extern int pre_decr_global(void);
extern int post_decr_global(void);
extern int get_global(void);

int main(void) {
    _Bool ok = true;

    if (get_global() != 4) {
        printf("4\n");
        ok = false;
    }
    if (pre_incr_global() != 5) {
        printf("5\n");
        ok = false;
    }
    if (get_global() != 5) {
        printf("[2] 5\n");
        ok = false;
    }
    if (pre_incr_global() != 6) {
        printf("6\n");
        ok = false;
    }
    if (get_global() != 6) {
        printf("[2] 6\n");
        ok = false;
    }
    if (post_incr_global() != 6) {
        printf("[3] 6\n");
        ok = false;
    }
    if (get_global() != 7) {
        printf("[3] 7\n");
        ok = false;
    }
    if (add_global(3) != 10) {
        printf("10\n");
        ok = false;
    }
    if (add_global(-6) != 4) {
        printf("[2] 4\n");
        ok = false;
    }

    if (get_global() != 4) {
        printf("[3] 4\n");
        ok = false;
    }
    if (pre_decr_global() != 3) {
        printf("3\n");
        ok = false;
    }
    if (get_global() != 3) {
        printf("[2] 3\n");
        ok = false;
    }
    if (pre_decr_global() != 2) {
        printf("2\n");
        ok = false;
    }
    if (get_global() != 2) {
        printf("[2] 2\n");
        ok = false;
    }
    if (post_decr_global() != 2) {
        printf("[3] 2\n");
        ok = false;
    }
    if (get_global() != 1) {
        printf("1\n");
        ok = false;
    }

    return !ok;
}
