#ifndef TASKU_PP_H
#define TASKU_PP_H

#include "dynarray.h"
#include "dynhash.h"
#include "dynstring.h"
#include "string_list.h"
#include "util.h"

/* Kind of preprocessing token. */
enum pp_tok_kind {
    /* A preprocessor directive, that is, a line starting with '#'. */
    TOK_DIRECTIVE,
    /* A single '#' character. */
    TOK_SHARP,
    /* A '##' token. */
    TOK_SHARP_2,
    /* A character constant token. */
    TOK_CHAR,
    /* A wide character constant token. */
    TOK_WCHAR,
    /* A string literal token. */
    TOK_STRING,
    /* A preprocessing number token. */
    TOK_PPNUM,
    /* A plain identifier. */
    TOK_IDENT,
    /* A pseudo-token representing the end of the file. */
    TOK_EOF,
    /* An unrecognized token, indicating a bug in the tokenizer. */
    TOK_UNRECOGNIZED,
    /* A '[' token (misnamed). */
    TOK_LBRACE,
    /* A ']' token (misnamed). */
    TOK_RBRACE,
    /* A '(' token. */
    TOK_LPAREN,
    /* A ')' token. */
    TOK_RPAREN,
    /* A '{' token (misnamed). */
    TOK_LBRACKET,
    /* A '}' token (misnamed). */
    TOK_RBRACKET,
    /* A single '.' token. */
    TOK_DOT,
    /* A '...' token. */
    TOK_DOT_3,
    /* A single '-' token. */
    TOK_MINUS,
    /* An '->' token. */
    TOK_ARROW,
    /* A '--' token. */
    TOK_MINUS_2,
    /* A '-=' token. */
    TOK_MINUS_EQ,
    /* A single '&' token. */
    TOK_AMPERSAND,
    /* A '&&' token. */
    TOK_AMPERSAND_2,
    /* A '&=' token. */
    TOK_AMPERSAND_EQ,
    /* An '*' token. */
    TOK_ASTERISK,
    /* An '*=' token. */
    TOK_ASTERISK_EQ,
    /* A single '+' token. */
    TOK_PLUS,
    /* A '++' token. */
    TOK_PLUS_2,
    /* A '+=' token. */
    TOK_PLUS_EQ,
    /* A '~' token. */
    TOK_TILDE,
    /* A '!' token. */
    TOK_EXCLAMATION,
    /* A '!=' token. */
    TOK_EXCLAMATION_EQ,
    /* A '^' token. */
    TOK_CIRCUMFLEX,
    /* A '^=' token. */
    TOK_CIRCUMFLEX_EQ,
    /* A single '|' token. */
    TOK_PIPE,
    /* A '|=' token. */
    TOK_PIPE_EQ,
    /* A '||' token. */
    TOK_PIPE_2,
    /* A '/' token. */
    TOK_SLASH,
    /* A '/=' token. */
    TOK_SLASH_EQ,
    /* A '%' token. */
    TOK_PERCENT,
    /* A '%=' token. */
    TOK_PERCENT_EQ,
    /* A single '<' token. */
    TOK_LT,
    /* A '<=' token. */
    TOK_LT_EQ,
    /* A '<<=' token. */
    TOK_LT_2_EQ,
    /* A '<<' token. */
    TOK_LT_2,
    /* A '>' token. */
    TOK_GT,
    /* A '>=' token. */
    TOK_GT_EQ,
    /* A '>>=' token. */
    TOK_GT_2_EQ,
    /* A '>>' token. */
    TOK_GT_2,
    /* A single '=' token. */
    TOK_EQ,
    /* A '==' token. */
    TOK_EQ_2,
    /* A '?' token. */
    TOK_QUESTION,
    /* A ':' token. */
    TOK_COLON,
    /* A ';' token. */
    TOK_SEMICOLON,
    /* A ',' token. */
    TOK_COMMA,
    /* A token that is not ordinarily part of C. */
    TOK_OTHER,

    /* A <>-bracketed path in an #include directive. */
    TOK_INCDIR_ANGLE,
    /* A string-like path in an #include directive. */
    TOK_INCDIR_STRING,

