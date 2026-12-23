/* fslc.c - the FSL compiler.
   Step 4: parser, piece 1 - helper functions and the "machine NAME" line. */

#include <stdio.h>
#include <string.h>    /* strncpy, strcmp, strcpy */
#include <ctype.h>     /* isalpha, isdigit, isalnum */

#define MAX_TOKENS 5000
#define MAX_TEXT   64

/* the kinds of tokens */
typedef enum {
    TOK_WORD,
    TOK_NUMBER,
    TOK_STRING,
    TOK_SYMBOL,
    TOK_NEWLINE,
    TOK_END            /* marks the end of the token list */
} TokenType;

/* one token: its kind, its text and the line it came from */
typedef struct {
    TokenType type;
    char text[MAX_TEXT];
    int line;
} Token;

Token tokens[MAX_TOKENS];    /* the list of tokens */
int tokenCount = 0;          /* how many tokens are in the list */

/* adds one token to the list. Returns 0 if ok, 1 if there is no room left. */
int addToken(TokenType type, const char *text, int length, int line) {
    if (tokenCount >= MAX_TOKENS - 1) {
        printf("error: line %d: program is too long\n", line);
        return 1;
    }
    if (length >= MAX_TEXT) {
        printf("error: line %d: word is too long\n", line);
        return 1;
    }
    tokens[tokenCount].type = type;
    strncpy(tokens[tokenCount].text, text, length);
    tokens[tokenCount].text[length] = '\0';
    tokens[tokenCount].line = line;
    tokenCount++;
    return 0;
}

/* turns the source text into tokens. Returns 0 if ok, 1 if there was an error. */
int scan(const char *source) {
    int i = 0;                         /* position in the text */
    int line = 1;                      /* current line number */

    while (source[i] != '\0') {
        char c = source[i];

        if (c == ' ' || c == '\t' || c == '\r') {    /* skip spaces and tabs */
            i++;
        }
        else if (c == '\n') {                        /* end of a line */
            if (addToken(TOK_NEWLINE, "\\n", 2, line)) return 1;
            line++;
            i++;
        }
        else if (isalpha(c)) {                       /* a word: letters, then letters/digits */
            int start = i;
            while (isalnum(source[i])) {
                i++;
            }
            if (addToken(TOK_WORD, &source[start], i - start, line)) return 1;
        }
        else if (isdigit(c)) {                       /* a number: digits */
            int start = i;
            while (isdigit(source[i])) {
                i++;
            }
            if (addToken(TOK_NUMBER, &source[start], i - start, line)) return 1;
        }
        else if (c == '#') {                         /* comment: skip to the end of the line */
            while (source[i] != '\n' && source[i] != '\0') {
                i++;
            }
        }
        else if (c == '"') {                         /* string: read until the closing quote */
            i++;                                     /* skip the opening " */
            int start = i;
            while (source[i] != '"' && source[i] != '\0' && source[i] != '\n') {
                i++;
            }
            if (source[i] != '"') {
                printf("error: line %d: missing closing \"\n", line);
                return 1;
            }
            if (addToken(TOK_STRING, &source[start], i - start, line)) return 1;
            i++;                                     /* skip the closing " */
        }
        else if ((c == '.' && source[i+1] == '.') ||
                 (c == '=' && source[i+1] == '=') ||
                 (c == '!' && source[i+1] == '=') ||
                 (c == '<' && source[i+1] == '=') ||
                 (c == '>' && source[i+1] == '=') ||
                 (c == '&' && source[i+1] == '&') ||
                 (c == '|' && source[i+1] == '|')) {   /* two-character symbols */
            if (addToken(TOK_SYMBOL, &source[i], 2, line)) return 1;
            i += 2;
        }
        else if (c == '{' || c == '}' || c == '(' || c == ')' || c == ':' ||
                 c == ';' || c == '=' || c == '<' || c == '>' || c == '+' ||
                 c == '-' || c == '!') {               /* one-character symbols */
            if (addToken(TOK_SYMBOL, &source[i], 1, line)) return 1;
            i++;
        }
        else {                                       /* not allowed in FSL */
            printf("error: line %d: unexpected character '%c'\n", line, c);
            return 1;
        }
    }
    addToken(TOK_END, "END", 3, line);               /* mark the end of the list */
    return 0;
}

/* prints the token list (to check that the scanner works) */
void printTokens(void) {
    const char *names[] = {"WORD", "NUMBER", "STRING", "SYMBOL", "NEWLINE", "END"};
    for (int t = 0; t < tokenCount; t++) {
        printf("line %d: %s %s\n", tokens[t].line, names[tokens[t].type], tokens[t].text);
    }
}

/* ---------------- PARSER ---------------- */

int pos = 0;                 /* which token the parser is looking at */
char machineName[MAX_TEXT];  /* the name after "machine" */

/* describes the current token for error messages */
const char *describe(void) {
    if (tokens[pos].type == TOK_NEWLINE) return "end of line";
    if (tokens[pos].type == TOK_END)     return "end of file";
    return tokens[pos].text;
}

/* is the current token this word? (1 = yes, 0 = no) */
int isWord(const char *w) {
    return tokens[pos].type == TOK_WORD && strcmp(tokens[pos].text, w) == 0;
}

/* is the current token this symbol? (1 = yes, 0 = no) */
int isSymbol(const char *s) {
    return tokens[pos].type == TOK_SYMBOL && strcmp(tokens[pos].text, s) == 0;
}

/* skips empty lines */
void skipNewlines(void) {
    while (tokens[pos].type == TOK_NEWLINE) {
        pos++;
    }
}

/* the current token must be the end of the line (or of the file) */
int expectEndOfLine(void) {
    if (tokens[pos].type != TOK_NEWLINE && tokens[pos].type != TOK_END) {
        printf("error: line %d: expected end of line but found '%s'\n",
               tokens[pos].line, describe());
        return 1;
    }
    if (tokens[pos].type == TOK_NEWLINE) pos++;
    return 0;
}

/* machine NAME */
int parseMachine(void) {
    skipNewlines();
    if (!isWord("machine")) {
        printf("error: line %d: expected 'machine' but found '%s'\n",
               tokens[pos].line, describe());
        return 1;
    }
    pos++;                                   /* skip "machine" */
    if (tokens[pos].type != TOK_WORD) {
        printf("error: line %d: expected a name after 'machine' but found '%s'\n",
               tokens[pos].line, describe());
        return 1;
    }
    strcpy(machineName, tokens[pos].text);   /* save the name */
    pos++;                                   /* skip the name */
    return expectEndOfLine();
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        printf("usage: ./fslc file.fsl\n");
        return 1;
    }

    FILE *f = fopen(argv[1], "r");
    if (f == NULL) {
        printf("error: cannot open %s\n", argv[1]);
        return 1;
    }

    /* read the whole file into one string */
    char source[10000];
    int n = fread(source, 1, sizeof(source) - 1, f);
    source[n] = '\0';
    fclose(f);

    if (scan(source)) {      /* stop if the scanner found an error */
        return 1;
    }
    if (parseMachine()) {    /* stop if the parser found an error */
        return 1;
    }
    printf("machine name: %s\n", machineName);
    return 0;
}
