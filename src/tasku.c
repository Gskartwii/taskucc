#include "cmdline.h"
#include "compile.h"
#include "decl.h"
#include "dynstring.h"
#include "format.h"
#include "gcc_compat.h"
#include "global_object.h"
#include "parse.h"
#include "string_list.h"
#include "taas.h"
#include "target/target.h"
#include "tasku_file.h"
#include "tasku_pp.h"
#include "test.h"
#include "type.h"
#include "util.h"
#include <string.h>

struct tacc_options {
    char *filename;
    struct tacc_string *output_filename;
    struct tacc_string *input_language;

    struct tacc_string_list *defines;
    struct tacc_string_list *include_path;
    tacc_bool preprocess;
    tacc_bool dump_ast;
    tacc_bool output_assembly;
    tacc_bool single_object;
};

static void tacc_parse_options(struct tacc_options *options,
                               int argc,
                               char **argv) {
    size_t i;
    size_t count;
    char *arg;
    struct tacc_string *str;

    options->filename = NULL;
    options->output_filename = NULL;
    options->input_language = NULL;
    options->defines = tacc_string_list_new();
    options->include_path = tacc_string_list_new();
    options->preprocess = 0;
    options->dump_ast = 0;

    count = (size_t) argc;
    for (i = 1; i < count; i = i + 1) {
        arg = argv[i];
        if (*arg != '-') {
            tacc_assert(
                ASSERT_DIAG, !options->filename, "multiple filenames given");
            options->filename = arg;
            continue;
        }
        arg = arg + 1;
        ARG_SHORT_APPEND('D', options->defines);
        ARG_SHORT_SET_FLAG('E', options->preprocess);
        ARG_SHORT_SET_FLAG('c', options->single_object);
        ARG_SHORT_SET_FLAG('S', options->output_assembly);
        ARG_LONG_SET_FLAG("dA", options->dump_ast);
        ARG_SHORT_APPEND('I', options->include_path);
        ARG_SHORT_SET('o', options->output_filename);
        ARG_SHORT_SET('x', options->input_language);
        tacc_assert(ASSERT_DIAG, 0, "invalid option %s\n", argv[i]);
#ifdef __M2__
    next:
        0;
#else
    next:;
#endif
    }
}

static tacc_bool tacc_print_trivia(char *trivia_content, FILE *out_file) {
    char *line_start;
    size_t i;
    tacc_bool printed_indent;

    line_start = strrchr(trivia_content, '\n');
    printed_indent = 0;
    if (line_start == NULL) {
        fprintf(out_file, " ");
    } else {
        fprintf(out_file, "\n");
        for (i = 0; i < strlen(trivia_content) -
                            (size_t) (line_start - trivia_content) - 1;
             i = i + 1) {
            fprintf(out_file, " ");
            printed_indent = 1;
        }
    }
    return printed_indent;
}

static void tacc_output_pp(struct tacc_tok_iter *tok_iter, FILE *out_file) {
    struct pp_tok *token;
    struct pp_tok *pending_trivia;
    enum pp_tok_kind last_tok_kind;
    char *content;
    tacc_bool ws_acked;

    pending_trivia = NULL;
    last_tok_kind = TOK_UNRECOGNIZED;
    while (1) {
        ws_acked = 0;
        token = tacc_tok_iter_next(tok_iter);
        if (token->kind == TOK_EOF) {
            tacc_pp_tok_free(token);
            break;
        }
        if (token->kind == TOK_FAKE_TRIVIA) {
            if (pending_trivia) {
                tacc_pp_tok_free(pending_trivia);
            }
            pending_trivia = token;
        } else {
            if (pending_trivia) {
                if (!tacc_print_trivia(pending_trivia->str->string, out_file) &&
                    token->preceded_by_ws) {
                    fprintf(out_file, " ");
                    ws_acked = 1;
                }
                tacc_pp_tok_free(pending_trivia);
                pending_trivia = NULL;
            } else if (token->preceded_by_ws) {
                fprintf(out_file, " ");
                ws_acked = 1;
            }

            content = tacc_pp_tok_content(token);
            if (!ws_acked) {
                if (last_tok_kind == TOK_PPNUM) {
                    if ((*content) >= '0' && (*content) <= '9') {
                        fprintf(out_file, " ");
                    }
                    if ((*content) == '.' || (*content) == '-') {
                        fprintf(out_file, " ");
                    }
                }
            }

            fprintf(out_file, "%s", content);
            last_tok_kind = token->kind;
            tacc_pp_tok_free(token);
        }
    }
    fprintf(out_file, "\n");
}

