/* fslc.c - the FSL compiler.
   Step 1: read the FSL file and print it back out. */

#include <stdio.h>

int main(int argc, char *argv[]) {
    /* argv[1] is the FSL file name, like sys.argv[1] in Python */
    if (argc != 2) {
        printf("usage: ./fslc file.fsl\n");
        return 1;                     /* 1 = error */
    }

    FILE *f = fopen(argv[1], "r");    /* open the file for reading */
    if (f == NULL) {
        printf("error: cannot open %s\n", argv[1]);
        return 1;
    }

    char line[256];                   /* room for one line of text */
    int lineNum = 1;
    while (fgets(line, sizeof(line), f) != NULL) {   /* read one line at a time */
        printf("%d: %s", lineNum, line);             /* print it with its line number */
        lineNum++;
    }

    fclose(f);
    return 0;                         /* 0 = success */
}
