int global_val = 4;

int add_global(int x) { return global_val += x; }
int pre_incr_global(void) { return ++global_val; }
int post_incr_global(void) { return global_val++; }
int pre_decr_global(void) { return --global_val; }
int post_decr_global(void) { return global_val--; }
int get_global(void) { return global_val; }
