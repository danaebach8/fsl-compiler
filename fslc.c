/* fslc.c - the FSL compiler.
   Step 2: scanner, piece 2 - words, numbers, newlines, symbols, strings, comments. */

#include <stdio.h>
#include <ctype.h>     /* isalpha, isdigit, isalnum */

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
    source[n] = '\0';                  /* mark the end of the text */
    fclose(f);

    int i = 0;                         /* position in the text */
    int line = 1;                      /* current line number */

    while (source[i] != '\0') {
        char c = source[i];

        if (c == ' ' || c == '\t' || c == '\r') {    /* skip spaces and tabs */
            i++;
        }
        else if (c == '\n') {                        /* end of a line */
            printf("line %d: NEWLINE\n", line);
            line++;
            i++;
        }
        else if (isalpha(c)) {                       /* a word: letters, then letters/digits */
            int start = i;
            while (isalnum(source[i])) {
                i++;
            }
            printf("line %d: WORD %.*s\n", line, i - start, &source[start]);
        }
        else if (isdigit(c)) {                       /* a number: digits */
            int start = i;
            while (isdigit(source[i])) {
                i++;
            }
            printf("line %d: NUMBER %.*s\n", line, i - start, &source[start]);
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
            printf("line %d: STRING %.*s\n", line, i - start, &source[start]);
            i++;                                     /* skip the closing " */
        }
        else if ((c == '.' && source[i+1] == '.') ||
                 (c == '=' && source[i+1] == '=') ||
                 (c == '!' && source[i+1] == '=') ||
                 (c == '<' && source[i+1] == '=') ||
                 (c == '>' && source[i+1] == '=') ||
                 (c == '&' && source[i+1] == '&') ||
                 (c == '|' && source[i+1] == '|')) {   /* two-character symbols */
            printf("line %d: SYMBOL %c%c\n", line, c, source[i+1]);
            i += 2;
        }
        else if (c == '{' || c == '}' || c == '(' || c == ')' || c == ':' ||
                 c == ';' || c == '=' || c == '<' || c == '>' || c == '+' ||
                 c == '-' || c == '!') {               /* one-character symbols */
            printf("line %d: SYMBOL %c\n", line, c);
            i++;
        }
        else {                                       /* not allowed in FSL */
            printf("error: line %d: unexpected character '%c'\n", line, c);
            return 1;
        }
    }
    return 0;
}