    /* A pseudo-token to mark the end of a macro's expansion. */
    TOK_FAKE_END_OF_MACRO,
    /*
     * A pseudo-token to mark an empty expansion of a macro's parameter (a
     * placemarker).
     */
    TOK_FAKE_PMARK,
    /* A pseudo-token to contain white space for -E output. */
    TOK_FAKE_TRIVIA
};

/* Kind of an identifier token. */
enum pp_ident_kind {
    /* An ordinary identifier with no special meaning. */
    ID_OTHER,

    /* `__asm__` or `__asm` */
    ID_ASM,
    /* `__attribute__` or `__attribute` */
    ID_ATTRIBUTE,
    /* `auto` */
    ID_AUTO,
    /* `break` */
    ID_BREAK,
    /* `case` */
    ID_CASE,
    /* `char` */
    ID_CHAR,
    /* `const` */
    ID_CONST,
    /* `continue` */
    ID_CONTINUE,
    /* `default` */
    ID_DEFAULT,
    /* `do` */
    ID_DO,
    /* `double` */
    ID_DOUBLE,
    /* `enum` */
    ID_ENUM,
    /* `extern` */
    ID_EXTERN,
    /* `float` */
    ID_FLOAT,
    /* `for` */
    ID_FOR,
    /* `goto` */
    ID_GOTO,
    /* `inline` */
    ID_INLINE,
    /* `int` */
    ID_INT,
    /* `long` */
    ID_LONG,
    /* `register` */
    ID_REGISTER,
    /* `restrict` */
    ID_RESTRICT,
    /* `return` */
    ID_RETURN,
    /* `short` */
    ID_SHORT,
    /* `signed` */
    ID_SIGNED,
    /* `sizeof` */
    ID_SIZEOF,
    /* `static` */
    ID_STATIC,
    /* `struct` */
    ID_STRUCT,
    /* `switch` */
    ID_SWITCH,
    /* `typedef` */
    ID_TYPEDEF,
    /* `union` */
    ID_UNION,
    /* `unsigned` */
    ID_UNSIGNED,
    /* `void` */
    ID_VOID,
    /* `volatile` */
    ID_VOLATILE,
    /* `while` */
    ID_WHILE,
    /* `_Bool` */
    ID__BOOL,
    /* `_Complex` */
    ID__COMPLEX,
    /* `_Imaginary` */
    ID__IMAGINARY,

    /* `if` */
    ID_IF,

    /* `else` */
    ID_ELSE
};

/* Preprocessor token. */
struct pp_tok {
    /* The kind of token. */
    enum pp_tok_kind kind;
    /* If the token is an identifier, the kind of identifier. */
    enum pp_ident_kind ident_kind;
    /*
     * If the token is not completely described by the other two fields, this
     * contains the token stringified.
     *
     * This is the case of ID_OTHER, TOK_PPNUM, TOK_CHAR, TOK_WCHAR, TOK_STRING,
     * TOK_INCDIR_ANGLE, TOK_INCDIR_STRING, TOK_FAKE_TRIVIA and TOK_DIRECTIVE.
     *
     * For TOK_FAKE_END_OF_MACRO, this instead contains the name of the macro
     * whose expansion ends.
     */
    struct tacc_string *str;

    /* If true, the token was preceded by white space in the source file. */
    tacc_bool preceded_by_ws;
    /*
     * If true, the token was the first non-fake token on its logical source
     * line. That is, a token immediately following a line splice does not get
     * this flag set.
     */
    tacc_bool preceded_by_bol;
    /*
     * If true, the token is final and should not see further macro expansion,
     * even if it is a macro name.
     */
    tacc_bool is_final;
};
/* Get the debugging name of the token. */
char *tacc_pp_to_string(struct pp_tok *tok);
struct pp_tok *tacc_pp_tok_new(void);
void tacc_pp_tok_init(struct pp_tok *tok);
void tacc_pp_tok_free(struct pp_tok *tok);
/* Create a deep copy of a token. */
struct pp_tok *tacc_pp_tok_clone(struct pp_tok *tok);
/*
 * Get a borrowed string containing a string representation of the token,
 * suitable for e.g. -E output or token pasting.
 */
