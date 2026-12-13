#include <stdio.h>
#include <assert.h>
#include <stdarg.h>
#include <time.h>

#include "log.h"

FILE* GLOBAL_LOG_FILE = NULL;
const size_t MAX_TIME_SIZE = 100;


void logInit(const char *filename) {
    assert(GLOBAL_LOG_FILE == NULL);

    if (GLOBAL_LOG_FILE != NULL) {
        logError("Already open log\n");
        return;
    }

    assert(filename);

    GLOBAL_LOG_FILE = fopen(filename, "w");
    
    assert(GLOBAL_LOG_FILE);
    
    setbuf(GLOBAL_LOG_FILE, NULL);

    fprintf(GLOBAL_LOG_FILE, "<body style=\"background:#202020; color:#bbbbbb;\"><pre>");
}

void logPuts(const char *message) {
    if (GLOBAL_LOG_FILE == NULL) return;
    assert(message);

    logInfo("%s\n", message);
}

void _log(const char *prefix, const char *file, const char *func, const int line, const char *message, ...) {
    assert(message);
    if (GLOBAL_LOG_FILE == NULL) return;

    va_list ap = {};
    va_start(ap, message);

    time_t now = time(NULL);
    struct tm *tp = localtime(&now);
    
    char time_string[MAX_TIME_SIZE] = {};
    strftime(time_string, MAX_TIME_SIZE, "%H:%M:%S", tp);
    
    if (prefix) fprintf(GLOBAL_LOG_FILE, "[%-10s] [%-4d] [%-27s] [%s] [%5s] ->  ", file, line, func, time_string, prefix);
    vfprintf(GLOBAL_LOG_FILE, message, ap);
    fprintf(GLOBAL_LOG_FILE, "\n");
    va_end(ap);
}

void logDestroy() {
    if (GLOBAL_LOG_FILE) {
        fclose(GLOBAL_LOG_FILE);
        GLOBAL_LOG_FILE = NULL;
    }
}
