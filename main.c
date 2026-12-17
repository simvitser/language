#include <stdio.h>

#include "parser.h"
#include "log.h"
#include "common.h"


int main(const int argc, const char *argv[]) {
    logInit("log.htm");

    const char *filename = "program.txt";
    if (argc >= 2) filename = argv[1];

    FILE *file = fopen("lang.asm", "w");
    if (!file) {
        printfError("Can't open a file\n");
        return 1;
    }

    char *buffer = NULL;
    ssize_t er = readFileToBuffer(filename, &buffer);
    if (er == -1) {
        printfError("Can't open a program file\n");
        return 1;
    }

    logInfo("Start parsing: \n%s\n", buffer);

    // er = parseString(
    //     // "var x; var y; x = 5.1 * 3.4; in y; out y + 4 * 4.3; x = (x + 2)^ 2 / (x + 5) + 6; y = 10 + 4;;; if (1 + 2 + 3 * 4 + 4 + 5   ) {x = 4; x = 6; y = 6 + 7;}; x = 5;",
    //     buffer,
    //     file
    // );
    // printf("er = %zd\n", er);

    char *rodya = NULL;
    readFileToBuffer("treedumpRodya.txt", &rodya);
    if (!rodya) {
        printfError("Can't open a file\n");
        return 1;
    }

    int pos = 0;
    node_t *rodya_tree = treeRead(rodya, &pos);

    treeDump(rodya_tree);
    rodya_tree = fixTree(rodya_tree, NULL);
    treeDump(rodya_tree);

    writeNode2asm(rodya_tree, file);

    FILE *file_write = fopen("treedumpRodya.txt", "w");
    if (!file_write) {
        printfError("Can't open a file\n");
        return 1;
    }

    treeWrite(rodya_tree, NULL, file_write);

    treeDestroy(rodya_tree);
    fclose(file);
    fclose(file_write);
    free(buffer);
    free(rodya);
}
