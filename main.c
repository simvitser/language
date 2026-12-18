#include <stdio.h>

#include "parser.h"
#include "log.h"
#include "common.h"


int main(const int argc, const char *argv[]) {
    logInit("log.htm");

    FILE *file = fopen("lang.asm", "w");
    if (!file) {
        printfError("Can't open a file\n");
        return 1;
    }


    const char *filename = "program.txt";
    if (argc >= 2) filename = argv[1];

    char *buffer = NULL;
    ssize_t err = readFileToBuffer(filename, &buffer);
    if (err == FS_ERROR) {
        printfError("Can't open a program file\n");
        return 1;
    }

    logInfo("Start parsing: \n%s\n", buffer);

    node_t *tree = parseString(
        buffer,
        file
    );
    printf("read = %p\n", tree);



    // char *buffer = NULL;
    // size_t err = readFileToBuffer("treedumpRodya.txt", &buffer);
    // if (err == FS_ERROR) {
    //     printfError("Can't open a file\n");
    //     return 1;
    // }
    //
    // int pos = 0;
    // node_t *tree = treeRead(buffer, &pos);
    //
    // treeDump(tree);
    // tree = fixTree(tree, NULL);
    // treeDump(tree);



    writeNode2asm(tree, file);

    FILE *file_write = fopen("treedump.txt", "w");
    if (!file_write) {
        printfError("Can't open a file\n");
        return 1;
    }

    treeWrite(tree, NULL, file_write);

    FILE *file_code = fopen("auto.txt", "w");
    if (!file_code) {
        printfError("Can't open a file\n");
        return 1;
    }

    generateCode(tree, file_code);

    fclose(file_code);

    // treeDestroy(tree);
    fclose(file);
    fclose(file_write);
    free(buffer); 
}
