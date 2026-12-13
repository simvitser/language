#include <stdio.h>

#include "parser.h"
#include "log.h"


int main() {
    logInit("log.htm");

    int er = parseString("+   = x if   while ( x^33 ) x x y x y");
    printf("er = %d\n", er);
}
