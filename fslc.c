/* fslc.c - the FSL compiler.
   Step 20: extension 3 - registers with named values, like {rock, paper, scissors}. */

#include <stdio.h>
#include <string.h>    /* strncpy, strcmp, strcpy */
#include <stdlib.h>    /* atoi */
#include <ctype.h>     /* isalpha, isdigit, isalnum */

#define MAX_TOKENS 5000
#define MAX_TEXT   64
#define MAX_REGS   20
#define MAX_INPUTS 10000
#define MAX_ASSERTS 50
#define MAX_TRANSITIONS 100
#define MAX_STATES (MAX_TRANSITIONS + 1)

/* the kinds of tokens */
typedef enum {
    TOK_WORD,
    TOK_NUMBER,
    TOK_STRING,
    TOK_SYMBOL,
    TOK_PATTERN,       /* a match pattern between slashes, like /.*abc/ */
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
        else if (c == '/') {                         /* pattern: read until the closing slash */
            i++;                                     /* skip the opening / */
            int start = i;
            while (source[i] != '/' && source[i] != '\0' && source[i] != '\n') {
                i++;
            }
            if (source[i] != '/') {
                printf("error: line %d: missing closing / for the pattern\n", line);
                return 1;
            }
            if (addToken(TOK_PATTERN, &source[start], i - start, line)) return 1;
            i++;                                     /* skip the closing / */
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
                 (c == '|' && source[i+1] == '|') ||
                 (c == '+' && source[i+1] == '=') ||   /* EXTENSION 1: += */
                 (c == '-' && source[i+1] == '=')) {   /* EXTENSION 1: -= */
                                                       /* two-character symbols */
            if (addToken(TOK_SYMBOL, &source[i], 2, line)) return 1;
            i += 2;
        }
        else if (c == '{' || c == '}' || c == '(' || c == ')' || c == ':' ||
                 c == ';' || c == '=' || c == '<' || c == '>' || c == '+' ||
                 c == '-' || c == '!' || c == ',') {   /* one-character symbols (',' for EXTENSION 3) */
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
    const char *names[] = {"WORD", "NUMBER", "STRING", "SYMBOL", "PATTERN", "NEWLINE", "END"};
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

/* one register: its name, its type and its starting value */
typedef struct {
    char name[MAX_TEXT];
    int isBool;              /* 1 = bool, 0 = number range */
    int low, high;           /* the range (for bool: 0..1) */
    int start;               /* starting value (for bool: 1 = true, 0 = false) */
    int line;                /* where it was declared, for error messages */
    int isMatch;             /* 1 = a match register (read-only, true/false) */
    char pattern[MAX_TEXT];  /* the pattern, for match registers */
    int nfaStart;            /* match registers: the start state of the pattern's machine */
    int nfaAccept;           /* match registers: the accept state of the pattern's machine */
    int isEnum;              /* EXTENSION 3: 1 = holds named values like {red, yellow, green} */
} Reg;

Reg regs[MAX_REGS];          /* the list of registers */
int regCount = 0;            /* how many registers there are */

/* finds a register by name. Returns its index, or -1 if there is none. */
int findReg(const char *name) {
    for (int r = 0; r < regCount; r++) {
        if (strcmp(regs[r].name, name) == 0) {
            return r;
        }
    }
    return -1;
}

/* EXTENSION 3: named values. reg light : {red, yellow, green} = red
   Inside the compiler a named-value register is a number register 0..2:
   red = 0, yellow = 1, green = 2. These tables remember the names. */

#define MAX_VALUES 100

char valueName[MAX_VALUES][MAX_TEXT];   /* the name of each value, like "green" */
int valueReg[MAX_VALUES];               /* which register the value belongs to */
int valueNumber[MAX_VALUES];            /* the number it stands for (its place in the list) */
int valueCount = 0;

/* finds a named value. Returns its index in the tables, or -1 if there is none. */
int findValue(const char *name) {
    for (int v = 0; v < valueCount; v++) {
        if (strcmp(valueName[v], name) == 0) {
            return v;
        }
    }
    return -1;
}

/* finds the name of value number n of register r (to write it in .map and .dot) */
const char *nameOfValue(int r, int n) {
    for (int v = 0; v < valueCount; v++) {
        if (valueReg[v] == r && valueNumber[v] == n) {
            return valueName[v];
        }
    }
    return "?";
}

/* reads the list { name, name, ... } for register number r. Returns 0 if ok, 1 if error. */
int parseValueList(int r, int line) {
    pos++;                                       /* skip { */
    int count = 0;
    while (1) {
        if (tokens[pos].type != TOK_WORD) {
            printf("error: line %d: expected a value name in the list but found '%s'\n",
                   line, describe());
            return 1;
        }
        const char *name = tokens[pos].text;
        if (findValue(name) != -1 || findReg(name) != -1 || strcmp(name, regs[r].name) == 0 ||
            strcmp(name, "true") == 0 || strcmp(name, "false") == 0) {
            printf("error: line %d: the name '%s' is already used\n", line, name);
            return 1;
        }
        if (valueCount >= MAX_VALUES) {
            printf("error: line %d: too many named values (max %d)\n", line, MAX_VALUES);
            return 1;
        }
        strcpy(valueName[valueCount], name);
        valueReg[valueCount] = r;
        valueNumber[valueCount] = count;         /* the first name is 0, the next 1, ... */
        valueCount++;
        count++;
        pos++;                                   /* skip the name */
        if (isSymbol("}")) {
            break;
        }
        if (!isSymbol(",")) {
            printf("error: line %d: expected ',' or '}' in the list but found '%s'\n",
                   line, describe());
            return 1;
        }
        pos++;                                   /* skip , */
    }
    pos++;                                       /* skip } */
    regs[r].isEnum = 1;
    regs[r].low = 0;
    regs[r].high = count - 1;
    return 0;
}

/* reg NAME : LOW..HIGH = NUMBER     or     reg NAME : bool = true/false */
int parseReg(void) {
    int line = tokens[pos].line;
    pos++;                                       /* skip "reg" */

    /* the name */
    if (tokens[pos].type != TOK_WORD) {
        printf("error: line %d: expected a register name after 'reg' but found '%s'\n",
               line, describe());
        return 1;
    }
    if (findReg(tokens[pos].text) != -1) {
        printf("error: line %d: register '%s' is already declared\n", line, tokens[pos].text);
        return 1;
    }
    if (regCount >= MAX_REGS) {
        printf("error: line %d: too many registers (max %d)\n", line, MAX_REGS);
        return 1;
    }
    if (findValue(tokens[pos].text) != -1) {
        printf("error: line %d: '%s' is already used as a named value\n", line, tokens[pos].text);
        return 1;
    }
    Reg *r = &regs[regCount];                    /* r points to the new register */
    strcpy(r->name, tokens[pos].text);
    r->line = line;
    r->isMatch = 0;
    r->isEnum = 0;
    pos++;

    /* the : */
    if (!isSymbol(":")) {
        printf("error: line %d: expected ':' after '%s' but found '%s'\n",
               line, r->name, describe());
        return 1;
    }
    pos++;

    /* the type: bool  or  LOW..HIGH  or  {name, name, ...} */
    if (isSymbol("{")) {                         /* EXTENSION 3: named values */
        r->isBool = 0;
        if (parseValueList(regCount, line)) return 1;
    }
    else if (isWord("bool")) {
        r->isBool = 1;
        r->low = 0;
        r->high = 1;
        pos++;
    }
    else if (tokens[pos].type == TOK_NUMBER) {
        r->isBool = 0;
        r->low = atoi(tokens[pos].text);         /* atoi turns "0" into the number 0 */
        pos++;
        if (!isSymbol("..")) {
            printf("error: line %d: expected '..' in the range but found '%s'\n",
                   line, describe());
            return 1;
        }
        pos++;
        if (tokens[pos].type != TOK_NUMBER) {
            printf("error: line %d: expected a number after '..' but found '%s'\n",
                   line, describe());
            return 1;
        }
        r->high = atoi(tokens[pos].text);
        pos++;
        if (r->low > r->high) {
            printf("error: line %d: range %d..%d is empty\n", line, r->low, r->high);
            return 1;
        }
    }
    else {
        printf("error: line %d: expected 'bool', a range like 0..3 or a list like {a, b} but found '%s'\n",
               line, describe());
        return 1;
    }

    /* the = */
    if (!isSymbol("=")) {
        printf("error: line %d: expected '=' and a starting value but found '%s'\n",
               line, describe());
        return 1;
    }
    pos++;

    /* the starting value */
    if (r->isEnum) {                             /* EXTENSION 3: one of the names in the list */
        int v = findValue(tokens[pos].text);
        if (tokens[pos].type != TOK_WORD || v == -1 || valueReg[v] != regCount) {
            printf("error: line %d: '%s' must start as one of its own named values, not '%s'\n",
                   line, r->name, describe());
            return 1;
        }
        r->start = valueNumber[v];
    }
    else if (r->isBool) {
        if (isWord("true"))       r->start = 1;
        else if (isWord("false")) r->start = 0;
        else {
            printf("error: line %d: bool register '%s' must start as true or false, not '%s'\n",
                   line, r->name, describe());
            return 1;
        }
    }
    else {
        if (tokens[pos].type != TOK_NUMBER) {
            printf("error: line %d: expected a number but found '%s'\n", line, describe());
            return 1;
        }
        r->start = atoi(tokens[pos].text);
        if (r->start < r->low || r->start > r->high) {
            printf("error: line %d: starting value %d is outside the range %d..%d\n",
                   line, r->start, r->low, r->high);
            return 1;
        }
    }
    pos++;

    regCount++;                                  /* the register is complete: keep it */
    return expectEndOfLine();
}

/* ---------------- PATTERNS (Thompson's construction) ----------------
   Each pattern becomes a small machine called an NFA. Its states are numbered,
   and each one is one of:
     - a LETTER state: move to out1 if the input is that letter ('.' = any letter)
     - a FREE state:   move to out1 and/or out2 without reading anything (epsilon)
   A pattern is read with recursive descent, just like expressions:
     patAlt     a|b        (weakest)
     patConcat  ab
     patRepeat  a*  a+  a?
     patAtom    a  .  ( pattern )   (strongest)
   Each one returns a "piece" of machine with one start and one end state. */

#define MAX_NFA 256
#define FREE 0                   /* a FREE (epsilon) state reads no letter */

char nfaLetter[MAX_NFA];         /* the letter of a LETTER state, '.' for any letter, FREE for none */
int nfaOut1[MAX_NFA];            /* where the state goes (-1 = nowhere yet) */
int nfaOut2[MAX_NFA];            /* a second place a FREE state can go (-1 = none) */
int nfaCount = 0;

const char *pat;                 /* the pattern being read */
int patPos;                      /* where we are in it */
int patLine;                     /* the line of the match, for error messages */
int patError;                    /* 1 once an error was printed */

/* makes a new NFA state. Returns its number, or -1 if there is no room */
int newNfaState(char letter, int out1, int out2) {
    if (nfaCount >= MAX_NFA) {
        if (!patError) printf("error: line %d: the pattern is too long\n", patLine);
        patError = 1;
        return -1;
    }
    nfaLetter[nfaCount] = letter;
    nfaOut1[nfaCount] = out1;
    nfaOut2[nfaCount] = out2;
    nfaCount++;
    return nfaCount - 1;
}

/* prints an error about the pattern (only the first one) */
void patternError(const char *message) {
    if (!patError) {
        printf("error: line %d: invalid pattern /%s/: %s\n", patLine, pat, message);
    }
    patError = 1;
}

int patAlt(int *start, int *end);   /* declared here because patAtom uses it */

/* a letter, a '.', or ( pattern ) */
int patAtom(int *start, int *end) {
    char c = pat[patPos];
    if (islower(c) || c == '.') {
        *end = newNfaState(FREE, -1, -1);            /* the piece's end */
        *start = newNfaState(c, *end, -1);           /* reads c, then goes to the end */
        patPos++;
        return patError;
    }
    if (c == '(') {
        patPos++;                                    /* skip ( */
        if (patAlt(start, end)) return 1;          /* a whole pattern inside: recursion! */
        if (pat[patPos] != ')') {
            patternError("missing ')'");
            return 1;
        }
        patPos++;                                    /* skip ) */
        return 0;
    }
    if (c == '\0') {
        patternError("it ends where a letter or '(' was expected");
    } else {
        char message[60];
        sprintf(message, "'%c' needs something before it", c);
        patternError(message);
    }
    return 1;
}

/* an atom followed by any number of * + ? */
int patRepeat(int *start, int *end) {
    if (patAtom(start, end)) return 1;
    while (pat[patPos] == '*' || pat[patPos] == '+' || pat[patPos] == '?') {
        char op = pat[patPos];
        patPos++;
        int newEnd = newNfaState(FREE, -1, -1);
        if (patError) return 1;
        if (op == '*') {                             /* zero or more: skip it, or go round again */
            int newStart = newNfaState(FREE, *start, newEnd);
            nfaOut1[*end] = *start;
            nfaOut2[*end] = newEnd;
            *start = newStart;
        }
        else if (op == '+') {                        /* one or more: once, then maybe again */
            nfaOut1[*end] = *start;
            nfaOut2[*end] = newEnd;
        }
        else {                                       /* ? zero or one: skip it, or once */
            int newStart = newNfaState(FREE, *start, newEnd);
            nfaOut1[*end] = newEnd;
            *start = newStart;
        }
        if (patError) return 1;
        *end = newEnd;
    }
    return 0;
}

/* one or more repeats, one after the other (like abc) */
int patConcat(int *start, int *end) {
    if (patRepeat(start, end)) return 1;
    while (pat[patPos] != '\0' && pat[patPos] != '|' && pat[patPos] != ')') {
        int nextStart, nextEnd;
        if (patRepeat(&nextStart, &nextEnd)) return 1;
        nfaOut1[*end] = nextStart;                   /* join: the end of one leads to the next */
        *end = nextEnd;
    }
    return 0;
}

/* concats separated by | (either one) */
int patAlt(int *start, int *end) {
    if (patConcat(start, end)) return 1;
    while (pat[patPos] == '|') {
        patPos++;                                    /* skip | */
        int otherStart, otherEnd;
        if (patConcat(&otherStart, &otherEnd)) return 1;
        int newEnd = newNfaState(FREE, -1, -1);
        int newStart = newNfaState(FREE, *start, otherStart);   /* go into either side */
        if (patError) return 1;
        nfaOut1[*end] = newEnd;                      /* both sides lead to the same end */
        nfaOut1[otherEnd] = newEnd;
        *start = newStart;
        *end = newEnd;
    }
    return 0;
}

/* builds the NFA for a match register's pattern. Returns 0 if ok, 1 if the pattern is invalid */
int buildPattern(Reg *r) {
    pat = r->pattern;
    patPos = 0;
    patLine = r->line;
    patError = 0;
    int start, end;
    if (patAlt(&start, &end)) return 1;
    if (pat[patPos] == ')') {
        patternError("')' without a matching '('");
        return 1;
    }
    r->nfaStart = start;
    r->nfaAccept = end;
    return 0;
}

/* adds state s to the set, and every state reachable from it by FREE arrows */
void addToSet(char set[], int s) {
    if (s == -1 || set[s]) return;               /* nowhere, or already in the set */
    set[s] = 1;
    if (nfaLetter[s] == FREE) {
        addToSet(set, nfaOut1[s]);
        addToSet(set, nfaOut2[s]);
    }
}

/* moves every state in the set along the arrows for this letter */
void stepSet(char set[], char letter) {
    char newSet[MAX_NFA] = {0};
    for (int s = 0; s < nfaCount; s++) {
        if (set[s] && (nfaLetter[s] == letter || nfaLetter[s] == '.')) {
            addToSet(newSet, nfaOut1[s]);
        }
    }
    for (int s = 0; s < nfaCount; s++) {
        set[s] = newSet[s];
    }
}

/* match NAME /PATTERN/   - a read-only true/false register */
int parseMatch(void) {
    int line = tokens[pos].line;
    pos++;                                       /* skip "match" */
    if (tokens[pos].type != TOK_WORD) {
        printf("error: line %d: expected a name after 'match' but found '%s'\n", line, describe());
        return 1;
    }
    if (findReg(tokens[pos].text) != -1) {
        printf("error: line %d: register '%s' is already declared\n", line, tokens[pos].text);
        return 1;
    }
    if (regCount >= MAX_REGS) {
        printf("error: line %d: too many registers (max %d)\n", line, MAX_REGS);
        return 1;
    }
    if (findValue(tokens[pos].text) != -1) {
        printf("error: line %d: '%s' is already used as a named value\n", line, tokens[pos].text);
        return 1;
    }
    Reg *r = &regs[regCount];
    strcpy(r->name, tokens[pos].text);
    r->line = line;
    r->isMatch = 1;
    r->isEnum = 0;
    r->isBool = 1;                               /* it works like a bool in expressions */
    r->low = 0;
    r->high = 1;
    r->start = 0;                                /* (the real start value comes from the pattern later) */
    pos++;                                       /* skip the name */

    if (tokens[pos].type != TOK_PATTERN) {
        printf("error: line %d: expected a pattern like /.*abc/ after '%s' but found '%s'\n",
               line, r->name, describe());
        return 1;
    }
    if (tokens[pos].text[0] == '\0') {
        printf("error: line %d: the pattern for '%s' is empty\n", line, r->name);
        return 1;
    }
    /* only these characters are allowed in a pattern */
    for (int k = 0; tokens[pos].text[k] != '\0'; k++) {
        char c = tokens[pos].text[k];
        if (!islower(c) && c != '.' && c != '|' && c != '*' && c != '+' &&
            c != '?' && c != '(' && c != ')') {
            printf("error: line %d: '%c' is not allowed in a pattern\n", line, c);
            return 1;
        }
    }
    strcpy(r->pattern, tokens[pos].text);
    if (buildPattern(r)) {                       /* turn the pattern into its little machine */
        return 1;
    }
    pos++;                                       /* skip the pattern */

    regCount++;
    return expectEndOfLine();
}

/* prints one register (to check that the parser works) */
void printReg(int k) {
    if (regs[k].isMatch) {
        printf("match %s /%s/\n", regs[k].name, regs[k].pattern);
    } else if (regs[k].isBool) {
        printf("reg %s : bool = %s\n", regs[k].name, regs[k].start ? "true" : "false");
    } else {
        printf("reg %s : %d..%d = %d\n", regs[k].name, regs[k].low, regs[k].high, regs[k].start);
    }
}

/* ---------------- ON BLOCKS ---------------- */

#define TYPE_NUMBER 0
#define TYPE_BOOL   1
#define TYPE_VALUES 2            /* EXTENSION 3: the named values of register r have type TYPE_VALUES + r */

/* the type of register r */
int regType(int r) {
    if (regs[r].isBool) return TYPE_BOOL;
    if (regs[r].isEnum) return TYPE_VALUES + r;
    return TYPE_NUMBER;
}

/* describes a type in words, for error messages */
const char *typeName(int type) {
    static char text[MAX_TEXT + 30];
    if (type == TYPE_NUMBER) return "a number";
    if (type == TYPE_BOOL)   return "true/false";
    sprintf(text, "a value of '%s'", regs[type - TYPE_VALUES].name);
    return text;
}

int handlerPos[26];          /* where each letter's block starts in the token list (-1 = no handler) */

int parseExpr(int *type);     /* declared here because parsePrimary uses it before it is written */

int depth = 1;               /* how far to indent when printing (for nested ifs) */

/* prints the tokens from position a up to (not including) b, to show what was parsed */
void printRange(int a, int b) {
    for (int t = a; t < b; t++) {
        printf("%s%s", tokens[t].text, t < b - 1 ? " " : "");
    }
}

/* EXPRESSIONS - each level handles one kind of operator and calls the next level
   for its pieces. Lower levels bind tighter (are done first), just like * before + in math:
     parseExpr     ||
     parseAnd      &&
     parseCompare  == != < <= > >=
     parseSum      + -
     parseUnary    !
     parsePrimary  number, true, false, register name, ( expression )
   Each one saves the type of what it read (TYPE_NUMBER or TYPE_BOOL) in *type. */

/* number, true, false, register name, or ( expression ) */
int parsePrimary(int *type) {
    int line = tokens[pos].line;
    if (tokens[pos].type == TOK_NUMBER) {
        *type = TYPE_NUMBER;
        pos++;
    }
    else if (isWord("true") || isWord("false")) {
        *type = TYPE_BOOL;
        pos++;
    }
    else if (tokens[pos].type == TOK_WORD) {
        int r = findReg(tokens[pos].text);
        int v = findValue(tokens[pos].text);
        if (r != -1) {
            *type = regType(r);                  /* a register */
        }
        else if (v != -1) {
            *type = TYPE_VALUES + valueReg[v];   /* EXTENSION 3: a named value, like green */
        }
        else {
            printf("error: line %d: register '%s' is not declared\n", line, tokens[pos].text);
            return 1;
        }
        pos++;
    }
    else if (isSymbol("(")) {
        pos++;                                   /* skip ( */
        if (parseExpr(type)) return 1;           /* a whole expression inside: recursion! */
        if (!isSymbol(")")) {
            printf("error: line %d: expected ')' but found '%s'\n", line, describe());
            return 1;
        }
        pos++;                                   /* skip ) */
    }
    else {
        printf("error: line %d: expected a value but found '%s'\n", line, describe());
        return 1;
    }
    return 0;
}

/* ! unary   or   primary */
int parseUnary(int *type) {
    if (isSymbol("!")) {
        int line = tokens[pos].line;
        pos++;                                   /* skip ! */
        if (parseUnary(type)) return 1;          /* allows !!x */
        if (*type != TYPE_BOOL) {
            printf("error: line %d: '!' needs true/false, not a number\n", line);
            return 1;
        }
        return 0;
    }
    return parsePrimary(type);
}

/* unary + unary - unary ... */
int parseSum(int *type) {
    if (parseUnary(type)) return 1;
    while (isSymbol("+") || isSymbol("-")) {
        int line = tokens[pos].line;
        char op = tokens[pos].text[0];
        pos++;                                   /* skip + or - */
        int right;
        if (parseUnary(&right)) return 1;
        if (*type != TYPE_NUMBER || right != TYPE_NUMBER) {
            printf("error: line %d: '%c' needs numbers, not %s\n", line, op,
                   typeName(*type != TYPE_NUMBER ? *type : right));
            return 1;
        }
        *type = TYPE_NUMBER;
    }
    return 0;
}

/* sum   or   sum COMPARISON sum   (the answer is true/false) */
int parseCompare(int *type) {
    if (parseSum(type)) return 1;
    if (isSymbol("==") || isSymbol("!=") || isSymbol("<") ||
        isSymbol("<=") || isSymbol(">")  || isSymbol(">=")) {
        int line = tokens[pos].line;
        char op[3];
        strcpy(op, tokens[pos].text);
        pos++;                                   /* skip the comparison */
        int right;
        if (parseSum(&right)) return 1;
        if (strcmp(op, "==") == 0 || strcmp(op, "!=") == 0) {
            if (*type != right) {                /* == and != : both sides the same type */
                printf("error: line %d: '%s' compares %s with ", line, op, typeName(*type));
                printf("%s\n", typeName(right));
                return 1;
            }
        }
        else if (*type != TYPE_NUMBER || right != TYPE_NUMBER) {
            printf("error: line %d: '%s' needs numbers, not %s\n", line, op,
                   typeName(*type != TYPE_NUMBER ? *type : right));
            return 1;
        }
        *type = TYPE_BOOL;
    }
    return 0;
}

/* compare && compare && ... */
int parseAnd(int *type) {
    if (parseCompare(type)) return 1;
    while (isSymbol("&&")) {
        int line = tokens[pos].line;
        pos++;                                   /* skip && */
        int right;
        if (parseCompare(&right)) return 1;
        if (*type != TYPE_BOOL || right != TYPE_BOOL) {
            printf("error: line %d: '&&' needs true/false, not numbers\n", line);
            return 1;
        }
    }
    return 0;
}

/* and || and || ...   (the top level: a whole expression) */
int parseExpr(int *type) {
    if (parseAnd(type)) return 1;
    while (isSymbol("||")) {
        int line = tokens[pos].line;
        pos++;                                   /* skip || */
        int right;
        if (parseAnd(&right)) return 1;
        if (*type != TYPE_BOOL || right != TYPE_BOOL) {
            printf("error: line %d: '||' needs true/false, not numbers\n", line);
            return 1;
        }
    }
    return 0;
}

/* REGISTER = EXPRESSION */
int parseAssignment(void) {
    int line = tokens[pos].line;
    if (tokens[pos].type != TOK_WORD) {
        printf("error: line %d: expected a statement but found '%s'\n", line, describe());
        return 1;
    }
    int r = findReg(tokens[pos].text);
    if (r == -1) {
        printf("error: line %d: register '%s' is not declared\n", line, tokens[pos].text);
        return 1;
    }
    if (regs[r].isMatch) {
        printf("error: line %d: '%s' is a match register, so it cannot be changed\n",
               line, regs[r].name);
        return 1;
    }
    pos++;                                   /* skip the register name */
    if (!isSymbol("=") && !isSymbol("+=") && !isSymbol("-=")) {
        printf("error: line %d: expected '=', '+=' or '-=' after '%s' but found '%s'\n",
               line, regs[r].name, describe());
        return 1;
    }
    /* EXTENSION 1: n += 1 means n = n + 1, and n -= 1 means n = n - 1 */
    if (!isSymbol("=") && regs[r].isBool) {
        printf("error: line %d: '%s' only works on number registers, and '%s' is bool\n",
               line, tokens[pos].text, regs[r].name);
        return 1;
    }
    if (!isSymbol("=") && regs[r].isEnum) {
        printf("error: line %d: '%s' only works on number registers, and '%s' holds named values\n",
               line, tokens[pos].text, regs[r].name);
        return 1;
    }
    pos++;                                   /* skip the =, += or -= */

    int type;
    if (parseExpr(&type)) {
        return 1;
    }
    if (regs[r].isBool && type != TYPE_BOOL) {
        printf("error: line %d: cannot assign a number to bool register '%s'\n",
               line, regs[r].name);
        return 1;
    }
    if (!regs[r].isBool && !regs[r].isEnum && type != TYPE_NUMBER) {
        printf("error: line %d: cannot assign %s to number register '%s'\n",
               line, typeName(type), regs[r].name);
        return 1;
    }
    if (regs[r].isEnum && type != regType(r)) {  /* EXTENSION 3: only its own named values */
        printf("error: line %d: cannot assign %s to '%s', which holds named values\n",
               line, typeName(type), regs[r].name);
        return 1;
    }
    return 0;
}

int parseBlock(void);        /* declared here because parseIf uses it before it is written */

/* if EXPRESSION { statements }   with an optional   else { statements } */
int parseIf(void) {
    int line = tokens[pos].line;
    pos++;                                   /* skip "if" */
    int type;
    if (parseExpr(&type)) return 1;
    if (type != TYPE_BOOL) {
        printf("error: line %d: the condition of 'if' must be true/false, not a number\n", line);
        return 1;
    }

    depth++;
    if (parseBlock()) return 1;              /* the statements inside: recursion! */
    depth--;

    /* is there an else? It can be on the next line, so look past new lines */
    int save = pos;
    skipNewlines();
    if (isWord("else")) {
        pos++;                               /* skip "else" */
        if (isWord("if")) {                  /* EXTENSION 2: else if - another if: recursion! */
            return parseIf();
        }
        depth++;
        if (parseBlock()) return 1;
        depth--;
    }
    else {
        pos = save;                          /* no else: go back to where we were */
    }
    return 0;
}

/* one statement: an if, or an assignment */
int parseStatement(void) {
    if (isWord("if")) {
        return parseIf();
    }
    if (isWord("else")) {
        printf("error: line %d: 'else' without an 'if'\n", tokens[pos].line);
        return 1;
    }
    return parseAssignment();
}

/* { statement ; statement ... }  - statements are separated by ; or new lines */
int parseBlock(void) {
    if (!isSymbol("{")) {
        printf("error: line %d: expected '{' but found '%s'\n", tokens[pos].line, describe());
        return 1;
    }
    int openLine = tokens[pos].line;
    pos++;                                   /* skip the { */
    while (1) {
        /* skip separators */
        while (isSymbol(";") || tokens[pos].type == TOK_NEWLINE) {
            pos++;
        }
        if (isSymbol("}")) {
            pos++;                           /* skip the } */
            return 0;
        }
        if (tokens[pos].type == TOK_END) {
            printf("error: line %d: missing '}' for the '{' on line %d\n",
                   tokens[pos].line, openLine);
            return 1;
        }
        if (parseStatement()) {
            return 1;
        }
        /* after a statement: ; or new line or } */
        if (!isSymbol(";") && !isSymbol("}") && tokens[pos].type != TOK_NEWLINE) {
            printf("error: line %d: expected ';' or a new line after the statement but found '%s'\n",
                   tokens[pos].line, describe());
            return 1;
        }
    }
}

/* on LETTER { statements } */
int parseOn(void) {
    int line = tokens[pos].line;
    pos++;                                   /* skip "on" */
    if (tokens[pos].type != TOK_WORD || strlen(tokens[pos].text) != 1 ||
        !islower(tokens[pos].text[0])) {
        printf("error: line %d: a handler must be for one lowercase letter, not '%s'\n",
               line, describe());
        return 1;
    }
    char letter = tokens[pos].text[0];
    if (handlerPos[letter - 'a'] != -1) {
        printf("error: line %d: there is already a handler for '%c'\n", line, letter);
        return 1;
    }
    pos++;                                   /* skip the letter */
    handlerPos[letter - 'a'] = pos;          /* the block starts here */
    if (parseBlock()) {
        return 1;
    }
    return expectEndOfLine();
}

/* ---------------- RUN LINE ---------------- */

char runInputs[MAX_INPUTS];  /* all the input letters of the run line, in order */
int runLength = 0;           /* how many letters */
int runLine = 0;             /* line of the run line (0 = there is no run line) */

int parseItems(int insideRepeat);   /* declared here because parseRepeat uses it */

/* "letters" - adds each letter to runInputs */
int parseString(void) {
    int line = tokens[pos].line;
    const char *s = tokens[pos].text;
    if (s[0] == '\0') {
        printf("error: line %d: empty string in the run line\n", line);
        return 1;
    }
    for (int k = 0; s[k] != '\0'; k++) {
        if (!islower(s[k])) {
            printf("error: line %d: '%c' in the run line is not a lowercase letter\n", line, s[k]);
            return 1;
        }
        if (runLength >= MAX_INPUTS - 1) {
            printf("error: line %d: the run line is too long\n", line);
            return 1;
        }
        runInputs[runLength] = s[k];
        runLength++;
    }
    pos++;                                       /* skip the string */
    return 0;
}

/* repeat N { items } - reads the items once, then copies them N-1 more times */
int parseRepeat(void) {
    int line = tokens[pos].line;
    pos++;                                       /* skip "repeat" */
    if (tokens[pos].type != TOK_NUMBER) {
        printf("error: line %d: expected a number after 'repeat' but found '%s'\n", line, describe());
        return 1;
    }
    int times = atoi(tokens[pos].text);
    pos++;                                       /* skip the number */
    if (!isSymbol("{")) {
        printf("error: line %d: expected '{' after 'repeat %d' but found '%s'\n", line, times, describe());
        return 1;
    }
    pos++;                                       /* skip { */

    int start = runLength;                       /* where the repeated part starts */
    if (parseItems(1)) return 1;                 /* the items inside: recursion! */
    int length = runLength - start;              /* how many letters are inside */

    if (times == 0) {
        runLength = start;                       /* repeat 0 times: take them out again */
    }
    for (int k = 1; k < times; k++) {            /* copy them times-1 more times */
        for (int j = 0; j < length; j++) {
            if (runLength >= MAX_INPUTS - 1) {
                printf("error: line %d: the run line is too long\n", line);
                return 1;
            }
            runInputs[runLength] = runInputs[start + j];
            runLength++;
        }
    }
    return 0;
}

/* one or more items (strings or repeats). They can go onto the next lines.
   insideRepeat = 1 means we are inside repeat { }, so we stop at } */
int parseItems(int insideRepeat) {
    int count = 0;                               /* how many items we read */
    while (1) {
        int save = pos;
        skipNewlines();                          /* the items can continue on the next line */
        if (tokens[pos].type == TOK_STRING) {
            if (parseString()) return 1;
        }
        else if (isWord("repeat")) {
            if (parseRepeat()) return 1;
        }
        else if (insideRepeat && isSymbol("}")) {
            if (count == 0) {
                printf("error: line %d: empty repeat\n", tokens[pos].line);
                return 1;
            }
            pos++;                               /* skip } */
            return 0;
        }
        else if (insideRepeat) {
            printf("error: line %d: expected a string, 'repeat' or '}' but found '%s'\n",
                   tokens[pos].line, describe());
            return 1;
        }
        else {
            pos = save;                          /* not an item: the run line is over */
            if (count == 0) {
                printf("error: line %d: expected a string or 'repeat' after 'run' but found '%s'\n",
                       tokens[pos].line, describe());
                return 1;
            }
            return 0;
        }
        count++;
    }
}

/* run items... */
int parseRun(void) {
    int line = tokens[pos].line;
    if (runLine != 0) {
        printf("error: line %d: there is already a run line (on line %d)\n", line, runLine);
        return 1;
    }
    runLine = line;
    pos++;                                       /* skip "run" */
    if (parseItems(0)) return 1;
    runInputs[runLength] = '\0';                 /* end marker, so we can print it */
    return expectEndOfLine();
}

/* ---------------- ASSERT ---------------- */

int assertPos[MAX_ASSERTS];  /* where each assert's expression starts in the token list */
int assertLine[MAX_ASSERTS]; /* the line of each assert, for error messages */
int assertCount = 0;         /* how many asserts there are */

/* assert final EXPRESSION   (checked later, by simulating the run line) */
int parseAssert(void) {
    int line = tokens[pos].line;
    pos++;                                       /* skip "assert" */
    if (!isWord("final")) {
        printf("error: line %d: expected 'final' after 'assert' but found '%s'\n", line, describe());
        return 1;
    }
    pos++;                                       /* skip "final" */
    if (assertCount >= MAX_ASSERTS) {
        printf("error: line %d: too many asserts (max %d)\n", line, MAX_ASSERTS);
        return 1;
    }
    int exprStart = pos;
    int type;
    if (parseExpr(&type)) return 1;
    if (type != TYPE_BOOL) {
        printf("error: line %d: an assert must be true/false, not a number\n", line);
        return 1;
    }
    assertPos[assertCount] = exprStart;          /* save it for later */
    assertLine[assertCount] = line;
    assertCount++;
    return expectEndOfLine();
}

/* ---------------- RUNNER ----------------
   The parser above CHECKS the program once. The runner DOES what it says,
   many times, on a list of register values. It walks the same tokens again,
   but it can skip all the error checks, because the parser already found
   that everything is correct. */

int vals[MAX_REGS];          /* the current value of each register (bool: 1 = true, 0 = false) */

int runExpr(void);           /* declared here because runPrimary uses it */

/* number, true, false, register name, or ( expression ) */
int runPrimary(void) {
    if (tokens[pos].type == TOK_NUMBER) {
        int v = atoi(tokens[pos].text);
        pos++;
        return v;
    }
    if (isWord("true"))  { pos++; return 1; }
    if (isWord("false")) { pos++; return 0; }
    if (isSymbol("(")) {
        pos++;                                   /* skip ( */
        int v = runExpr();
        pos++;                                   /* skip ) */
        return v;
    }
    int r = findReg(tokens[pos].text);           /* a register name: its current value */
    if (r == -1) {                               /* EXTENSION 3: a named value: its number */
        int v = findValue(tokens[pos].text);
        pos++;
        return valueNumber[v];
    }
    pos++;
    return vals[r];
}

/* ! unary   or   primary */
int runUnary(void) {
    if (isSymbol("!")) {
        pos++;
        return !runUnary();
    }
    return runPrimary();
}

/* unary + unary - unary ... */
int runSum(void) {
    int v = runUnary();
    while (isSymbol("+") || isSymbol("-")) {
        char op = tokens[pos].text[0];
        pos++;
        int right = runUnary();
        if (op == '+') v = v + right;
        else           v = v - right;
    }
    return v;
}

/* sum   or   sum COMPARISON sum   (gives 1 for true, 0 for false) */
int runCompare(void) {
    int v = runSum();
    if (isSymbol("==") || isSymbol("!=") || isSymbol("<") ||
        isSymbol("<=") || isSymbol(">")  || isSymbol(">=")) {
        char op[3];
        strcpy(op, tokens[pos].text);
        pos++;
        int right = runSum();
        if (strcmp(op, "==") == 0) return v == right;
        if (strcmp(op, "!=") == 0) return v != right;
        if (strcmp(op, "<")  == 0) return v <  right;
        if (strcmp(op, "<=") == 0) return v <= right;
        if (strcmp(op, ">")  == 0) return v >  right;
        return v >= right;
    }
    return v;
}

/* compare && compare && ... */
int runAnd(void) {
    int v = runCompare();
    while (isSymbol("&&")) {
        pos++;
        int right = runCompare();
        v = v && right;
    }
    return v;
}

/* and || and || ... */
int runExpr(void) {
    int v = runAnd();
    while (isSymbol("||")) {
        pos++;
        int right = runAnd();
        v = v || right;
    }
    return v;
}

/* keeps a value inside the register's range by wrapping around:
   in a 0..3 register, 4 becomes 0 and -1 becomes 3 */
int wrap(int r, int v) {
    int size = regs[r].high - regs[r].low + 1;   /* how many values fit, e.g. 0..3 holds 4 */
    int offset = (v - regs[r].low) % size;        /* how far past the lowest value */
    if (offset < 0) {
        offset = offset + size;                   /* % can give a negative number in C */
    }
    return regs[r].low + offset;
}

/* jumps over a whole { ... } block without running it */
void skipBlock(void) {
    int depth = 0;
    do {
        if (isSymbol("{")) depth++;
        if (isSymbol("}")) depth--;
        pos++;
    } while (depth > 0);
}

void runBlock(void);         /* declared here because runStatement uses it */

/* one statement: an if, or an assignment */
/* jumps over a whole if statement without running it, including any else / else if */
void skipIf(void) {
    pos++;                                       /* skip "if" */
    while (!isSymbol("{")) {
        pos++;                                   /* skip the condition */
    }
    skipBlock();
    int save = pos;
    skipNewlines();
    if (isWord("else")) {
        pos++;                                   /* skip "else" */
        if (isWord("if")) skipIf();              /* else if: skip that whole if too */
        else skipBlock();
    } else {
        pos = save;                              /* no else */
    }
}

void runStatement(void) {
    if (isWord("if")) {
        pos++;                                   /* skip "if" */
        int condition = runExpr();
        if (condition) runBlock(); else skipBlock();
        int save = pos;
        skipNewlines();
        if (isWord("else")) {
            pos++;                               /* skip "else" */
            if (isWord("if")) {                  /* EXTENSION 2: else if */
                if (condition) skipIf();         /* the first part ran, so skip the rest */
                else runStatement();             /* otherwise this inner if decides */
            }
            else if (condition) skipBlock();
            else runBlock();
        } else {
            pos = save;                          /* no else */
        }
        return;
    }
    int r = findReg(tokens[pos].text);           /* assignment: REGISTER = EXPRESSION */
    pos++;                                       /* skip the name */
    char op = tokens[pos].text[0];               /* '=', '+' (for +=) or '-' (for -=) */
    pos++;                                       /* skip the =, += or -= */
    int v = runExpr();
    if (op == '+') v = vals[r] + v;              /* EXTENSION 1: n += x */
    if (op == '-') v = vals[r] - v;              /* EXTENSION 1: n -= x */
    if (!regs[r].isBool) {
        v = wrap(r, v);                          /* numbers wrap around their range */
    }
    vals[r] = v;
}

/* { statement ; statement ... } */
void runBlock(void) {
    pos++;                                       /* skip { */
    while (1) {
        while (isSymbol(";") || tokens[pos].type == TOK_NEWLINE) {
            pos++;
        }
        if (isSymbol("}")) {
            pos++;                               /* skip } */
            return;
        }
        runStatement();
    }
}

/* runs the handler for one letter on vals[]. A letter with no handler changes nothing. */
void runHandler(char letter) {
    if (handlerPos[letter - 'a'] == -1) {
        return;
    }
    int save = pos;                              /* remember where the parser was */
    pos = handlerPos[letter - 'a'];
    runBlock();
    pos = save;
}

/* prints the current register values, like the .map file will: credit=0 locked=true */
void printVals(void) {
    for (int r = 0; r < regCount; r++) {
        if (regs[r].isBool) {
            printf(" %s=%s", regs[r].name, vals[r] ? "true" : "false");
        } else if (regs[r].isEnum) {
            printf(" %s=%s", regs[r].name, nameOfValue(r, vals[r]));
        } else {
            printf(" %s=%d", regs[r].name, vals[r]);
        }
    }
    printf("\n");
}

/* ---------------- STATES (BFS) ----------------
   A state is one combination of register values, plus (if the program has
   match registers) the set of pattern-states each pattern could be in.
   Starting from the starting values (state 0), we take the states in number
   order and try every input letter in alphabetical order. A combination we
   have not seen before gets the next number. This is breadth-first search (BFS). */

int states[MAX_STATES][MAX_REGS];  /* the register values of each state */
char stateSets[MAX_STATES][MAX_NFA]; /* the set of pattern-states of each state */
char curSet[MAX_NFA];              /* the current set of pattern-states (goes with vals[]) */
int stateCount = 0;                /* how many states we have found */
int next[MAX_STATES][26];          /* next[s][k] = the state that letter k leads to from state s */
char letters[27];                  /* the input letters, in alphabetical order */
int letterCount = 0;

/* finds all the input letters: the letters with a handler, the letters
   in the run line and the letters in the match patterns */
void findLetters(void) {
    int used[26] = {0};                          /* used[k] = 1 if letter 'a'+k is an input */
    for (int k = 0; k < 26; k++) {
        if (handlerPos[k] != -1) used[k] = 1;
    }
    for (int k = 0; k < runLength; k++) {
        used[runInputs[k] - 'a'] = 1;
    }
    for (int r = 0; r < regCount; r++) {
        if (regs[r].isMatch) {
            for (int j = 0; regs[r].pattern[j] != '\0'; j++) {
                if (islower(regs[r].pattern[j])) used[regs[r].pattern[j] - 'a'] = 1;
            }
        }
    }
    for (int k = 0; k < 26; k++) {               /* a to z, so they come out in order */
        if (used[k]) {
            letters[letterCount] = 'a' + k;
            letterCount++;
        }
    }
    letters[letterCount] = '\0';
}

/* sets every match register to true or false: true if its accept state is in the set */
void updateMatches(void) {
    for (int r = 0; r < regCount; r++) {
        if (regs[r].isMatch) {
            vals[r] = curSet[regs[r].nfaAccept];
        }
    }
}

/* is this combination of values (and pattern-states) already a state? Returns its number, or -1 */
int findState(int v[]) {
    for (int s = 0; s < stateCount; s++) {
        int same = 1;
        for (int r = 0; r < regCount; r++) {
            if (states[s][r] != v[r]) {
                same = 0;
                break;
            }
        }
        for (int n = 0; n < nfaCount && same; n++) {   /* the pattern progress must match too */
            if (stateSets[s][n] != curSet[n]) {
                same = 0;
            }
        }
        if (same) return s;
    }
    return -1;
}

/* adds a new state with these values. Returns 0 if ok, 1 if there would be too many transitions */
int addState(int v[]) {
    if ((stateCount + 1) * letterCount > MAX_TRANSITIONS) {
        printf("error: the machine needs more than %d transitions "
               "(more than %d states with %d input letters)\n",
               MAX_TRANSITIONS, stateCount, letterCount);
        return 1;
    }
    for (int r = 0; r < regCount; r++) {
        states[stateCount][r] = v[r];
    }
    for (int n = 0; n < nfaCount; n++) {
        stateSets[stateCount][n] = curSet[n];      /* remember the pattern progress too */
    }
    stateCount++;
    return 0;
}

/* the BFS: finds every state the machine can reach, and where each letter goes */
int findStates(void) {
    for (int r = 0; r < regCount; r++) {
        vals[r] = regs[r].start;                 /* state 0 = the starting values */
    }
    for (int n = 0; n < nfaCount; n++) {
        curSet[n] = 0;
    }
    for (int r = 0; r < regCount; r++) {
        if (regs[r].isMatch) {
            addToSet(curSet, regs[r].nfaStart);  /* each pattern starts at its start state */
        }
    }
    updateMatches();                             /* true at the start if the empty input matches */
    if (addState(vals)) return 1;

    for (int s = 0; s < stateCount; s++) {       /* stateCount grows while we go: that is the BFS */
        for (int k = 0; k < letterCount; k++) {
            for (int r = 0; r < regCount; r++) {
                vals[r] = states[s][r];          /* start from a copy of state s */
            }
            for (int n = 0; n < nfaCount; n++) {
                curSet[n] = stateSets[s][n];
            }
            stepSet(curSet, letters[k]);         /* first the patterns see the letter... */
            updateMatches();                     /* ...so the handler sees the new match values */
            runHandler(letters[k]);              /* what this letter does to it */
            int n = findState(vals);
            if (n == -1) {                       /* a new combination: give it the next number */
                if (addState(vals)) return 1;
                n = stateCount - 1;
            }
            next[s][k] = n;
        }
    }
    return 0;
}

/* ---------------- OUTPUT FILES ---------------- */

char outBase[300];           /* the .fsl file's path without ".fsl": tests/turnstile.fsl -> tests/turnstile */

/* writes one state's register values, like: credit=0 locked=true */
void writeVals(FILE *out, int s) {
    for (int r = 0; r < regCount; r++) {
        if (r > 0) fprintf(out, " ");
        if (regs[r].isBool) {
            fprintf(out, "%s=%s", regs[r].name, states[s][r] ? "true" : "false");
        } else if (regs[r].isEnum) {
            fprintf(out, "%s=%s", regs[r].name, nameOfValue(r, states[s][r]));   /* EXTENSION 3 */
        } else {
            fprintf(out, "%s=%d", regs[r].name, states[s][r]);
        }
    }
}

/* writes NAME.fsm, NAME.inputs, NAME.map and NAME.dot. Returns 0 if ok, 1 if a file cannot be written */
int writeFiles(void) {
    char fileName[sizeof(outBase) + 10];

    /* NAME.fsm: one transition per line, like 0:c>1 */
    sprintf(fileName, "%s.fsm", outBase);
    FILE *out = fopen(fileName, "w");
    if (out == NULL) {
        printf("error: cannot write %s\n", fileName);
        return 1;
    }
    for (int s = 0; s < stateCount; s++) {
        for (int k = 0; k < letterCount; k++) {
            fprintf(out, "%d:%c>%d\n", s, letters[k], next[s][k]);
        }
    }
    fclose(out);

    /* NAME.inputs: the run line, one letter per line */
    sprintf(fileName, "%s.inputs", outBase);
    out = fopen(fileName, "w");
    if (out == NULL) {
        printf("error: cannot write %s\n", fileName);
        return 1;
    }
    for (int k = 0; k < runLength; k++) {
        fprintf(out, "%c\n", runInputs[k]);
    }
    fclose(out);

    /* NAME.map: what each state number means, like 0 credit=0 locked=true */
    sprintf(fileName, "%s.map", outBase);
    out = fopen(fileName, "w");
    if (out == NULL) {
        printf("error: cannot write %s\n", fileName);
        return 1;
    }
    for (int s = 0; s < stateCount; s++) {
        fprintf(out, "%d ", s);
        writeVals(out, s);
        fprintf(out, "\n");
    }
    fclose(out);

    /* NAME.dot: the same machine as a Graphviz graph.
       One node per state (its number and values), one arrow per transition (its letter).
       Draw it with:  dot -Tpng NAME.dot -o NAME.png */
    sprintf(fileName, "%s.dot", outBase);
    out = fopen(fileName, "w");
    if (out == NULL) {
        printf("error: cannot write %s\n", fileName);
        return 1;
    }
    fprintf(out, "digraph \"%s\" {\n", machineName);
    fprintf(out, "    rankdir=LR;\n");                       /* draw from left to right */
    for (int s = 0; s < stateCount; s++) {
        fprintf(out, "    %d [label=\"%d\\n", s, s);         /* \n in a label = new line in the picture */
        writeVals(out, s);
        fprintf(out, "\"];\n");
    }
    for (int s = 0; s < stateCount; s++) {
        for (int k = 0; k < letterCount; k++) {
            fprintf(out, "    %d -> %d [label=\"%c\"];\n", s, next[s][k], letters[k]);
        }
    }
    fprintf(out, "}\n");
    fclose(out);
    return 0;
}

/* ---------------- ASSERTS ---------------- */

/* simulates the run line on the finished machine, then checks every assert
   on the final state. Returns 0 if they are all true, 1 if one is false. */
int checkAsserts(void) {
    if (assertCount == 0) {
        return 0;
    }
    int s = 0;                                   /* the machine starts in state 0 */
    for (int k = 0; k < runLength; k++) {
        int letter = strchr(letters, runInputs[k]) - letters;   /* the letter's place in letters[] */
        s = next[s][letter];                     /* follow the transition, like the fsm simulator */
    }
    for (int r = 0; r < regCount; r++) {
        vals[r] = states[s][r];                  /* the register values of the final state */
    }
    for (int a = 0; a < assertCount; a++) {
        int save = pos;
        pos = assertPos[a];                      /* jump back to the assert's expression */
        int result = runExpr();
        int end = pos;
        pos = save;
        if (!result) {
            printf("error: line %d: assert failed: final ", assertLine[a]);
            printRange(assertPos[a], end);
            printf(" is false; the run ends in state %d, where", s);
            printVals();                         /* prints the values and ends the line */
            return 1;
        }
    }
    return 0;
}

/* ---------------- MAIN ---------------- */

/* exit codes, so a script (like run_tests.sh) can tell what went wrong */
#define EXIT_OK          0   /* success: the four files were written */
#define EXIT_USAGE       1   /* no file given, the file cannot be opened, or it is too long */
#define EXIT_PROGRAM     2   /* an error in the FSL program (syntax, registers, types, ...) */
#define EXIT_TOO_BIG     3   /* the machine needs more than 100 transitions */
#define EXIT_ASSERT      4   /* an assert is false at the end of the run */
#define EXIT_WRITE       5   /* an output file cannot be written */

/* parses the whole program: the machine line, then reg, match, on, run and
   assert lines in any order. Returns 0 if ok, 1 if there was an error. */
int parseProgram(void) {
    if (parseMachine()) {
        return 1;
    }
    for (int k = 0; k < 26; k++) {
        handlerPos[k] = -1;                      /* no handlers yet */
    }
    while (1) {
        skipNewlines();
        if (tokens[pos].type == TOK_END) {
            break;                               /* end of the program */
        }
        int error;
        if (isWord("reg"))         error = parseReg();
        else if (isWord("match"))  error = parseMatch();
        else if (isWord("on"))     error = parseOn();
        else if (isWord("run"))    error = parseRun();
        else if (isWord("assert")) error = parseAssert();
        else {
            printf("error: line %d: expected 'reg', 'match', 'on', 'run' or 'assert' but found '%s'\n",
                   tokens[pos].line, describe());
            return 1;
        }
        if (error) {
            return 1;
        }
    }
    /* checks that need the whole program */
    if (assertCount > 0 && runLine == 0) {
        printf("error: line %d: an assert needs a run line, but there is none\n", assertLine[0]);
        return 1;
    }
    return 0;
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        printf("usage: ./fslc file.fsl\n");
        return EXIT_USAGE;
    }

    FILE *f = fopen(argv[1], "r");
    if (f == NULL) {
        printf("error: cannot open %s\n", argv[1]);
        return EXIT_USAGE;
    }

    /* the output files go next to the .fsl file, with the same name:
       tests/turnstile.fsl -> tests/turnstile.fsm, tests/turnstile.map, ... */
    if (strlen(argv[1]) >= sizeof(outBase)) {
        printf("error: the file name %s is too long\n", argv[1]);
        fclose(f);
        return EXIT_USAGE;
    }
    strcpy(outBase, argv[1]);
    int len = strlen(outBase);
    if (len > 4 && strcmp(&outBase[len - 4], ".fsl") == 0) {
        outBase[len - 4] = '\0';                /* cut off ".fsl" */
    }

    /* read the whole file into one string */
    char source[10000];
    int n = fread(source, 1, sizeof(source) - 1, f);
    source[n] = '\0';
    if (n == sizeof(source) - 1 && fgetc(f) != EOF) {   /* there is still more in the file */
        printf("error: %s is too long (max %d characters)\n", argv[1], (int)sizeof(source) - 1);
        fclose(f);
        return EXIT_USAGE;
    }
    fclose(f);

    /* check the program */
    if (scan(source) || parseProgram()) {
        return EXIT_PROGRAM;
    }

    /* every check passed: find the states, check the asserts, then write the files.
       (Nothing is written before the last step, so a program with an error
       never leaves output files behind.) */
    findLetters();
    if (findStates()) {
        return EXIT_TOO_BIG;
    }
    if (checkAsserts()) {
        return EXIT_ASSERT;
    }
    if (writeFiles()) {
        return EXIT_WRITE;
    }
    printf("wrote %s.fsm, %s.inputs, %s.map and %s.dot (%d states)\n",
           outBase, outBase, outBase, outBase, stateCount);
    return EXIT_OK;
}
