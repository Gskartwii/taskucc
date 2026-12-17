#ifndef TACC_DYNARRAY_H
#define TACC_DYNARRAY_H

#include <stddef.h>

/* A dynamically-resizable array. */
struct tacc_dynarray {
    /* Buffer containing the array contents. */
    void *buffer;

    /* Capacity currently allocated, as count of elements. */
    size_t cap;
    /* Length currently occupied, as count of elements. */
    size_t len;
    /* Size of one element in bytes. */
    size_t element_size;
};

struct tacc_dynarray *tacc_dynarray_new(size_t element_size);

/* Initialize a dynamic array. */
void tacc_dynarray_init(struct tacc_dynarray *array, size_t element_size);
/*
 * Get pointer to array element as given by index. Assert the index is in
 * bounds.
 */
void *tacc_dynarray_get(struct tacc_dynarray *array, size_t index);
/* Push an element to the end of the array, growing it as needed. */
void tacc_dynarray_push(struct tacc_dynarray *array, void *elem);
/* Remove an element from the end of the array. */
void tacc_dynarray_pop(struct tacc_dynarray *array, void *out);
/* Get the length currently occupied in the array. */
size_t tacc_dynarray_len(struct tacc_dynarray *array);
void tacc_dynarray_free(struct tacc_dynarray *array);
/* Reset the array to length 0. */
void tacc_dynarray_reset(struct tacc_dynarray *array);

#define DECL_DYNARRAY_OVER(arr_type,                                          \
                           elem_wrapper_type,                                 \
                           elem_type,                                         \
                           new_func,                                          \
                           init_func,                                         \
                           get_func,                                          \
                           push_func,                                         \
                           pop_func,                                          \
                           len_func,                                          \
                           free_func)                                         \
    struct elem_wrapper_type {                                                \
        elem_type content;                                                    \
    };                                                                        \
    struct arr_type {                                                         \
        struct tacc_dynarray *list;                                           \
    };                                                                        \
    struct arr_type *new_func(void);                                          \
    void init_func(struct arr_type *array);                                   \
    struct elem_wrapper_type *get_func(struct arr_type *array, size_t index); \
    void push_func(struct arr_type *array, elem_type content);                \
    elem_type pop_func(struct arr_type *array);                               \
    size_t len_func(struct arr_type *array);                                  \
    void free_func(struct arr_type *array);

#define MK_DYNARRAY_OVER(arr_type,                                             \
                         elem_wrapper_type,                                    \
                         elem_type,                                            \
                         new_func,                                             \
                         init_func,                                            \
                         get_func,                                             \
                         push_func,                                            \
                         pop_func,                                             \
                         len_func,                                             \
                         deinit_func,                                          \
                         free_func)                                            \
    struct arr_type *new_func(void) {                                          \
        struct arr_type *list;                                                 \
                                                                               \
        list = tacc_malloc(sizeof(struct arr_type));                           \
        list->list = tacc_dynarray_new(sizeof(struct elem_wrapper_type));      \
                                                                               \
        return list;                                                           \
    }                                                                          \
    void init_func(struct arr_type *array) {                                   \
        array->list = tacc_dynarray_new(sizeof(struct elem_wrapper_type));     \
    }                                                                          \
    struct elem_wrapper_type *get_func(struct arr_type *array, size_t index) { \
        return tacc_dynarray_get(array->list, index);                          \
    }                                                                          \
    void push_func(struct arr_type *array, elem_type content) {                \
        struct elem_wrapper_type wrapper;                                      \
        wrapper.content = content;                                             \
        tacc_dynarray_push(array->list, &wrapper);                             \
    }                                                                          \
    elem_type pop_func(struct arr_type *array) {                               \
        struct elem_wrapper_type wrapper;                                      \
        tacc_dynarray_pop(array->list, &wrapper);                              \
        return wrapper.content;                                                \
    }                                                                          \
    size_t len_func(struct arr_type *array) {                                  \
        return tacc_dynarray_len(array->list);                                 \
    }                                                                          \
    void free_func(struct arr_type *array) {                                   \
        if (deinit_func != NULL) {                                             \
            while (len_func(array) > 0) {                                      \
                deinit_func(pop_func(array));                                  \
            }                                                                  \
        }                                                                      \
        tacc_dynarray_free(array->list);                                       \
    }

#endif