static void tacc_apply_defines(struct tacc_string_list *defines,
                               struct tacc_pp_state *state) {
    struct tacc_string_list_entry *str_entry;
    struct tacc_string *str;
    size_t i;
    char *define_str;
    char *macro_str;
    char *val_str;

    for (i = 0; i < tacc_string_list_len(defines); i = i + 1) {
        str_entry = tacc_string_list_get(defines, i);
        str = str_entry->content;
        define_str = tacc_dynstring_as_str(str);
        val_str = strchr(define_str, '=');
        if (val_str) {
            macro_str = tacc_malloc(strlen(define_str) + 1);
            strcpy(macro_str, define_str);
            define_str = macro_str + (val_str - define_str);
            *define_str = 0;
            val_str = val_str + 1;
        } else {
            val_str = "1";
            macro_str = tacc_malloc(strlen(define_str) + 1);
            strcpy(macro_str, define_str);
        }

        tacc_pp_define(state, macro_str, val_str);
        tacc_free(macro_str);
    }
}

static void tacc_apply_include_path(struct tacc_string_list *include_path,
                                    struct tacc_pp_state *state) {
    struct tacc_string_list_entry *str_entry;
    struct tacc_string *str;
    size_t i;

    for (i = 0; i < tacc_string_list_len(include_path); i = i + 1) {
        str_entry = tacc_string_list_get(include_path, i);
        str = str_entry->content;

        tacc_pp_add_include_dir(state, tacc_dynstring_as_str(str), 1);
    }
}

static void tacc_dump_ast(struct tacc_ast *ast) {
    struct tacc_formatter fmt;
    fmt.indent = 0;
    tacc_format_ast(&fmt, ast);
}

static void tacc_compile_ast(struct tacc_string_list *names,
                             struct tacc_target *target,
                             struct tacc_ast *ast,
                             FILE *out_file) {
    struct tacc_decl_list_entry *entry;
    struct tacc_compiler compiler;
    size_t i;

    compiler.target = target;
    compiler.basic_types = tacc_type_list_new();
    compiler.named_types = tacc_type_list_new();
    compiler.anonymous_types = tacc_type_list_new();
    compiler.builtin_types = tacc_type_list_new();
    compiler.global_objects = tacc_global_object_map_new(4096);
    compiler.maybe_tentative_globals = tacc_global_object_list_new();
    compiler.names = names;
    compiler.predef_names = tacc_string_list_new();
    compiler.local_obj_index = 0;
    compiler.typedefs = tacc_type_map_new(4096);
    compiler.out_file = out_file;
    tacc_gen_basic_types(target, compiler.basic_types);

    tacc_compile_prelude(&compiler);
    for (i = 0; i < tacc_decl_list_len(ast->declarations); i = i + 1) {
        entry = tacc_decl_list_get(ast->declarations, i);
        tacc_compile_top_decl(&compiler, entry->content);
    }
    tacc_compile_coda(&compiler);

    tacc_global_object_map_free(compiler.global_objects);

    /* do not use tacc_global_object_list_free here */
    tacc_dynarray_free(compiler.maybe_tentative_globals->list);

    tacc_dynarray_free(compiler.builtin_types->list);

    tacc_type_list_free(compiler.basic_types);
    tacc_type_list_free(compiler.named_types);
    tacc_type_list_free(compiler.anonymous_types);
    tacc_type_map_free(compiler.typedefs);
    tacc_string_list_free(compiler.predef_names);
    tacc_free(compiler.global_objects);
    tacc_free(compiler.maybe_tentative_globals);
    tacc_free(compiler.anonymous_types);
    tacc_free(compiler.typedefs);
    tacc_free(compiler.basic_types);
    tacc_free(compiler.named_types);
    tacc_free(compiler.builtin_types);
    tacc_free(compiler.predef_names);
    if (compiler.out_file != stdout) {
        fclose(compiler.out_file);
    }
}

enum tacc_input_language {
    INPUTLANG_C,
    INPUTLANG_ASM,
    INPUTLANG_ASMPP,
};

