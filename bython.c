#include <splexer.h>
#include <sptl.h>

static int indent_level = 0;

int main(void) {
    Splexer lexer = {0};

    errno = 0;
    FILE *input = fopen("./test.by", "rb");
    if (!input) {
        sp_log(SP_ERROR, "input fopen(): %s", strerror(errno));
        return -1;
    }

    errno = 0;
    FILE *output = fopen("./test.py", "wb");
    if (!output) {
        sp_log(SP_ERROR, "output fopen(): %s", strerror(errno));
    }

    Sp_String_Builder input_sb = {0};
    if (sp_sb_append_file(&input_sb, input) != 0) {
        sp_log(SP_ERROR, "sp_sb_append_file()");
        return -1;
    }
    fclose(input);

    if (splexer_init(&lexer, (Sp_String_View) {.ptr = input_sb.data, .count = input_sb.count}) != 0) {
        sp_log(SP_ERROR, "splexer_init()");
    }

    static const Splexer_Comment_Rule comment = {
        .start_pattern = sp_cstr_slice("#"),
        .policy = SPLEXER_COMMENT_IGNORE,
    };

    if (splexer_comment_rule_register(&lexer, &comment) != 0) {
        sp_log(SP_ERROR, "splexer_comment_rule_register()");
    }

    Splexer_Return_Code code;
    int return_code = 0;
    do {
        code = splexer_tokenize(&lexer);
        if (code == SPLEXER_ERROR) {
            sp_log(SP_ERROR, "splexer_tokenize()");
            return_code = -1;
            goto done;
        }
    } while (code != SPLEXER_EOF);

    for (size_t i = 0; i < lexer.tokens.count; ++i) {
        const Splexer_Token *token = lexer.tokens.data + i;
        sp_log(SP_INFO, "Type: %-30s | " SP_SV_FMT, SPLEXER_TOKENS_LITERAL[token->type], sp_sv_arg(token->sv));
        if (i > 0 && splexer_token_get_line(&lexer, (lexer.tokens.data + i - 1)).line != splexer_token_get_line(&lexer, token).line) {
            // new line
            fputc('\n', output);
            for (int level = 0; level < indent_level; ++level) {
                fwrite("    ", sizeof(char), 4, output);
            }
        }

        switch (token->type) {
            case SPLEXER_TOK_SQStringLiteral:
            case SPLEXER_TOK_DQStringLiteral:
                // include surrounding quote delimiters
                fwrite(token->sv.ptr - 1, sizeof(char), token->sv.count + 2, output);
                fputc(' ', output);
                break;
            case SPLEXER_TOK_Operator:
                switch (token->op_type) {
                    case SPLEXER_OP_LeftBraces:
                        ++indent_level;
                        break;
                    case SPLEXER_OP_RightBraces:
                        if (--indent_level < 0) {
                            // TODO: err, mismatching number of left and right braces
                            return_code = -1;
                            goto done;
                        }
                        break;
                    default:
                        goto emit;
                }
                break;
            emit:
            default:
                fwrite(token->sv.ptr, sizeof(char), token->sv.count, output);
                fputc(' ', output);
                break;
        }
    }

done:
    fclose(output);
    sp_da_free(&input_sb);
    splexer_destroy(&lexer);
    return return_code;
}