char *tacc_pp_tok_content(struct pp_tok *tok);

/* Preprocessor macro definition. */
struct tacc_macro_def {
    /* The name of the preprocessor macro. */
    struct tacc_string *name;

    /* The tokens in the replacement list of the macro. */
    struct tacc_token_list *replacement_list;
    /* If true, the macro is function-like; otherwise, it is object-like. */
    tacc_bool is_function_like;
    /*
     * If true, the function-like macro takes a variadic number of parameters.
     */
    tacc_bool is_va;
    /* If true, the macro has been undefined. */
    tacc_bool is_tombstone;

    /* For a function-like macro, the names of its parameters. */
    struct tacc_string_list *params;

    /*
     * If true, the preprocessor is currently expanding this macro. That is, the
     * token stack contains tokens that originated from this macro's replacement
     * list.
     */
    tacc_bool is_replacing;
};

/* Place to look for files while processing #include. */
struct tacc_include_place {
    /* The filesystem path name. */
    struct tacc_string *path;
    /*
     * If false, do not search this place while processing #include <...>. If
     * true, search this place while processing either kind of #include
     * directive.
     */
    tacc_bool for_angle;
};

DECL_DYNARRAY_OVER(tacc_token_list,
                   tacc_token_list_entry,
                   struct pp_tok *,
                   tacc_token_list_new,
                   tacc_token_list_init,
                   tacc_token_list_get,
                   tacc_token_list_push,
                   tacc_token_list_pop,
                   tacc_token_list_len,
                   tacc_token_list_free)

DECL_DYNARRAY_OVER(tacc_include_place_list,
                   tacc_include_place_list_entry,
                   struct tacc_include_place *,
                   tacc_include_place_list_new,
                   tacc_include_place_list_init,
                   tacc_include_place_list_get,
                   tacc_include_place_list_push,
                   tacc_include_place_list_pop,
                   tacc_include_place_list_len,
                   tacc_include_place_list_free)

DECL_DYNHASH_OVER(tacc_macro_def_list,
                  tacc_macro_def_list_entry,
                  struct tacc_macro_def *,
                  tacc_macro_def_list_new,
                  tacc_macro_def_list_init,
                  tacc_macro_def_list_get,
                  tacc_macro_def_list_insert,
                  tacc_macro_def_list_count,
                  tacc_macro_def_list_free)

/* Preprocessor state. */
struct tacc_pp_state {
    /* Paths to look for included files. */
    struct tacc_include_place_list *include_path;

    /* Defined macros. */
    struct tacc_macro_def_list *macros;

    /* Parser state, for #if directives. Borrowed. */
    struct tacc_parse_registry *registry;

    /* Target machine. Borrowed. */
    struct tacc_target *target;

    /* Primitive types, for #if directives. Borrowed. */
    struct tacc_type_list *basic_types;
};

/*
 * Preprocessor token iterator, producing C tokens from one file, or from
 * directive's context.
 */
struct tacc_tok_iter {
    /* The underlying source code character iterator. */
    struct tacc_file_iter *file_iter;

    /* State of the whole preprocessor. Borrowed. */
    struct tacc_pp_state *state;

    /* Stack of pending tokens, such as those expanded from macros. */
    struct tacc_token_list *pending;

    /* How many #endif's we need to see to activate processing again. */
    size_t skip_level;
    /*
     * How deeply nested we are in #if's and similar directives whose condition
     * was accepted.
     */
    size_t inc_level;
    /* If true, we should not process any tokens until an #endif. */
    tacc_bool skip_till_endif;

    /*
     * If true, we are currently tokenizing a part of a function-like macro
     * invocation's argument list.
     */
    tacc_bool in_macro_args;
    /*
     * If true, we are currently tokenizing the content of an #include
     * directive.
     */
    tacc_bool in_include_directive;
    /*
     * If true, we are currently tokenizing the content of an #if directive or
     * similar.
     */
    tacc_bool in_if;
    /*
     * If true, there has been white space that needs to be marked in the next
     * token's preceded_by_ws.
     */
    tacc_bool pending_ws;
    /*
     * If true, we want to preserve TOK_FAKE_TRIVIA, for purposes of -E output.
     */
    tacc_bool want_trivia;