int main(int argc, char **argv) {
    struct tacc_file *input_file;
    struct tacc_file_iter *file_iter;
    struct tacc_tok_iter *tok_iter;
    struct tacc_pp_state *pp_state;
    struct tacc_ast *ast;
    struct tacc_target *target;
    struct tacc_parse_registry *registry;
    struct tacc_options options;
    enum tacc_input_language lang;
    FILE *out_file;
    char *name_end;
    char *output_mode;

    init_io();

    tacc_parse_options(&options, argc, argv);
    tacc_assert(ASSERT_DIAG, options.filename != NULL, "need filename");

    if (!strcmp(options.filename, "run-tests")) {
        tacc_string_list_free(options.defines);
        tacc_string_list_free(options.include_path);
        tacc_free(options.defines);
        tacc_free(options.include_path);
        return run_tests();
    }

    target = tacc_target_new();
    if (!options.preprocess && !options.dump_ast) {
        tacc_assert(
            ASSERT_TODO, options.single_object, "no linker yet; use -c");
    }
    if (options.input_language != NULL) {
        if (!strcmp(tacc_dynstring_as_str(options.input_language), "c")) {
            lang = INPUTLANG_C;
        } else if (!strcmp(tacc_dynstring_as_str(options.input_language),
                           "assembly")) {
            lang = INPUTLANG_ASM;
        } else if (!strcmp(tacc_dynstring_as_str(options.input_language),
                           "assembly-with-cpp")) {
            lang = INPUTLANG_ASMPP;
        } else {
            tacc_assert(ASSERT_DIAG,
                        0,
                        "unsupported option: -x %s",
                        tacc_dynstring_as_str(options.input_language));
        }
    } else {
        /* TODO: support .i files */
        /* TODO: move language determination to driver if/once that exists */

        tacc_assert(ASSERT_DIAG,
                    strlen(options.filename) >= 2,
                    "unable to determine input language");
        name_end = options.filename + strlen(options.filename) - 2;
        if (!strcmp(name_end, ".s")) {
            lang = INPUTLANG_ASM;
        } else if (!strcmp(name_end, ".S")) {
            lang = INPUTLANG_ASMPP;
        } else if (!strcmp(name_end, ".c") || !strcmp(name_end, ".h")) {
            lang = INPUTLANG_C;
        } else {
            tacc_assert(ASSERT_DIAG, 0, "unable to determine input language");
        }
    }

    if (options.output_assembly || options.preprocess || options.dump_ast) {
        output_mode = "w";
    } else {
        output_mode = "wb";
    }
    if (options.output_filename != NULL) {
        out_file =
            fopen(tacc_dynstring_as_str(options.output_filename), output_mode);
    } else if (options.preprocess || options.dump_ast) {
        out_file = stdout;
    } else {
        tacc_assert(ASSERT_TODO, 0, "automatically derive output filename");
    }

    tacc_assert(ASSERT_TODO, lang != INPUTLANG_ASMPP, "assembly with CPP");
    input_file = tacc_open(options.filename);

    if (lang == INPUTLANG_ASM) {
        taas_assemble(input_file, out_file);
        if (out_file != stdout) {
            fclose(out_file);
        }
    } else {
        registry = tacc_parse_registry_new();
        pp_state = tacc_pp_state_new(registry, target);
        tacc_apply_defines(options.defines, pp_state);
        tacc_apply_include_path(options.include_path, pp_state);
        file_iter = tacc_file_iter_new_file(input_file);
        tok_iter = tacc_tok_iter_new(file_iter, pp_state);

        if (options.preprocess) {
            tok_iter->want_trivia = 1;
            tacc_output_pp(tok_iter, out_file);
            if (out_file != stdout) {
                fclose(out_file);
            }
        } else {
            ast = tacc_parse_file(registry, tok_iter);
            if (options.dump_ast) {
                tacc_dump_ast(ast);
            } else {
                tacc_assert(ASSERT_DIAG,
                            options.output_assembly,
                            "unsupported output format for now");
                tacc_compile_ast(
                    registry->interned_strings, target, ast, out_file);
            }
            tacc_ast_free(ast);
        }

        tacc_tok_iter_free(tok_iter);
        tacc_parse_registry_free(registry);
        tacc_pp_state_free(pp_state);
    }

    tacc_target_free(target);
    tacc_string_list_free(options.defines);
    tacc_free(options.defines);
    tacc_string_list_free(options.include_path);
    tacc_free(options.include_path);
    if (options.output_filename != NULL) {
        tacc_dynstring_free(options.output_filename);
    }
    if (options.input_language != NULL) {
        tacc_dynstring_free(options.input_language);
    }

    return 0;
}