    /*
     * If we are currently consuming tokens from an included file, this is the
     * iterator. Otherwise, this is NULL.
     */
    struct tacc_tok_iter *override;
};

struct tacc_tok_iter *tacc_tok_iter_new(struct tacc_file_iter *file,
                                        struct tacc_pp_state *state);
void tacc_tok_iter_free(struct tacc_tok_iter *iter);
/*
 * Get the next pending token, without consuming it. If no token is pending,
 * parse a new token (or TOK_EOF) from the underlying source, performing
 * preprocessing as necessary.
 *
 * The return value is borrowed.
 */
struct pp_tok *tacc_tok_iter_peek(struct tacc_tok_iter *iter);
/*
 * Get the next pending token, also consuming it. If no token is pending,
 * parse a new token (or TOK_EOF) from the underlying source, performing
 * preprocessing as necessary, then consume the newly pending token.
 *
 * This gives ownership of the token to the caller.
 */
struct pp_tok *tacc_tok_iter_next(struct tacc_tok_iter *iter);

/*
 * Peek the next token. If it matches tok, consume it and return true.
 * Otherwise, return false.
 */
tacc_bool tacc_tok_iter_accept_tok(struct tacc_tok_iter *iter,
                                   enum pp_tok_kind tok);
/*
 * Push tok to the stack of pending tokens, giving ownership of the token to the
 * iterator.
 */
void tacc_tok_iter_deaccept_pp_tok(struct tacc_tok_iter *iter,
                                   struct pp_tok *tok);
/*
 * Create a token of the given kind and push it to the stack of pending tokens.
 */
void tacc_tok_iter_deaccept_tok(struct tacc_tok_iter *iter,
                                enum pp_tok_kind tok);
/*
 * Create an identifier token of the given kind and push it to the stack of
 * pending tokens.
 */
void tacc_tok_iter_deaccept_kw(struct tacc_tok_iter *iter,
                               enum pp_ident_kind kw);
/*
 * Peek the next token. If it is a TOK_IDENT matching the kind kw, consume it
 * and return true. Otherwise, return false.
 */
tacc_bool tacc_tok_iter_accept_kw(struct tacc_tok_iter *iter,
                                  enum pp_ident_kind kw);

/*
 * Get the deepest token iterator, given that we may currently be processing
 * nested #include files. This walks through tacc_tok_iter->override until it
 * finds an iterator whose override is set to NULL.
 */
struct tacc_tok_iter *tacc_tok_iter_cur_iter(struct tacc_tok_iter *first);
struct tacc_pp_state *tacc_pp_state_new(struct tacc_parse_registry *registry,
                                        struct tacc_target *target);
void tacc_pp_state_free(struct tacc_pp_state *state);
/*
 * Define an object-like macro with the given name and expansion, akin to
 * -Dname=expansion.
 */
void tacc_pp_define(struct tacc_pp_state *state, char *name, char *expansion);
/* Remove the definition of an object-like macro or function-like macro. */
void tacc_pp_undef(struct tacc_pp_state *state, char *name);
/*
 * Get the definition of a macro in the macro definition list, or NULL if no
 * such definition exists.
 */
struct tacc_macro_def_list_entry *
tacc_pp_find_macro(struct tacc_pp_state *state, char *name);
/*
 * Insert the macro definition into the macro definition list. If a definition
 * with the same name exists, override it while emitting a warning.
 */
void tacc_pp_insert_macro(struct tacc_pp_state *state,
                          struct tacc_macro_def *macro);
/* Add a directory to the include path. */
void tacc_pp_add_include_dir(struct tacc_pp_state *state,
                             char *dir,
                             tacc_bool for_angle);

/* For debugging purposes, dump the pending token stack to the given file. */
void tacc_tok_iter_dump_state(FILE *to, struct tacc_tok_iter *iter);

#endif
